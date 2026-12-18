# Volumetric Terrain, Sparse Virtual Texturing, Nubis³ Clouds & Anisotropic Destruction Reference Manual

> **Scope:** Authoritative engineering specification for OrraMetal's unified landscape, volumetric cavern/crater deformation, `64K × 64K` sparse virtual texturing, shallow-water hydraulic/thermal erosion, Decima Nubis + Nubis³ volumetric cloudscape, and anisotropic structural destruction systems, plus their live couplings to `VoxelIrradiance` GI and volumetric Cloud God-Rays.
>
> **Authoritative Source Files (Verified Verbatim on Disk):**
> - Terrain Clipmap: `Engine/World/Terrain/TerrainClipmap.{h,hpp,metal}`, `Engine/Config/World/Terrain/terrain_clipmap_config.json`
> - Volumetric 3D SDF Terrain: `Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.{h,hpp,metal}`, `Engine/Config/World/Terrain/Volumetric/volumetric_terrain_sdf_config.json`
> - Sparse Virtual Texturing & Hydro/Thermal Erosion: `Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.{h,hpp,metal}`, `Engine/Config/World/Terrain/Volumetric/terrain_svt_and_erosion_config.json`
> - Decima Nubis + Nubis³ Volumetric Clouds: `Engine/World/Clouds/NubisClouds.{h,hpp,metal}`, `Engine/Config/World/Clouds/nubis_clouds_config.json`
> - Anisotropic Structural Destruction: `Engine/World/Destruction/DestructionSystem.hpp`, `Engine/Config/World/Destruction/destruction_system_config.json`
> - Cross-System Couplings: `Engine/World/GI/VoxelIrradiance.{h,hpp,metal}`, `Engine/Render/Visuals/GtaoAndTemporalVisuals.{h,hpp,metal}`, `Engine/Materials/Frontier/StratifiedInterior.{h,hpp}`, `Engine/Physics/Deformation/MultiScale/{NestedDeformationClipmap,SurfaceDentGouge}.{h,hpp}`
> - Verification & Roofline Suites: `tests/VolumetricTerrainDeformationTest.mm`, `tests/NubisTerrainGiTest.mm`, `tests/CombatDestructionTest.cpp`

---

## 1. Executive Architecture, Unified World Stack & M5 Max Roofline Scorecard

OrraMetal unifies open-world terrain rendering, genuine 3D overhanging caves/tunnels/craters, `65,536 × 65,536` virtual surface texturing, mass-conserving hydrological/thermal erosion, planetary volumetric cloudscapes, and physics-coupled architectural destruction inside a single Apple Silicon UMA architecture with **strict CPU (C++20 / ARM NEON) ↔ Metal GPU (MSL) shared ABI headers** and **zero per-frame heap allocations**.

### 1.1 Coordinate System & Physical Unit Invariants

Every subsystem in this manual obeys OrraMetal's global coordinate, depth, and unit contracts:

| Convention | Terrain / Volumetric / Destruction | Planetary Cloud Math (`NubisClouds`) |
|---|---|---|
| **Handedness & Up Axis** | Right-handed, **Z-up** (`+Z` altitude, `+X` forward, `+Y` lateral) | Right-handed, **Z-up** (`+Z` tropospheric altitude) |
| **World API Units** | **Centimetres (`cm`)** (`100 cm = 1 m`) | External API in **`cm`**, converted internally via `kNubisCmToM = 0.01f` to **metres (`m`)** to prevent FP32 cancellation against Earth radius `6,360,000 m` |
| **Depth Buffer** | **Reversed-Z** (`near = 1.0`, `far = 0.0`, Metal NDC `z ∈ [0, w]`) | **Reversed-Z** (`revZDepth <= 1e-6f` denotes open sky at infinity) |
| **Deformation / Stress Units** | `cm` (terrain height/SDF), `mm` (puddles, micro-dents, lockstep error), `Pa`/`MPa`/`J`/`N·s` (destruction) | `m`, `m/s`, `m^-1` (extinction), `rad/s` (vortex swirl) |
| **Config Schema** | Strict JSON `schema_version = 1` via `ConfigReader::finishStrict()` (fail-loudly on unknown/missing/out-of-range keys) | Strict JSON `schema_version = 1` via `ConfigReader::finishStrict()` |

### 1.2 Verified Apple M5 Max Roofline & VRAM Scorecard

In `tests/VolumetricTerrainDeformationTest.mm` (`printAndVerifyScorecard`) and `tests/NubisTerrainGiTest.mm`, the full unified terrain, volumetric SDF, `64K²` SVT, coupled erosion, 3-cascade `1.5 cm` nested deformation, and 3D object dent/gouge stack executes in **`35.55 MiB` total VRAM** — **`14.63×` less VRAM** than Unreal Engine 5.9's `520 MiB` baseline (Landscape Height/Weightmaps + Virtual Heightfield Mesh + `256 MiB` RVT Physical Pages + Chaos Terrain Collision/Deformation RTs):

| Subsystem / Metric | OrraMetal M5 Max Measured / Verified Budget | UE 5.9 Baseline / Reference | Advantage / Invariant |
|---|---|---|---|
| **Volumetric `16³` SDF Extraction (`extractSdfBricksKernel`)** | **`0.167 ms`** p50 (hard budget `< 0.250 ms`) | Dense 3D voxel / CPU remesh | `21.5 KiB` TG SRAM, 1 global atomic/brick |
| **Sparse `16³` SDF Pool Density (`256 m × 256 m × 64 m @ 25 cm`)** | **`0.074%`** of equivalent dense `512 MiB` grid (`< 1.0%` gate) | `512.0 MiB` dense `uint16_t` grid | **`~1,350×`** volumetric compression |
| **Visual ↔ Physics/IK Lockstep (`queryAuthoritativeSurface`)** | **`0.0043 mm`** max error (gate `< 0.10 mm`; CPU↔GPU `< 0.02 mm`) | Separate Chaos heightfield proxy | Zero floating feet or clip-through |
| **`64K × 64K` Sparse Virtual Texturing (`SvtPageCache`)** | **`14.17 MiB`** (`682.67 KiB` page table + `13.50 MiB` `12×12` cache) | `~256 MiB` RVT physical pages | `<= 16 MiB` hard cap; `75°` cliff stretch `< 1.10×` vs `3.86×` planar |
| **Coupled GPU Hydro/Thermal Erosion (`256 × 256`)** | **`0.029 ms`** p50 (hard budget `< 0.250 ms`) | Offline Houdini/WorldMachine bake | Water err `< 0.05%`, solid err `< 0.005%` |
| **Total Unified Terrain + Deformation VRAM** | **`35.55 MiB`** (`0.15` SDF + `14.17` SVT + `4.0` Hydro + `16.0` Nested + `0.23` Cache + `1.0` Dents) | **`520.0 MiB`** UE 5.9 open-world stack | **`14.63×` less VRAM** (`>= 10×` gate) |
| **4K (`3840 × 2160`) Nubis + Nubis³ Clouds (4×4 Temporal)** | **`< 1.500 ms`** median on M5 Max (3-pass split fast path) | `3.5–5.0 ms` 4K volumetric clouds | Zero disk 3D assets; `0` discontinuity edge TGs in open sky |
| **Anisotropic `DestructionSystem` Execution** | **`0 Hz` event-driven** (`0 CPU` when idle; `<= 4 KiB` `DestructionWorld`) | Fixed-tick Chaos solver | `0` heap allocs on impact; `~58×` smaller instance reset |

```mermaid
xychart-beta
    title "Unified Terrain and Deformation VRAM Footprint (MiB): OrraMetal 35.55 MiB vs UE 5.9 520 MiB"
    x-axis ["Sparse SDF", "SVT 64K", "Hydro 256x256", "Nested 3-Casc", "3D Dent Pool", "OrraMetal Total", "UE 5.9 Baseline"]
    y-axis "VRAM (MiB)" 0 --> 550
    bar [0.15, 14.17, 4.00, 16.00, 1.00, 35.55, 520.0]
```

```mermaid
xychart-beta
    title "Apple M5 Max 40-Core GPU Pass Timings vs Real-Time Frame Budgets (ms)"
    x-axis ["SDF Extract p50", "SDF Budget", "Hydro-Thermal p50", "Hydro Budget", "4K Nubis Clouds Budget"]
    y-axis "GPU Time (ms)" 0 --> 1.6
    bar [0.167, 0.250, 0.029, 0.250, 1.500]
```

### 1.3 System Architecture & Cross-Subsystem Topology

```mermaid
classDiagram
    class TerrainClipmapSystem {
        +TerrainClipmapConfig cfg
        +extractFrustumPlanes(vp, outPlanes)
        +buildRings(camXYCm, outRings)
        +buildRingIndices() ClipmapRingMeshIndices
        +updateDeformationAnchor(playerXYCm)
        +queueFootprint(worldXYCm, fwdDir, rx, ry, depth, wet, comp)
        +planMinMaxMipBatches(w, h) vector~ClipmapSpdMipBatch~
        +makeFrameParams(cam, vp, rings) ClipmapFrameParams
    }

    class VolumetricTerrainSdfSystem {
        +VolumetricTerrainSdfConfig cfg
        +ensureBrick(bx, by, bz) uint32_t
        +allocateBricksForEdit(edit) vector~uint32_t~
        +applyCsgEditCpu(edit)
        +querySurfaceCpu(probeWorldCm, deformNetCm) AuthoritativeSurfaceHit
        +querySurfaceBatchCpu(queries, outHits)
        +computeVramReport(spanX, spanY, spanZ) VolumetricVramReport
    }

    class SvtPageCache {
        +TerrainSvtAndErosionConfig cfg
        +requestPage(vx, vy, mip, frameIndex) SvtCacheLookupResult
        +isResident(vx, vy, mip) bool
        +makeSvtParams(ox, oy, span) TerrainSvtParams
        +makeHydroThermalParams(flags) HydroThermalParams
        +computeMemoryBudget() SvtMemoryBudget
    }

    class NubisCloudSystem {
        +NubisCloudConfig cfg
        +applyPreset(preset)
        +addLightningBolt(posM, radiusM, hdrColor, intensity) bool
        +tick(dtSec)
        +makeSynthParams() NubisSynthParams
        +makeFrameParams(cam, light) NubisParams
        +quarterDimensions(w, h) uint2
        +resolveFastThreadgroups(w, h) uint2
    }

    class DestructionWorld {
        +addStructure(s) bool
        +find(structureId) DestructibleStructure*
        +applyImpactEffect(id, impact, style, budget)
        +dispatchSpatialImpact(impact, style, budget, rt)
    }

    class StructuralTopologyResource {
        +Bitset128 anchoredMask
        +array~StructuralCell, 128~ cells
        +array~StructuralBond, 384~ bonds
        +array~BondHot, 384~ bondsHot
        +array~CellAabbQuad4, 32~ cellAabbQuads
        +array~CellCantPrecomp, 128~ cellCant
        +array~CellMomentPrecomp, 128~ cellMoments
        +fromStructure(s) StructuralTopologyResource
    }

    class StructuralInstanceState {
        +const StructuralTopologyResource* topology
        +Bitset128 intactCellMask
        +Bitset384 intactBondMask
        +Bitset128 dirtyAdjCells
        +resetFromTopology(topo)
        +applyImpactInto(impact, out, style, budget)
        +checkStaticEquilibrium(dramaScale) uint32_t
    }

    class VoxelCache {
        +voxelizeHeightfield(heights, dims)
        +makeSampleParams(weather) IrradianceSampleParams
    }

    class GtaoAndTemporalVisuals {
        +encodeCloudGodRayFroxels(cmd, u, cloudShadow, froxels)
        +encodeCloudGodRayComposite(cmd, u, depth, scene, froxels, out)
    }

    TerrainClipmapSystem --> VolumetricTerrainSdfSystem : "2.5D heightfield fallback (0.000 mm seam)"
    TerrainClipmapSystem --> SvtPageCache : "deformOffsetCm -> shallow-water puddle pooling"
    VolumetricTerrainSdfSystem --> VoxelCache : "heightfield + carved cavern GI bounce"
    NubisCloudSystem --> GtaoAndTemporalVisuals : "cloud transmittance -> froxel God-Rays"
    NubisCloudSystem --> VoxelCache : "overcast + dynamicLightningRgb sky GI"
    DestructionWorld o-- StructuralTopologyResource : "immutable shared topology"
    StructuralInstanceState --> StructuralTopologyResource : "O(k_dirty) reset & split solve"
    DestructionWorld --> SvtPageCache : "breach shelterLossDelta -> rain ingress"
```

### 1.4 Architectural Decision Tree: Terrain Clipmap vs Volumetric SDF vs Structural Destruction

Use this decision tree to route every world geometry, excavation, footprint, and fracture feature to the single owning subsystem without duplicating state or blowing VRAM budgets:

```mermaid
flowchart TD
    Start["World Surface or Deformation Request"] --> Q1{"Is the target a constructed man-made edifice (masonry, timber, iron, glass, plaster)?"}
    Q1 -->|Yes| D1["DestructionSystem (StructuralCell / StructuralBond Graph)"]
    D1 --> D1a{"Repeated instances of same building prefab?"}
    D1a -->|Yes| D1b["Split StructuralTopologyResource + StructuralInstanceState (58x faster reset)"]
    D1a -->|No| D1c["DestructibleStructure inside DestructionWorld (0 Hz Domain::FractureDeformation)"]
    D1 --> D1d["Expose freshly fractured faces via StratifiedInterior + SurfaceDentGouge K_t"]

    Q1 -->|No: Natural Landscape| Q2{"Does the feature require 3D overhangs, caves, arches, tunnels, or multi-valued Z?"}
    Q2 -->|Yes| V1["VolumetricTerrainSdf (Sparse 16x16x16 SDF Bricks, 8 KiB/brick)"]
    V1 --> V2["Allocate intersecting bricks via allocateBricksForEdit + markPortalColumn"]
    V2 --> V3["Stamp 3D CSG (stampVolumetricCsgKernel) + Extract QEF Dual-Contouring Mesh (0.167 ms)"]
    V3 --> V4["Query floors + overhead ceilings via queryAuthoritativeSurface (0.0043 mm lockstep)"]

    Q2 -->|No: Single-Valued 2.5D Terrain| Q3{"Is feature scale <= 3 cm (boot tread, arch relief, sword drag) with 100 m persistence?"}
    Q3 -->|Yes| N1["NestedDeformationClipmap (3-Cascade 1.5 / 6.0 / 24.0 cm + PersistentDeformPageCache)"]
    N1 --> N2["Couple deformOffsetCm into TerrainSvtAndErosion shallow-water puddles"]

    Q3 -->|No: Macro-Terrain or Rolling Local Prints| C1["TerrainClipmap (6 World-Snapped Nested Rings, 0.000 cm Skirtless Stitching)"]
    C1 --> C2["Apply local rolling mass-conserving footprints via clipmapStampDeformation (32 m window)"]
    C1 --> C3["Shade steep cliffs (> 60 deg) via TerrainSvtAndErosion Triplanar + Stochastic Bombing"]
    C1 --> C4["Cast 3 km horizon shadows via clipmapBuildMinMaxHeightSpd + clipmapHeightfieldShadow"]
```

---

## 2. `TerrainClipmap`: Nested Rings, Skirtless Stitching & Long-Distance Heightfield Shadows

**Files:** `Engine/World/Terrain/TerrainClipmap.h` (`185` lines), `Engine/World/Terrain/TerrainClipmap.hpp` (`299` lines), `Engine/World/Terrain/TerrainClipmap.metal` (`1,050` lines), `Engine/Config/World/Terrain/terrain_clipmap_config.json` (`27` lines).

### 2.1 Core Topology Constants & World-Snapping Geometry Invariant

`TerrainClipmap` renders an open-world heightfield spanning multiple kilometres using **6 concentric nested grids** (`kClipmapRings = 6`) centered on the camera without skirts, vertex buffers, or inter-ring cracks:

| Constant (`TerrainClipmap.h`) | Value | Geometric Meaning |
|---|---|---|
| `kClipmapRings` | `6u` | Nested power-of-two LOD rings (`L = 0 .. 5`) |
| `kRingGridSize` | `64u` | Cells per side per ring (`64 × 64 = 4,096` cells per ring) |
| `kRingVertsPerSide` | `65u` | Vertices per side (`65 × 65 = 4,225` vertices per ring; `25,350` total across 6 rings) |
| `kClipmapPatchCells` | `8u` | Cells per LOD / tessellation patch |
| `kClipmapPatchesPerSide` | `8u` | Patches per ring edge (`64 / 8`) |
| `kClipmapPatchesPerRing` | `64u` | Patches per ring (`8 × 8`) |
| `kClipmapTotalPatches` | `384u` | Total patches across all 6 rings (`6 × 64`) |
| `kClipmapSpdMaxMips` | `5u` | Max min-max pyramid mips fused per single `16×16` SRAM SPD dispatch |
| `kDeformMassConservingRimRatio` | `0.56000f` | Exact analytical rim-to-bowl volume ratio: $\pi / (4 \times 0.55 \times 2.55)$ |

#### Ring Spacing & Outer-Parent Alignment Proof

For ring index $L \in \{0, 1, 2, 3, 4, 5\}$ and base step $s_0 = \text{baseStepCm}$ (default `100.0 cm = 1.0 m`):

$$s_L = s_0 \cdot 2^L \qquad \text{(`clipmapRingStepCm`)}$$

$$\text{snap}_L = 2 \cdot s_L = s_{L+1} \qquad \text{(`clipmapRingSnapCm`)}$$

Each ring's center $(c_x, c_y)$ is quantized to multiples of $\text{snap}_L$:

$$c_L = \left\lfloor \frac{\text{camXY}}{\text{snap}_L} + 0.5 \right\rfloor \cdot \text{snap}_L, \qquad \text{origin}_L = c_L - 32 \cdot s_L$$

Because $\text{origin}_L$ is always an integer multiple of $s_{L+1}$ and $64 \cdot s_L = 32 \cdot s_{L+1}$, **Ring $L$'s entire outer perimeter sits strictly on Ring $L+1$'s grid lines** (`buildRings()`, `TerrainClipmap.hpp:159-189`). Ring $L+1$'s exact inner cutout is computed in integer cell coordinates:

$$\text{holeMin} = \left\lfloor \frac{\text{origin}_L - \text{origin}_{L+1}}{s_{L+1}} + 0.5 \right\rfloor \in [15, 17]^2, \qquad \text{holeMax} = \text{holeMin} + (32, 32)$$

`buildRingIndices()` (`TerrainClipmap.hpp:192-215`) omits every quad strictly inside `holeBounds` (`x >= 16 && x < 48 && y >= 16 && y < 48` in the static canonical ring topology; note `clipmapEvaluateLod` checks exact runtime `ring.holeBounds`), producing a watertight concentric mesh with zero overdraw between rings.

| Ring `L` | Step `s_L` (`baseStepCm = 100`) | Ring Span (`64 * s_L`) | Snap Quantum (`2 * s_L`) | Inner Cutout Span |
|---|---|---|---|---|
| **Ring 0** | `100 cm` (`1 m`) | `64 m × 64 m` | `2 m` | None (solid center) |
| **Ring 1** | `200 cm` (`2 m`) | `128 m × 128 m` | `4 m` | `64 m × 64 m` (Ring 0) |
| **Ring 2** | `400 cm` (`4 m`) | `256 m × 256 m` | `8 m` | `128 m × 128 m` (Ring 1) |
| **Ring 3** | `800 cm` (`8 m`) | `512 m × 512 m` | `16 m` | `256 m × 256 m` (Ring 2) |
| **Ring 4** | `1,600 cm` (`16 m`) | `1,024 m × 1,024 m` | `32 m` | `512 m × 512 m` (Ring 3) |
| **Ring 5** | `3,200 cm` (`32 m`) | `2,048 m × 2,048 m` | `64 m` | `1,024 m × 1,024 m` (Ring 4) |

### 2.2 Mathematically `0.000 cm` Skirtless T-Junction Stitching, Mip Geomorphing & Shared-Edge Tessellation

Inside `clipmapEvalStitchedVertex()` and its zero-copy 3-cascade counterpart `clipmapEvalStitchedVertexNested()` (`TerrainClipmap.metal:510-705`), every vertex `(ix, iy) ∈ [0..64]²` is evaluated strictly from world-space `worldXY` and camera distance (never discrete ring index), using ring-appropriate heightfield mip selection (`fineLod = clipmapStepToHeightLod(stepCm, ...)`, `coarseLod = clipmapStepToHeightLod(stepCm * 2.0f, ...)`) and hardware `max_anisotropy(16)` filtering (`TerrainClipmap.metal:200`) to prevent distant heightfield/albedo aliasing and guarantee Ring $L$ and Ring $L+1$ evaluate identically at coincident vertices:

1. **Even Outer-Perimeter Vertices** (`edgeDist == 0`, both `ix` and `iy` even): Coincide identically with Ring $L+1$'s inner cutout vertices. Height and normal are both sampled at `coarseLod` with finite-difference stencil `stepCm * 2.0f` (matching Ring $L+1$ bit-for-bit), and `morphFactor = 0.0f`.
2. **Odd Outer-Perimeter Vertices** (`edgeDist == 0`, `(edgeDistX == 0 && oddY) || (edgeDistY == 0 && oddX)`): Snapped strictly onto the linear average of the two neighboring even parent vertices $p_A = p - \Delta$, $p_B = p + \Delta$ evaluated at `coarseLod`:
   $$z_{\text{final}} = \frac{1}{2}\big(h(p_A) + h(p_B)\big), \qquad \mathbf{n}_{\text{final}} = \text{normalize}\big(\mathbf{n}(p_A, 2 s_L) + \mathbf{n}(p_B, 2 s_L)\big), \qquad m = 1.0$$
   Because Ring $L+1$'s rasterized triangle edge linearly interpolates $z$ between $p_A$ and $p_B$, the midpoint crack is **mathematically `0.000 cm` without geometry skirts**.
3. **Synchronized Height + Normal & Mip Geomorph Band** (`0 < edgeDist < morphBand`, where `morphBand = morph_band_cells = 4.0`):
   - **Odd vertices (`oddX || oddY`):** Smoothly morph **both** height and normal simultaneously toward the coarse parent edge average over the outer 4-cell band (`morphAlpha = 1 - smoothstep(0, morphBand, edgeDist)`):
     $$z_{\text{final}} = \text{mix}(z_{\text{exact}}, z_{\text{coarse}}, m), \qquad \mathbf{n}_{\text{final}} = \text{normalize}\!\big(\text{mix}(\mathbf{n}_{\text{exact}}, \mathbf{n}_{\text{coarse}}, m)\big)$$
   - **Even vertices (`!oddX && !oddY`):** Smoothly interpolate the heightfield sample mip `sampleLod = mix(fineLod, coarseLod, morphAlpha)` so even-vertex shading and elevation glide continuously into Ring $L+1$ with zero normal/LOD popping.
4. **Shared-Edge Symmetric Tessellation & Ring-Seam Lock (`clipmapEvaluateLod` & `clipmapEvalNeighborEdgeTess`, `TerrainClipmap.metal:928-1085`):** Every interior shared patch edge invokes `clipmapEvalNeighborEdgeTess()` so adjacent patches compute `edgeTessellationFactor[e] = max(selfTess, neighborTess)` symmetrically without T-junction cracks, while patches touching an outer ring boundary (`cellMinX == 0`, `cellMinY == 0`, `cellMaxX == 64`, or `cellMaxY == 64`) lock their boundary edge to `1.0h` when `hasParent` is true.

### 2.3 Procedural Micro-Displacement & Analytical Derivative Normals

To avoid noisy normal maps and tileable height artifacts on close terrain, `clipmapMicroDisplacementValGrad()` (`TerrainClipmap.metal:111-141`) synthesizes 3-octave gravel/mud ripples blended with 2-octave squared ridged rock (`mix(gravel, rock, saturate(slopeFactor))`, where `slopeFactor = saturate(|∇h| * 1.25)`), fading cleanly via `1 - smoothstep(microFadeStartCm, microFadeEndCm, dist)` (`35 m → 90 m`).

- **Distance-Gated Slope Early-Out (`clipmapEvalSurface`, lines 192-210):** Checks `dist2 < fadeEnd * fadeEnd` **before** issuing the `hx`/`hy` central-difference base height taps, eliminating **2/3 of `heightTex` reads** across Rings 2–5.
- **One-Pass Analytical Derivatives (`clipmapEvalNormal`, lines 229-268):** Evaluates exact smoothstep derivatives $\text{d}u/\text{d}f = 6f(1-f)$ inside `clipmapValueNoise2DGrad` so procedural micro-normals require **zero extra heightfield samples** beyond the 4 base central-difference taps (`eps = max(sampleStepCm * 0.5f, 25.0f)`).

### 2.4 Rolling Toroidal Mass-Conserving `DeformationField`

`TerrainClipmapSystem::updateDeformationAnchor()` snaps a `32 m × 32 m` (`deform_window_extent_cm = 3200.0`) toroidal `RGBA16Float` texture around the player:
- **`R`**: Depression height (`<= 0 cm`), written via `min(cur.r, addDepress)`
- **`G`**: Mass-conserving displaced rim (`>= 0 cm`), written via `max(cur.g, addRim)`
- **`B`**: Pooled surface wetness `[0..1]`, written via `max(cur.b, saturate(addWet))`
- **`A`**: Snow/mud compaction `[0..1]`, written via `max(cur.a, saturate(addComp))`

#### Mass-Conservation Analytical Formula

Inside `clipmapStampDeformation` (`TerrainClipmap.metal:672-766`), each elliptical footprint/wheel/impact stamp has semi-axes $(r_x, r_y)$, normalized radius $r = \sqrt{(d_{\text{fwd}}/r_x)^2 + (d_{\text{right}}/r_y)^2}$:
- **Bowl ($r < 1$):** $\Delta z_{\text{bowl}}(r) = -\text{depth} \cdot (1 - r^2)$, displaced volume $V_{\text{bowl}} = \pi r_x r_y \cdot \frac{\text{depth}}{2}$.
- **Rim ($1 \le r < 1.55$):** $\Delta z_{\text{rim}}(r) = h_{\text{rim}} \cdot \sin\!\left(\frac{r - 1}{0.55}\pi\right)$, displaced volume $V_{\text{rim}} = \frac{2 \times 0.55 \times 2.55}{\pi} \cdot \pi r_x r_y h_{\text{rim}}$.
- Equating $V_{\text{bowl}} = V_{\text{rim}}$ yields the exact volume-conserving rim height ratio automatically applied whenever `stamp.shapeCm.w <= 0`:
  $$\frac{h_{\text{rim}}}{\text{depth}} = \frac{\pi}{4 \times 0.55 \times 2.55} = 0.560000\ldots \equiv \text{kDeformMassConservingRimRatio}$$
- **Zero-RW Tile Culling:** `clipmapStampDeformation` uses `16×16` threadgroups (`256` threads) to cooperatively toroidal-AABB cull all `stampCount` stamps into `threadgroup uint32_t tgStampIndices[64]`; empty tiles exit before touching `deformTex`.
- **Edge Fade & Relaxation:** Sampling (`clipmapSampleDeformationState`) applies `edgeFade = 1 - smoothstep(0.85, 1.0, maxAxis)` so footprints fade invisibly at the `32 m` boundary. `clipmapDecayDeformation` applies independent exponential decay $c \leftarrow c \cdot e^{-\lambda \Delta t}$ to height (`rg`), wetness (`b`), and compaction (`a`).

### 2.5 Fused SPD 5-Mip Min-Max Height Pyramid & 3 km Horizon Shadow Raymarcher

To cast accurate mountain/valley shadows across **3 km** (`max_shadow_dist_cm = 300000.0`) without high-resolution cascaded shadow maps:

1. **Min-Max Height Pyramid (`clipmapBuildMinMaxHeightSpd`, `TerrainClipmap.metal:1403-1635`):** Stores `R = minHeight`, `G = maxHeight` per block. `TerrainClipmapSystem::planMinMaxMipBatches(baseW, baseH)` groups mip generation into batches of up to `5` consecutive levels per single dispatch (`16×16` TG → `tgA[16][16]` → Mip 2 `8×8` → `tgB[8][8]` → Mip 3 `4×4` → `tgA[4][4]` → Mip 4 `2×2` → `tgB[2][2]` → Mip 5 `1×1`), eliminating intermediate global-memory round-trips and folding exact non-power-of-two (NPOT) `oddX`/`oddY` trailing border strips across **all 5 mips** — including Mip 5 (`TerrainClipmap.metal:1581-1615`), which folds trailing `oddX`/`oddY` source strips from `srcMip` directly into `dstMip5` so NPOT heightfields never drop conservative silhouette ridge extrema.
2. **Hierarchical Min-Max DDA Shadow Raymarcher (`clipmapTraceHeightfieldShadow`, lines 356-473):**
   - Hoists all UV/texel DDA increments (`p0Tex`, `dTexPerCm`, `invDTexX/Y`, `rawZ0`, `rawDzPerCm`) outside the loop so zero divides or height-scale multiplications occur per step.
   - At `mipIdx > 0`, reads `mmRaw = heightPyramid.read(cellCoord, mipIdx).rg`:
     - **Solid Early-Out:** `rawZ < mmRaw.r - rawBias` → guaranteed mountain interior hit (`visibility = 0.0`, instant return).
     - **Grazing Ridge Refine:** `rawZ <= mmRaw.g + rawBias` → descends `mipIdx -= 1` without advancing `tCm`.
     - **Empty Valley Leap:** `rawZ > mmRaw.g + rawBias` → updates angular penumbra $\text{penumbra} = \min\!\left(\text{penumbra},\ \text{saturate}\!\left(\frac{(z_{\text{raw}} - h_{\max}) \cdot s_h}{\max(t \cdot \theta_\odot,\ 1)}\right)\right)$ where $\theta_\odot = 0.0093\text{ rad}$ (`~0.53°` solar disc), leaps directly to the exact $2^{\text{mip}} \times 2^{\text{mip}}$ cell exit (`min(dtX, dtY) + minStepNudge`), and promotes `mipIdx += 1`.
   - Typical valley traversal completes in **8–12 steps** with soft angular penumbras across `3 km`.

### 2.6 Exact CPU ↔ Metal ABI Byte-Offset Layouts (`TerrainClipmap.h`)

```text
ClipmapRingGpu (64 bytes, 16-byte aligned)
+0x00 (16B) | originStep   : float4  (xy = ringMinWorldCm, z = stepCm, w = float(ringIndex))
+0x10 (16B) | centerMorph  : float4  (xy = snappedCenterCm, z = morphBandCells, w = hasOuterParent ? 1 : 0)
+0x20 (16B) | holeBounds   : uint4   (x = minCellX, y = minCellY, z = maxCellX, w = maxCellY)
+0x30 (16B) | meta         : uint4   (x = ringIndex, y = hasInnerHole, z = reserved, w = reserved)

ClipmapFrameParams (672 bytes, 16-byte aligned)
+0x000 ( 64B) | viewProj           : float4x4 (column-major reversed-Z, world cm)
+0x040 ( 96B) | frustumPlanes[6]   : float4[6] (inward-facing unit planes: L, R, B, T, Near, Far)
+0x0A0 ( 16B) | cameraPosCm        : float4   (xyz = camera world cm, w = nearPlaneCm)
+0x0B0 ( 16B) | heightOriginSpanCm : float4   (xy = originCm, zw = spanCm)
+0x0C0 ( 16B) | heightScaleMeta    : float4   (x = scaleCm, y = offsetCm, z = globalMaxHeightCm, w = texelSizeCm)
+0x0D0 ( 16B) | microParams        : float4   (x = ampCm, y = 1/wavelengthCm, z = fadeStartCm, w = fadeEndCm)
+0x0E0 ( 16B) | deformWindowCm     : float4   (xy = anchorCenterCm, z = extentCm, w = enabled ? 1 : 0)
+0x0F0 ( 16B) | lodParams          : float4   (x = focalPixels, y = targetErrorPx, z = maxTess, w = roughWeight)
+0x100 ( 16B) | sunDirRadius       : float4   (xyz = unit sunDir Z-up, w = sunAngularRadiusRad)
+0x110 ( 16B) | shadowParams       : float4   (x = maxDistCm, y = biasCm, z = mipCount, w = maxSteps)
+0x120 (384B) | rings[6]           : ClipmapRingGpu[6] (6 * 64 B)

ClipmapPatchLod (32 B)                    ClipmapEvaluatedVertex (48 B)
+0x00 | screenErrorPx   (f32)             +0x00 (16B) | worldPosMorph   : float4 (xyz=worldCm, w=morph)
+0x04 | roughnessCm     (f32)             +0x10 (16B) | worldNormalRing : float4 (xyz=unitN, w=ringIdx)
+0x08 | tessFactor      (f32)             +0x20 (16B) | surfaceWetness  : float4 (deformCm, wet, comp, microCm)
+0x0C | visible         (u32)
+0x10 | minHeightCm     (f32)             DeformationStamp (48 B)
+0x14 | maxHeightCm     (f32)             +0x00 (16B) | posDirCm    : float4 (xy=worldCm, zw=unitFwdDir)
+0x18 | ringIndex       (u32)             +0x10 (16B) | shapeCm     : float4 (rx, ry, depth, rimH<=0 auto)
+0x1C | localPatchIndex (u32)             +0x20 (16B) | wetnessMeta : float4 (wetAdd, compAdd, rimSlope, res)

HeightfieldShadowQuery (16 B)             HeightfieldShadowResult (16 B)
+0x00 | worldPosCm : float4 (xyz, w=zOff) +0x00 | visibility(f32), steps(u32), minClearance(f32), reserved(f32)
```

### 2.7 Metal Kernel & Shader Bindings (`TerrainClipmap.metal`)

| Entry Point | Stage / Dispatch | `[[texture(N)]]` Bindings | `[[buffer(N)]]` Bindings |
|---|---|---|---|
| `clipmapEvaluateLod` | Compute (`384` threads) | `0`: `heightTex` (sample), `1`: `deformTex` (sample) | `0`: `ClipmapFrameParams`, `1`: `outPatchLod`, `2`: `outTessFactors` (`12 B` half) |
| `clipmapVertex` | Vertex (`4225` verts × `6` inst) | `0`: `heightTex` (sample), `1`: `deformTex` (sample) | `0`: `ClipmapFrameParams` |
| `clipmapVertexNested` | Vertex (`4225` verts × `6` inst, zero-copy 3-cascade) | `0`: `heightTex` (sample), `1..6`: `state0/aux0..state2/aux2` (read) | `0`: `ClipmapFrameParams`, `1`: `NestedClipmapLookupUniforms` |
| `clipmapEvaluateVertices` | Compute (`65 × 65` grid) | `0`: `heightTex` (sample), `1`: `deformTex` (sample) | `0`: `ClipmapFrameParams`, `1`: `ringIdxIn`, `2`: `outVertices` |
| `clipmapSyncFromNestedDeformation` | Compute (2D grid, authoritative bridge) | `0..5`: `state0/aux0..state2/aux2` (read), `6`: `deformTex` (write) | `0`: `ClipmapFrameParams`, `1`: `NestedClipmapLookupUniforms` |
| `clipmapEvaluateSurfaceBatch` | Compute (`queryCount`, bridged `deformTex`) | `0`: `heightTex` (sample), `1`: `deformTex` (sample) | `0`: `ClipmapFrameParams`, `1`: `queries[]`, `2`: `outSamples[]`, `3`: `queryCount` |
| `clipmapEvaluateSurfaceNestedBatch` | Compute (`queryCount`, zero-copy 3-cascade) | `0`: `heightTex` (sample), `1..6`: `state0/aux0..state2/aux2` (read) | `0`: `ClipmapFrameParams`, `1`: `NestedClipmapLookupUniforms`, `2`: `queries[]`, `3`: `outSamples[]`, `4`: `queryCount` |
| `clipmapStampDeformation` | Compute (`16 × 16` TG, standalone fixture path) | `0`: `deformTex` (read_write) | `0`: `ClipmapFrameParams`, `1`: `stamps[]`, `2`: `stampCount` |
| `clipmapDecayDeformation` | Compute (2D grid) | `0`: `deformTex` (read_write) | `0`: `decayRates` (`float4`: hDecay, wetDecay, compDecay, dtSec) |
| `clipmapBuildMinMaxHeightMip` | Compute (dst mip dims) | `0`: `srcMip` (read), `1`: `dstMip` (write) | *(none)* |
| `clipmapBuildMinMaxHeightSpd` | Compute (`16 × 16` TG) | `0`: `srcMip` (read), `1..5`: `dstMip1..5` (write) | `0`: `mipBatchCount` (`1..5`) |
| `clipmapHeightfieldShadow` | Compute (shadow dims) | `0`: `heightPyramid` (sample), `1`: `outShadow` (write) | `0`: `ClipmapFrameParams` |
| `clipmapHeightfieldShadowBatch` | Compute (`queryCount`) | `0`: `heightPyramid` (sample) | `0`: `ClipmapFrameParams`, `1`: `queries[]`, `2`: `outResults[]`, `3`: `queryCount` |

### 2.8 Strict JSON Schema (`Engine/Config/World/Terrain/terrain_clipmap_config.json`)

| JSON Key | C++ Field (`TerrainClipmapConfig`) | Default | Valid Range (`fromConfig`) | Notes / Effective Runtime Clamp |
|---|---|---|---|---|
| `schema_version` | *(checked)* | `1` | `== 1` | Required strict schema version |
| `base_step_cm` | `baseStepCm` | `100.0` | `[1.0, 10000.0]` | Ring 0 vertex spacing (`1.0 m`) |
| `morph_band_cells` | `morphBandCells` | `4.0` | `[0.5, 32.0]` | Outer geomorph transition width |
| `height_origin_cm` | `heightOriginCm` | `[-102400, -102400]` | `[-1e8, 1e8]²` | World XY origin of heightfield |
| `height_span_cm` | `heightSpanCm` | `[204800, 204800]` | `[100, 1e8]²` | `2,048 m × 2,048 m` heightfield span |
| `height_scale_cm` | `heightScaleCm` | `1.0` | `[1e-4, 1e4]` | Raw texel → cm multiplier |
| `height_offset_cm` | `heightOffsetCm` | `0.0` | `[-1e6, 1e6]` | Base elevation offset in cm |
| `global_max_height_cm` | `globalMaxHeightCm` | `40000.0` | `[100, 1e7]` | `400 m` conservative Z ceiling |
| `height_texel_size_cm` | `heightTexelSizeCm` | `200.0` | `[1, 1e5]` | Mip 0 texel footprint (`2 m`) |
| `height_mip_count` | `heightMipCount` | `8` | `[1, 16]` | Min-max pyramid depth |
| `micro_amp_cm` | `microAmpCm` | `8.0` | `[0.0, 500.0]` | `0` disables procedural micro-disp |
| `micro_wavelength_cm` | `microWavelengthCm` | `180.0` | `[1.0, 1e5]` | Fundamental gravel/rock wavelength |
| `micro_fade_start_cm` | `microFadeStartCm` | `3500.0` | `[0.0, 1e6]` | Start of micro-disp distance fade |
| `micro_fade_end_cm` | `microFadeEndCm` | `9000.0` | `[1.0, 1e6]` | Distance-gate cutoff (`90 m`) |
| `deform_window_extent_cm` | `deformWindowExtentCm` | `3200.0` | `[100.0, 1e6]` | Rolling toroidal RT extent (`32 m`) |
| `deform_enabled` | `deformEnabled` | `true` | `bool` | Gates `clipmapSampleDeformationState` |
| `focal_pixels` | `focalPixels` | `1080.0` | `[64.0, 16384.0]` | Floored to `100.0` in `clipmapEvaluateLod` |
| `target_pixel_error` | `targetPixelError` | `1.5` | `[0.1, 32.0]` | Floored to `0.25` in `clipmapEvaluateLod` |
| `max_tess_factor` | `maxTessFactor` | `16.0` | `[1.0, 64.0]` | Hardware quad tessellation cap |
| `roughness_weight` | `roughnessWeight` | `1.0` | `[0.0, 16.0]` | Floored to `0.25` in `clipmapEvaluateLod` |
| `sun_dir` | `sunDir` | `[0.85, 0.15, 0.5]` | `[-1.0, 1.0]³` | Normalized on CPU in `makeFrameParams` |
| `sun_angular_radius_rad` | `sunAngularRadiusRad` | `0.0093` | `[0.0001, 0.25]` | Floored to `0.002` in shadow raymarcher |
| `max_shadow_dist_cm` | `maxShadowDistCm` | `300000.0` | `[100.0, 1e7]` | `3 km` horizon shadow reach |
| `shadow_bias_cm` | `shadowBiasCm` | `8.0` | `[0.0, 500.0]` | Floored to `2.0` in shadow raymarcher |
| `max_shadow_steps` | `maxShadowSteps` | `128` | `[4, 512]` | Floored to `32` in shadow raymarcher |

---

## 3. `VolumetricTerrainSdf`: Hybrid Heightfield + Sparse `16³` SDF Bricks & Lockstep Physics/IK

**Files:** `Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.h` (`734` lines), `Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.hpp` (`392` lines), `Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.metal` (`399` lines), `Engine/Config/World/Terrain/Volumetric/volumetric_terrain_sdf_config.json` (`19` lines).

### 3.1 Hybrid 2.5D ↔ 3D Architecture & Sparse `16³` Brick Memory Model

Pure 2.5D heightfields cannot represent caves, tunnels, overhanging cliff arches, or undercut blast craters; conversely, a dense 3D voxel grid covering a `256 m × 256 m × 64 m` playable region at `25 cm` resolution requires `1,024 × 1,024 × 256 × 2 B = 512 MiB` of VRAM. OrraMetal resolves this via a **hybrid portal-gated sparse `16³` narrow-band SDF**:

- **SDF Sign Convention (Z-up, cm):**
  - `sdf < 0`: **SOLID** rock/earth
  - `sdf > 0`: **AIR** (open sky, cavern interior, tunnel void)
  - Ground floor outward normal: `∇sdf = (0, 0, +1)`
  - Overhang / tunnel ceiling outward normal: `∇sdf = (0, 0, -1)`
- **Sparse `16³` Brick Geometry:** Each brick covers `16 × 16 × 16 = 4,096` voxels (`4.0 m × 4.0 m × 4.0 m` at `voxel_size_cm = 25.0`), occupying exactly **`8,192 bytes` (`8 KiB`)** in `brickPool`.
- **16-Bit Narrow-Band Quantization (`packSdfVoxel` / `unpackSdfDistanceCm`):**
  - Low 12 bits (`[11:0]`): signed integer `q ∈ [-2047, +2047]` linearly mapping `[-narrowBandCm, +narrowBandCm]` (stored biased or two's-complement 12-bit signed). At default `narrow_band_cm = 100.0`, quantization step is **`1000 mm / 2047 = 0.4885 mm`**.
  - High 4 bits (`[15:12]`): `materialId ∈ [0, 15]` (supports 16 exposed subterranean strata / scorched crater / limestone / bedrock IDs).
- **Zero-Seam Portal Continuity:** When `ensureBrick(bx, by, bz)` allocates a brick, `initializeBrickFromHeightfield()` initializes every voxel directly from `z - sampleSdfHeightfieldCm(x, y)`. Likewise, `sampleSdfCornerCm()` falls back seamlessly to `z - sampleSdfHeightfieldCm(x, y)` whenever a neighbor brick is unallocated — guaranteeing **`0.000 mm` discontinuity** at every brick-to-clipmap portal boundary.
- **Measured Compression:** Carving both a `4.4 m` horizontal tunnel (`radius = 120 cm`) and a `3.5 m` diameter blast crater allocates only the intersecting sparse bricks (`~0.074%` of the equivalent `512 MiB` dense 3D voxel world — **`~1,350×` compression**).

### 3.2 Sparse Brick & Portal Column Lifecycle

```mermaid
stateDiagram-v2
    [*] --> Unallocated25D : "Default world state (portalMask bit == 0, 0 bytes SDF VRAM)"
    Unallocated25D --> PortalAllocated : "allocateBricksForEdit / ensureBrick(bx, by, bz)"
    note right of Unallocated25D
        queryAuthoritativeSurface takes O(1) 2.5D heightfield
        fast path (98% of world area, 0 hash probes)
    end note

    PortalAllocated --> HeightfieldSeeded : "markPortalColumn(bx, by) + initializeBrickFromHeightfield (0.000 mm seam)"
    HeightfieldSeeded --> CsgCarved : "stampVolumetricCsgKernel (GPU 256T/brick) or applyCsgEditCpu (18-core)"
    CsgCarved --> DualContourExtracted : "extractSdfBricksKernel (21.5 KiB SRAM QEF, 0.167 ms p50)"
    DualContourExtracted --> LockstepActive : "Visual mesh + Physics/IK queryAuthoritativeSurface (0.0043 mm parity)"

    LockstepActive --> CsgCarved : "Subsequent blast crater, tunnel, or smooth-union edit (kSdfFlagDirty set)"
    LockstepActive --> Unallocated25D : "VolumetricTerrainSdfSystem::reset(cfg)"
```

### 3.3 3D CSG Primitives, Operators & Coupled Blast Crater Physics

`VolumetricTerrainSdf.h` shares 5 CSG operators and 5 analytical shapes verbatim between C++20 (`applyCsgEditCpu`) and Metal (`stampVolumetricCsgKernel`):

| Enum Constant | Value | Mathematical Formulation | Typical Use |
|---|---|---|---|
| `SdfOpSmoothSubtract` | `0u` | Polynomial $C^1$ `sdfSmoothMax(d, -shape, k)` | Organic tunnels, caverns, caves |
| `SdfOpSmoothUnion` | `1u` | Polynomial $C^1$ `sdfSmoothMin(d, shape, k)` | Rock stalagmites, earthen barricades |
| `SdfOpHardSubtract` | `2u` | `max(d, -shape)` | Crisp rock cuts, quarried vaults |
| `SdfOpHardUnion` | `3u` | `min(d, shape)` | Sharp masonry footing embed |
| `SdfOpBlastCrater` | `4u` | Coupled bowl smooth-subtract + raised displaced ejecta rim torus (`craterParams`) | Artillery/siege explosions, meteor craters |

**Supported `SdfShapeKind` Values:** `SdfShapeSphere (0)`, `SdfShapeCapsule (1)`, `SdfShapeEllipsoid (2)`, `SdfShapeBox (3)`, `SdfShapeCrater (4)`.

**Polynomial $C^1$ Smooth Blend (`sdfSmoothMin` / `sdfSmoothMax`):**

$$h = \text{clamp}\!\left(0.5 + 0.5\frac{b - a}{k},\ 0,\ 1\right), \qquad \text{smin}(a, b, k) = \text{mix}(b, a, h) - k \cdot h(1 - h)$$

**Conservative Allocation Margin (`allocateBricksForEdit`, `VolumetricTerrainSdf.hpp:233-286`):**

$$\text{margin} = \text{narrowBandCm} + \max(0, \text{smoothBlendCm}) + 2 \cdot \text{voxelSizeCm}$$

Only sparse bricks intersecting `[minCm, maxCm]` are allocated via open-addressed linear probing (`hashSdfBrickCoord(bx, by, bz) & hashTableMask`, up to `kMaxSdfHashProbes = 32` probes; config enforces power-of-two `hash_table_capacity >= 2 * max_bricks` for O(1) load factor `<= 0.5`).

### 3.4 40-Core Metal Dual-Contouring Iso-Surface Extractor (`extractSdfBricksKernel`)

`extractSdfBricksKernel` (`VolumetricTerrainSdf.metal:93-380`) dispatches **1 threadgroup (`256` threads) per active sparse brick** and extracts watertight, consistently wound manifold triangles in **`0.167 ms` p50** (well under the `0.25 ms` budget) while fitting comfortably inside Apple M5 Max's `32 KiB` threadgroup SRAM:

#### Threadgroup SRAM Budget (`26.71 KiB < 32 KiB`)

| SRAM Array | Type & Dimensions | Exact Size | Purpose |
|---|---|---|---|
| `sSdfQ[18][18][18]` | `int16_t` (`5,832` corners) | **`11,664 B` (`11.39 KiB`)** | Halo `[-1..16]³` SDF corners stored as fixed-point `rint(d * 32752 / narrowBandCm)` (bit-exact for 12-bit voxels since `2047 * 16 == 32752`!) |
| `sMat[18][18][18]` | `uint8_t` (`5,832` corners) | **`5,832 B` (`5.70 KiB`)** | Halo `[-1..16]³` 4-bit corner material IDs for zero-DRAM 8-corner trilinear material evaluation |
| `sVertIdx[17][17][17]` | `uint16_t` (`4,913` dual cells) | **`9,826 B` (`9.60 KiB`)** | Per-cell local vertex index (`0xFFFFu` if no sign change) |
| Atomics & Base Offsets | `4 × atomic_uint` + `2 × uint32_t` | **`24 B`** | `tgVertCount`, `tgQuadCount`, `tgOverhangCount`, `tgWriteTriCursor`, `tgBaseVert`, `tgBaseTri` |
| **Total TG SRAM** | — | **`27,346 B` (`26.71 KiB`)** | Fits cleanly inside Apple GPU `32 KiB` TG SRAM with zero spills |

#### 4-Stage Brick Pipeline (Only 1 Global Atomic per Brick for Vertices & 1 for Triangles!)

1. **Stage 1 (Halo Load):** 256 threads cooperatively fill both `sSdfQ[18][18][18]` and `sMat[18][18][18]` via `sampleSdfCornerCm()` (automatically querying neighbor bricks through `hashTable` or falling back to `hfData`).
2. **Stage 2 (Sign-Change Cell Discovery):** Evaluates all 8 corner signs for each of `17³ = 4,913` dual cells; cells with `mask != 0 && mask != 255` atomically claim a `tgVertCount` slot. Thread 0 reserves a single contiguous global vertex slice via `atomic_fetch_add(&counters[0], brickVerts)` (setting overflow bit `1u` on `counters[3]` if `> params.maxVertices`).
3. **Stage 3 (12-Edge Mass Point + Iterative QEF/Newton Projection + 8-Corner Trilinear Material Selection):**
   - Computes the average of all sign-crossing edge intersections $\mathbf{p}_0 \in [0, 1]^3$ across the 12 cell edges.
   - Runs `qefIters = clamp(params.qefIterations, 1u, 6u)` Newton projection steps directly onto the exact trilinear zero isosurface:
     $$\mathbf{p}_{k+1} = \text{clamp}\!\left(\mathbf{p}_k - \frac{f(\mathbf{p}_k)}{\|\nabla f(\mathbf{p}_k)\|^2}\nabla f(\mathbf{p}_k),\ \mathbf{0},\ \mathbf{1}\right)$$
   - Evaluates `selectSdfTrilinearMaterial(...)` (`VolumetricTerrainSdf.metal:312-317`) across all **8 cell corners from TG-SRAM `sMat[cz..cz+1][cy..cy+1][cx..cx+1]`** at the QEF-projected sub-voxel point `p`, eliminating blocky corner-0 staircasing along rock/soil/crater material boundaries with zero extra DRAM reads.
   - Performs a final post-projection trilinear evaluation so `outVertices[outIdx].normalAndResidual = (normalize(∇f), residual)` matches the exact emitted position `worldPos = (gridBase + p) * voxelSizeCm`. Vertices with `nrm.z < -0.25f` increment `tgOverhangCount` (`counters[2]`).
4. **Stage 4a & 4b (Single-Reservation Manifold Quad Emission):**
   - Counts all sign-change edges owned by this brick (`[0..15]³` along `+X`, `+Y`, `+Z`), multiplies by `2` triangles per quad, and reserves a single contiguous global triangle slice via `atomic_fetch_add(&counters[1], brickTris)` (overflow bit `2u`).
   - Emits outward-oriented triangle pairs via `emitSdfDualQuad()` with winding flipped cleanly by `solidToAir` (`s0 < 0`), guaranteeing positive-Z upward floors and negative-Z downward tunnel ceilings with zero cracks across brick boundaries.

### 3.5 Lockstep Visual ↔ Physics/IK Surface Query (`queryAuthoritativeSurface`)

Both CPU (`VolumetricTerrainSdfSystem::querySurfaceCpu` / `querySurfaceBatchCpu` over 18-core `allCoreTeam().parallelForDynamic`) and Metal GPU (`queryAuthoritativeSurfaceBatchKernel`) execute the **exact same inline function** `queryAuthoritativeSurface()` (`VolumetricTerrainSdf.h`):

1. **O(1) 2.5D Fast Path (~98% of World):** Checks `isPortalColumnActive(params, portalMask, bx, by)` (bitmask lookup: 1 bit per `4 m × 4 m` XY brick column). If inactive, immediately returns bilinear heightfield elevation `hfZ + deformNetCm`, finite-difference heightfield normal, `isVolumetric = 0`, `hasOverhangCeiling = 0`, and `ceilingClearanceCm = 1e6f` — zero 3D hash lookups.
2. **Volumetric Multi-Surface Column March (`isPortalColumnActive == true`):**
   - Searches vertically over `[probeZ - searchHalfRangeCm, probeZ + searchHalfRangeCm]` (`±800 cm` default) at step `0.5 * voxelSizeCm` (`12.5 cm`).
   - On every sign crossing (`solid → air` or `air → solid`), refines the exact trilinear `sdf == 0` root with **`bisectionIterations` (`14`)** iterations (`12.5 cm / 2^14 = 0.0076 mm` bracket!).
   - Classifies roots by analytical trilinear gradient normal `rootN`:
     - **Floor (`rootN.z > 0.05`):** Picks the floor root closest to `probeWorldCm.z` (preventing characters standing inside a tunnel from snapping up onto the hill above!).
     - **Overhang Ceiling (`rootN.z < -0.10`):** Records up to `8` ceiling elevations; selects the lowest ceiling strictly above the chosen floor (`ceilZ > floorZ`), reporting `hasOverhangCeiling = 1`, `normalAndCeilingZCm.w = ceilZ`, and exact head clearance `ceilingClearanceCm = ceilZ - floorZ`.
   - **Verified Parity:** `VolumetricTerrainDeformationTest.mm` tests >= 64 extracted visual vertices across tunnel floors, crater bowls, and crater rims, proving **Visual ↔ Physics/IK error `= 0.0043 mm` (`< 0.10 mm` gate)** and **CPU ↔ GPU parity `< 0.02 mm`**.

### 3.6 Exact Byte-Offset Layouts (`VolumetricTerrainSdf.h`)

```text
16^3 Sparse SDF Brick (8,192 bytes = 8 KiB) & uint16_t Voxel Bitfield
Voxel flat index: idx = (lz << 8) | (ly << 4) | lx   (lx, ly, lz in [0..15], 4096 voxels/brick)
  Bit:  15 14 13 12 | 11 10  9  8  7  6  5  4  3  2  1  0
       +------------+-------------------------------------+
       | materialId | signed Q12 SDF [-2047..+2047]       |
       |  (4 bits)  | 12-bit signed over [-narrowBand,+NB]|
       |  [0 .. 15] | 0.4885 mm step at narrowBand=100 cm |
       +------------+-------------------------------------+

SdfBrickHashEntry (16 bytes)               SdfExtractCounters (16 bytes)
+0x00 | bx        : int32_t                +0x00 | vertexCount         : uint32_t (counters[0])
+0x04 | by        : int32_t                +0x04 | triangleCount       : uint32_t (counters[1])
+0x08 | bz        : int32_t                +0x08 | overhangVertexCount : uint32_t (counters[2])
+0x0C | brickSlot : uint32_t (0xFFFFFFFF)  +0x0C | overflowFlags       : uint32_t (b0=vert, b1=tri)

SdfBrickMeta (32 bytes)                    SdfExtractedVertex (32 bytes)
+0x00 | bx, by, bz  : int32_t[3]           +0x00 (16B) | worldPosAndMat    : float4 (xyz=cm, w=matId)
+0x0C | flags       : uint32_t (A/D/S/O)   +0x10 (16B) | normalAndResidual : float4 (xyz=unitN, w=sdfErr)
+0x10 | vertexOffset: uint32_t
+0x14 | vertexCount : uint32_t             AuthoritativeSurfaceQuery (16 bytes)
+0x18 | triOffset   : uint32_t             +0x00 (16B) | worldProbeAndDeformCm : float4 (xyz, w=deformCm)
+0x1C | triCount    : uint32_t

SdfVolumeParams (96 bytes)
+0x00 | voxelSizeCm(f32)       | invVoxelSizeCm(f32)   | narrowBandCm(f32)      | invNarrowBandCm(f32)
+0x10 | activeBrickCount(u32)  | maxBricks(u32)        | hashTableMask(u32)     | maxVertices(u32)
+0x20 | maxTriangles(u32)      | qefIterations(u32)    | bisectionIterations(u32)| defaultMaterialId(u32)
+0x30 | hfOriginXCm(f32)       | hfOriginYCm(f32)      | hfCellSizeCm(f32)      | hfInvCellSizeCm(f32)
+0x40 | hfWidth(u32)           | hfHeight(u32)         | hfBaseHeightCm(f32)    | searchHalfRangeCm(f32)
+0x50 | portalOriginBrickX(i32)| portalOriginBrickY(i32)| portalWidthBricks(u32)| portalHeightBricks(u32)

SdfCsgEdit (64 bytes)
+0x00 (16B) | p0AndRadiusCm : float4 (xyz = center/start cm, w = radiusCm)
+0x10 (16B) | p1AndSmoothCm : float4 (xyz = end/halfExtents cm, w = smoothBlendCm)
+0x20 (16B) | craterParams  : float4 (x = depthCm, y = rimHeightCm, z = rimWidthCm, w = rimSmoothCm)
+0x30 (16B) | opKind(u32) | shapeKind(u32) | materialId(u32) | flags(u32)

AuthoritativeSurfaceHit (48 bytes)
+0x00 (16B) | surfacePosAndSignedDepthCm : float4 (xyz = authoritative floor cm, w = signedDepthCm)
+0x10 (16B) | normalAndCeilingZCm        : float4 (xyz = unit surface normal, w = overheadCeilingZCm)
+0x20 (16B) | ceilingClearanceCm(f32) | materialId(u32) | isVolumetric(u32) | hasOverhangCeiling(u32)
```

### 3.7 Metal Kernel Bindings (`VolumetricTerrainSdf.metal`) & Config Schema

| Kernel Entry Point | Dispatch Grid / TG | `[[buffer(N)]]` Bindings |
|---|---|---|
| `stampVolumetricCsgKernel` | `touchedSlots.size()` TGs × `256` threads | `0`: `brickPool` (rw), `1`: `brickMeta`, `2`: `touchedSlots`, `3`: `SdfVolumeParams`, `4`: `edits[]`, `5`: `editCount` |
| `extractSdfBricksKernel` | `params.activeBrickCount` TGs × `256` threads | `0`: `hashTable`, `1`: `brickPool`, `2`: `brickMeta`, `3`: `hfData`, `4`: `SdfVolumeParams`, `5`: `outVertices`, `6`: `outIndices`, `7`: `counters[4]` (atomic) |
| `queryAuthoritativeSurfaceBatchKernel` | `ceil(queryCount / 64)` TGs × `64` threads | `0`: `hashTable`, `1`: `brickPool`, `2`: `portalMask`, `3`: `hfData`, `4`: `SdfVolumeParams`, `5`: `queries[]`, `6`: `outHits[]`, `7`: `queryCount` |

**Strict JSON Schema (`Engine/Config/World/Terrain/Volumetric/volumetric_terrain_sdf_config.json`):**

| JSON Key | C++ Field (`VolumetricTerrainSdfConfig`) | Default | Valid Range | Notes |
|---|---|---|---|---|
| `schema_version` | *(checked)* | `1` | `== 1` | Loaded via `loadDefaultConfig(registry)` |
| `voxel_size_cm` | `voxelSizeCm` | `25.0` | `[2.0, 200.0]` | `4.0 m` per `16³` brick at `25 cm` |
| `narrow_band_cm` | `narrowBandCm` | `100.0` | `[10.0, 2000.0]` | `0.4885 mm` Q12 step at `100 cm` |
| `max_bricks` | `maxBricks` | `1024` | `[16, 65536]` | `8 MiB` max pool at `1024` bricks |
| `hash_table_capacity` | `hashTableCapacity` | `4096` | `[64, 262144]` | Must be power of 2 and `>= 2 * max_bricks` |
| `max_extracted_vertices` | `maxExtractedVertices` | `262144` | `[1024, 8388608]` | `8 MiB` vertex output buffer (`32 B`/vert) |
| `max_extracted_triangles` | `maxExtractedTriangles` | `524288` | `[1024, 16777216]` | `6 MiB` index buffer (`12 B`/tri) |
| `portal_grid_origin_brick_x/y` | `portalOriginBrickX/Y` | `-64` / `-64` | `[-4096, 4096]` | Origin of `512 m × 512 m` portal window |
| `portal_grid_width/height_bricks` | `portalWidth/HeightBricks` | `128` / `128` | `[8, 1024]` | `128 × 128` bits = `2 KiB` portal bitmask |
| `default_smooth_blend_cm` | `defaultSmoothBlendCm` | `35.0` | `[0.0, 500.0]` | Host default (static builders use `30`/`25`) |
| `qef_projection_iterations` | `qefProjectionIterations` | `3` | `[1, 8]` | Clamped to `[1, 6]` in `extractSdfBricksKernel` |
| `bisection_iterations` | `bisectionIterations` | `14` | `[6, 24]` | Root refinement steps in lockstep query |
| `surface_search_half_range_cm` | `surfaceSearchHalfRangeCm` | `800.0` | `[50.0, 10000.0]` | Vertical search window `±8 m` around probe |
| `default_material_id` | `defaultMaterialId` | `1` | `[0, 15]` | 4-bit initial material ID for seeded bricks |
| `cpu_parallel_chunk` | `cpuParallelChunk` | `64` | `[1, 4096]` | Dynamic chunk size for 18-core batch queries |

---

## 4. `TerrainSvtAndErosion`: `64K²` Sparse Virtual Texturing & Mass-Conserving Hydro/Thermal Erosion

**Files:** `Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.h` (`441` lines), `Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp` (`280` lines), `Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.metal` (`216` lines), `Engine/Config/World/Terrain/Volumetric/terrain_svt_and_erosion_config.json` (`28` lines).

### 4.1 `64K × 64K` Sparse Virtual Texture Page Table & Deterministic LRU Cache

Covering a `65,536 × 65,536` virtual landscape densely (`RGBA8` albedo/roughness + `RG8` octahedral normal/cavity = `6 B/px`) would require **`24.0 GiB`** of VRAM. `SvtPageCache` compresses this into **`14.17 MiB`** (`<= 16 MiB` hard ceiling, **`1,735×` memory reduction**):

| Component (`SvtPageCache::computeMemoryBudget`) | Formula | Default Size (`64K²`, `128²`, `12×12`, `10` mips) |
|---|---|---|
| **10-Mip Indirection Page Table** | $\sum_{m=0}^{9} (512 \gg m)^2 \times 2\text{ B} = 349{,}525 \times 2\text{ B}$ | **`699,050 B` (`682.67 KiB` = `0.67 MiB`)** |
| **Physical Albedo + Roughness Cache (`RGBA8`)** | $12 \times 12 \times 128^2 \times 4\text{ B}$ | **`9,437,184 B` (`9.00 MiB`)** |
| **Physical Normal + Cavity Cache (`RG8`)** | $12 \times 12 \times 128^2 \times 2\text{ B}$ | **`4,718,592 B` (`4.50 MiB`)** |
| **Total SVT Resident VRAM** | Sum of above | **`14,854,826 B` (`14.17 MiB <= 16.0 MiB`)** |

- **Deterministic LRU Management (`SvtPageCache::requestPage`):** Packs `(vx, vy, mip)` into a 64-bit key `(mip << 32) | (vy << 16) | vx` indexed in `engine::core::FlatHashMap<uint64_t, uint32_t>`. Cache hits update `lastUsedFrame` in O(1); misses allocate a free physical tile or evict the slot with the minimum `lastUsedFrame`, zeroing the evicted page table entry atomically.
- **Continuous Footprint Mip Selection & Half-Texel Border Inset (`TerrainSvtAndErosion.h:351-423`):**
  - `svtComputeContinuousMipFromFootprint(worldFootprintCm, triplanarStretch, params)` (and its derivative counterpart `svtComputeContinuousMipFromDerivatives`) computes a continuous fractional LOD directly from the world pixel footprint and triplanar stretch ratio, feeding `translateVirtualToPhysicalUvLod(virtualUv, continuousMip, ...)`.
  - **Half-Texel Physical Atlas Border Inset (`svtInsetTileAtlasUv`, lines 375–385):** Remaps every local tile coordinate via `halfTexel = 0.5f / tilePx`, `insetU = halfTexel + clamp(localU, 0, 1) * (1 - 2 * halfTexel)` before translating into physical atlas UVs `(physX + insetU) / physTilesX`. Hardware bilinear filters never bleed across adjacent physical cache tiles — even during cold cache misses or coarse-mip fallback.
  - **Mip-Chain Graceful Fallback:** Walks `m = startMip .. params.mipLevels - 1` (and falls back to the coarsest resident finer mip if no coarser parent is resident yet), setting `outHit = (m == startMip)` so missing high-res pages degrade cleanly with zero black tiles or atlas seams.

### 4.2 Slope-Adaptive Triplanar Projection & 3-Tap Simplex Stochastic Texture Bombing

Inside `evalTerrainSvtTriplanar()` (`TerrainSvtAndErosion.h:360-430`), terrain shading eliminates both cliff UV stretching and macro tiling repetition simultaneously:

1. **Continuous Power-Sharpened Triplanar Weights:**
   $$w_i = \frac{\max(|n_i|, 10^{-4})^{p}}{\sum_{j \in \{x,y,z\}} \max(|n_j|, 10^{-4})^{p}}, \qquad p = \text{triplanarSharpness} = 6.0$$
   - On a flat meadow ($\mathbf{n} = (0,0,1)$), $w_z > 0.99$, projecting solely onto world XY (`flatBiome`).
   - On a **`75°` limestone cliff** ($\mathbf{n} = (\sin 75^\circ, 0, \cos 75^\circ)$), naive planar stretch is $1 / \cos 75^\circ = \mathbf{3.86\times}$; OrraMetal's triplanar switches seamlessly to the X-axis projection ($w_x > 0.99$, `cliffBiome = 1u` stratified limestone/slate) yielding effective stretch **`< 1.10×`**.
2. **3-Tap Simplex Stochastic Texture Bombing (`sampleStochasticBombed2D`, lines 273-315):**
   - Skews world UV onto an equilateral simplex triangle lattice (`kSkew = (√3 - 1)/2`, `kUnskew = (3 - √3)/6`).
   - Hashes each of the 3 simplex vertices via deterministic integer hash `svtHash23(vx[k], vy[k])` to obtain an independent rotation angle $\theta_k \in [0, 2\pi)$, UV phase offset, and micro-scale $s_k \in [0.92, 1.08]$.
   - Blends the 3 rotated taps with squared barycentric weights $b_k^2 / \sum b_j^2$, eliminating periodic tile seams across identical integer tile shifts (`worldPos + stochasticTileScaleCm`).
3. **Physical Wetness Coupling (for `SubstrateMaterial`):**
   $$\text{albedo}_{\text{wet}} = \text{albedo} \cdot (1 - 0.42 w), \qquad \alpha_{\text{wet}} = \text{clamp}\big(\alpha \cdot (1 - 0.72 w),\ 0.06,\ 0.98\big)$$

### 4.3 Coupled 2-Pass GPU Shallow-Water Runoff, Hydraulic Gullies & Thermal Talus Erosion

Two ping-pong `RGBA32Float` compute kernels (`TerrainSvtAndErosion.metal:36-216`) execute on a `256 × 256` active watershed (`20 cm` cells = `51.2 m × 51.2 m`) in **`0.029 ms` p50** (budget `< 0.25 ms`), coupling directly into terrain footprints, wheel ruts, and blast craters via `st.w = deformOffsetCm`:

#### Pass 1: `terrainHydroThermalFluxKernel` (4-Pipe Outflow + Symmetric Talus Flux)

- **Effective Terrain Elevation & Hydraulic Head:**
  $$z_C = \text{bedHeightCm} + \text{deformOffsetCm}, \qquad h_C = z_C + (\text{waterDepthCm} + \text{rainRate} \cdot \Delta t)$$
- **Mei Virtual-Pipe Shallow-Water Outflow (Closed Domain Conservation):** For each cardinal neighbor $d \in \{L, R, D, U\}$ inside the grid (`0` flux across domain borders):
  $$f_d^{t+\Delta t} = \max\!\left(0,\ \gamma_{\text{damp}} f_d^t + \Delta t \cdot \frac{a_{\text{pipe}}}{\Delta x}(h_C - h_d)\right)$$
  If $(f_L + f_R + f_D + f_U)\Delta t > w_C$, all four pipes are uniformly scaled by $K = w_C / \big(\Delta t \sum f_d\big)$, guaranteeing water depth never goes negative and global water mass is conserved to FP32 precision (**`< 0.05%` error**).
- **Symmetric Thermal Talus Creep (Non-Oscillatory):** Excess height above critical repose slope $d_{\text{crit}} = \tan(\theta_{\text{repose}}) \cdot \Delta x$ ($\theta_{\text{repose}} = 34^\circ$ default) is computed per neighbor: $e_d = \max(0, (z_C - z_d) - d_{\text{crit}})$. Total solid movement per step is capped at:
  $$\Delta m_{\text{total}} = \min\!\left(0.45 \cdot \max_d e_d,\ r_{\text{talus}} \Delta t \cdot \max_d e_d\right), \qquad \text{talus}_d = \Delta m_{\text{total}} \cdot \frac{e_d}{\sum e_k}$$
  The `0.45 * maxEx` cap guarantees monotonic relaxation (verified: a `60°` sand embankment relaxes smoothly into `(31.0°, 37.5°)` around `34°` with **`< 0.005%` solid mass error**).

#### Pass 2: `terrainHydroThermalStepKernel` (Divergence Update + Sediment + Puddle Mask Export)

1. **Exact Discrete Divergence Water Update:** $w_{\text{new}} = \max\!\big(0,\ w_C + \Delta t (f_{\text{in}} - f_{\text{out}})\big)$ — every outflow from cell $A$ into $B$ is read symmetrically as inflow at $B$, making $\sum w_{\text{new}} \equiv \sum w_{\text{rain}}$ exact.
2. **Conservative Pipe-Advected Sediment + Zero-Sum Hydraulic Dissolve/Deposit:**
   - Advects suspended sediment concentration $c = s / w$ along the exact water pipes.
   - Computes flow velocity $\mathbf{v} = \frac{\Delta x}{2 \bar{w}}\big((f_{\text{in},L}-f_L)+(f_R-f_{\text{in},R}),\ (f_{\text{in},D}-f_D)+(f_U-f_{\text{in},U})\big)$ and local slope $\sin\alpha = \max(\sin_{\min}, |\nabla z| / \sqrt{1 + |\nabla z|^2})$, giving carrying capacity $C = K_{\text{sed}} \cdot \sin\alpha \cdot \|\mathbf{v}\|$.
   - Dissolves (`bedNew -= dissolve; sedNew += dissolve`, capped by `maxDissolveCmPerStep = max(0.1, 0.05 * cellSizeCm)`) when $C > s_{\text{new}}$, or deposits (`bedNew += deposit; sedNew -= deposit`) when $s_{\text{new}} \ge C$. Total solid `bed + sediment` is strictly zero-sum.
3. **Symmetric Talus Application:** `bedNew += (tInL + tInR + tInD + tInU) - (tC.x + tC.y + tC.z + tC.w)`.
4. **Puddle Wetness & Mirror Reflection Mask Export (`puddleWetnessOut`):**
   - `R`: `puddleDepthMm = waterNew * 10.0f`
   - `G`: `wetness01 = clamp(puddleDepthMm / max(0.05, puddleFullWetMm), 0, 1)` → drives `SubstrateMaterial` porosity darkening & roughness collapse
   - `B`: `reflectMask01 = smoothstep(puddleReflectMinMm, puddleReflectFullMm, puddleDepthMm)` (`0.4 mm → 3.0 mm`) → drives `HybridReflections` planar/mirror puddle reflections inside carved footprints & craters
   - `A`: `erosionDelta + talusDelta` (net cm bed elevation change this step)

### 4.4 Exact Byte-Offset Layouts & Texture Channels (`TerrainSvtAndErosion.h`)

```text
Packed 16-bit SVT Page Table Entry (uint16_t)
  Bit:  15 14 13 | 12    | 11 10  9  8 |  7  6  5  4 |  3  2  1  0
       +---------+-------+-------------+-------------+-------------+
       |  unused | valid | residentMip |  physTileY  |  physTileX  |
       |  (3 b)  | 0x1000|   [0..15]   |   [0..15]   |   [0..15]   |
       +---------+-------+-------------+-------------+-------------+

TerrainSvtParams (64 bytes)
+0x00 | virtualSizePx(u32)  | tileSizePx(u32)      | physTilesX(u32)           | physTilesY(u32)
+0x10 | mipLevels(u32)      | pagesPerAxisMip0(u32)| worldSpanCm(f32)          | invWorldSpanCm(f32)
+0x20 | triplanarSharp(f32) | steepCliffCosThr(f32)| stochasticTileScaleCm(f32)| invStochasticScale(f32)
+0x30 | worldOriginXCm(f32) | worldOriginYCm(f32)  | pad0(f32)                 | pad1(f32)

TerrainSvtSampleInput (32 bytes)            TerrainSvtSampleOutput (48 bytes)
+0x00 | worldPosAndSlopeDeg (xyz, w=biome)  +0x00 | albedoAndRoughness (rgb=linAlbedo, w=wetRough)
+0x10 | worldNormalAndWet   (xyz, w=wet01)  +0x10 | triplanarWeights   (wX, wY, wZ, effectiveStretch)
                                            +0x20 | svtUvAndStats      (physU, physV, naiveStretch, hit01)

HydroThermalParams (80 bytes)
+0x00 | width(u32)           | height(u32)         | cellSizeCm(f32)         | invCellSizeCm(f32)
+0x10 | dtS(f32)             | pipeFlowAccel(f32)  | pipeDamping(f32)        | rainRateCmPerS(f32)
+0x20 | evaporationRate(f32) | sedimentCapK(f32)   | dissolveRatePerS(f32)   | depositRatePerS(f32)
+0x30 | minSlopeSin(f32)     | tanAngleRepose(f32) | talusRelaxRatePerS(f32) | puddleFullWetMm(f32)
+0x40 | puddleReflectMin(f32)| puddleReflFull(f32) | maxDissolveCmStep(f32)  | flags(u32: b0R,b1H,b2T)

RGBA32Float Hydro-Thermal Textures (256 x 256 x 16 B = 1.0 MiB each; 4.0 MiB active ping-pong budget)
- stateTex        : R = bedHeightCm,   G = waterDepthCm,  B = suspendedSedimentCm, A = deformOffsetCm
- fluxTex         : R = fluxL (cm/s),  G = fluxR (cm/s),  B = fluxD (cm/s),        A = fluxU (cm/s)
- talusTex        : R = talusL (cm),   G = talusR (cm),   B = talusD (cm),         A = talusU (cm)
- puddleWetnessOut: R = puddleDepthMm, G = wetness01,     B = reflectMask01,       A = netBedDeltaCm
```

### 4.5 Metal Kernel Bindings (`TerrainSvtAndErosion.metal`) & Config Schema

| Kernel Entry Point | Dispatch Grid / TG | `[[texture(N)]]` Bindings | `[[buffer(N)]]` Bindings |
|---|---|---|---|
| `evaluateTerrainSvtTriplanarKernel` | `ceil(sampleCount / 32)` × `32` | *(none)* | `0`: `pageTable`, `1`: `TerrainSvtParams`, `2`: `inputs[]`, `3`: `outputs[]`, `4`: `sampleCount` |
| `terrainHydroThermalFluxKernel` | `ceil(W/16) × ceil(H/16)` × `16×16` | `0`: `stateIn` (r), `1`: `fluxIn` (r), `2`: `stateRainOut` (w), `3`: `fluxOut` (w), `4`: `talusOut` (w) | `0`: `HydroThermalParams` |
| `terrainHydroThermalStepKernel` | `ceil(W/16) × ceil(H/16)` × `16×16` | `0`: `stateRainIn` (r), `1`: `fluxIn` (r), `2`: `talusIn` (r), `3`: `stateOut` (w), `4`: `puddleWetnessOut` (w) | `0`: `HydroThermalParams` |

**Strict JSON Schema (`Engine/Config/World/Terrain/Volumetric/terrain_svt_and_erosion_config.json`):**

| JSON Key | C++ Field (`TerrainSvtAndErosionConfig`) | Default | Valid Range | Notes |
|---|---|---|---|---|
| `schema_version` | *(checked)* | `1` | `== 1` | Loaded via `loadDefaultConfig(registry)` |
| `svt_virtual_size_px` | `svtVirtualSizePx` | `65536` | `[1024, 131072]` | Virtual landscape resolution (`64K²`) |
| `svt_tile_size_px` | `svtTileSizePx` | `128` | `[32, 512]` | `512` mip-0 pages per axis |
| `svt_physical_tiles_x/y` | `svtPhysicalTilesX/Y` | `12` / `12` | `[4, 16]` | `144` physical slots (`<= 16` fits 4-bit field) |
| `svt_mip_levels` | `svtMipLevels` | `10` | `[1, 12]` | Full mip pyramid down to `1×1` page |
| `triplanar_sharpness` | `triplanarSharpness` | `6.0` | `[1.0, 16.0]` | Power exponent for `(wX, wY, wZ)` blend |
| `steep_cliff_threshold_deg` | `steepCliffThresholdDeg` | `60.0` | `[20.0, 85.0]` | Stored as `cos(deg)` (see Section 7.5 audit) |
| `stochastic_tile_scale_cm` | `stochasticTileScaleCm` | `250.0` | `[10.0, 10000.0]` | `2.5 m` simplex bombing lattice scale |
| `erosion_grid_width/height` | `erosionGridWidth/Height` | `256` / `256` | `[32, 1024]` | Active watershed simulation grid |
| `erosion_cell_size_cm` | `erosionCellSizeCm` | `20.0` | `[1.0, 500.0]` | `51.2 m × 51.2 m` domain at `256 × 20 cm` |
| `erosion_dt_s` | `erosionDtS` | `0.05` | `[1e-4, 0.5]` | Hydro-thermal integration timestep |
| `pipe_flow_accel_cm_s2` | `pipeFlowAccelCmS2` | `320.0` | `[1.0, 5000.0]` | Virtual pipe gravitational acceleration |
| `pipe_damping` | `pipeDamping` | `0.96` | `[0.0, 1.0]` | Per-step viscous pipe momentum damping |
| `rain_rate_cm_per_s` | `rainRateCmPerS` | `0.04` | `[0.0, 50.0]` | Active rainfall depth rate (`kHydroFlagRain`) |
| `evaporation_rate_per_s` | `evaporationRatePerS` | `0.0` | `[0.0, 5.0]` | Multiplicative surface drying per second |
| `sediment_capacity_k` | `sedimentCapacityK` | `0.08` | `[0.0, 10.0]` | Carrying capacity scaling coefficient |
| `dissolve_rate_per_s` | `dissolveRatePerS` | `0.25` | `[0.0, 20.0]` | Hydraulic gully scouring rate |
| `deposit_rate_per_s` | `depositRatePerS` | `0.35` | `[0.0, 20.0]` | Sediment deposition rate in low-slope basins |
| `min_erosion_slope_sin` | `minErosionSlopeSin` | `0.01` | `[1e-4, 0.5]` | Prevents zero capacity on flat plains |
| `talus_angle_of_repose_deg` | `talusAngleOfReposeDeg` | `34.0` | `[10.0, 80.0]` | Dry sand/scree critical repose angle |
| `talus_relax_rate_per_s` | `talusRelaxRatePerS` | `4.0` | `[0.0, 50.0]` | Creep speed (capped at `0.45 * maxEx`/step) |
| `puddle_full_wet_mm` | `puddleFullWetMm` | `1.5` | `[0.05, 50.0]` | Water depth producing `wetness01 = 1.0` |
| `puddle_reflect_min/full_mm` | `puddleReflectMin/FullMm` | `0.4` / `3.0` | `[0.05, 50]` / `[0.1, 100]` | Smoothstep range for mirror puddle mask |

---

## 5. `NubisClouds`: Decima Nubis + Nubis³ Volumetric Clouds, Temporal Reprojection & God-Ray/GI Handoff

**Files:** `Engine/World/Clouds/NubisClouds.h` (`276` lines), `Engine/World/Clouds/NubisClouds.hpp` (`316` lines), `Engine/World/Clouds/NubisClouds.metal` (`1,637` lines), `Engine/Config/World/Clouds/nubis_clouds_config.json` (`35` lines), plus cross-system handoff consumers `Engine/Render/Visuals/GtaoAndTemporalVisuals.{h,hpp,metal}` and `Engine/World/GI/VoxelIrradiance.{h,hpp,metal}`.

### 5.1 Zero-Disk-Asset Startup GPU Volume Synthesis

OrraMetal loads **zero heavy 3D cloud textures from disk**. Four Metal compute kernels synthesize every procedural volume once at startup (or on weather/vortex transition) using **threadgroup-cooperative lattice caching** (`4×4×4 = 64` threads sharing one lattice cell across octaves, reducing PCG3D hashes by **`64×`** with bit-exact output):

| Synthesis Kernel | Output Volume & Format | Resident VRAM | Channels & Algorithm |
|---|---|---|---|
| `nubisBuildBaseNoise128` | `128³` `RGBA8Unorm` (mipmapped via blit) | `~10.67 MiB` w/ mips | `R` = Perlin-Worley (`remap(perlinFbm, 0, 1, worleyG, 1)`), `G/B/A` = 3-octave inverted Worley cellular billows (`periods 4, 8, 16, 32`). Fast cooperative path caches `tgPerlinGrad[32]` + `tgWorleyPts[108]` in TG SRAM. |
| `nubisBuildDetailNoise32` | `32³` `RGBA8Unorm` | `128 KiB` | `R/G/B` = high-frequency Worley erosion (`periods 4, 8, 16`), `A` = `period 8` Perlin curl. Fast path caches `tgW4[27]`, `tgW8[27]`, `tgW16[64]`, `tgPerlinGrad[8]`. |
| `nubisBuildWeatherMap` | `512²` `RGBA8Unorm` | `1.00 MiB` | `R` = regional coverage, `G` = precipitation/absorption darkening, `B` = cloud type (`0` stratus, `0.5` stratocumulus, `1` cumulonimbus), `A` = superstorm cyclonic vortex spiral mask (`3`-arm spiral + eye carve). |
| `nubisBuildSdfCloudscape` | `128 × 128 × 64` `RG16Float` | `4.00 MiB` | **Nubis³ Near-Field Frankencloudscape (`< 200 m`)**: `R` = fluid-billow density `[0..1]`, `G` = conservative SDF in metres (`> 0` air, `<= 0` inside cloud) built via smooth-union (`nubisSmin(..., k=14.0)`) of 8 register-only ellipsoid lobes (`kNubisSdfLobes[8]`). |

### 5.2 Radiative Transfer, Cancellation-Free Planetary Math & Internal Superstorm Physics

1. **Cancellation-Free Planetary Shell Intersection (`nubisIntersectPlanetLayer`, `NubisClouds.metal:235-253`):**
   Evaluating Earth-radius spheres ($R = 6{,}360{,}000\text{ m}$) naively in FP32 suffers catastrophic cancellation in $r_0^2 - R_{\text{layer}}^2$. OrraMetal factors the constant term algebraically:
   $$-c = (h_{\text{layer}} - h_{\text{cam}})(2 R + h_{\text{cam}} + h_{\text{layer}}), \qquad t_+ = \frac{-c}{\max(b + \sqrt{b^2 - c},\ 10^{-4})}$$
   and computes planetary height fraction along the ray with **zero divisions and zero `sqrt`s** inside the march loop using precomputed `invTwoRPlanet = 0.5 / (R + midAlt)` (`NubisClouds.metal:697,710`):
   $$h_f(t) = \text{saturate}\!\Big(\big(h_{\text{cam}} - h_{\text{bot}} + t \cdot (d_z + t \cdot (d_x^2 + d_y^2)\cdot \text{invTwoRPlanet})\big) \cdot \text{invLayerThick}\Big)$$

2. **4-Octave Energy-Conserving Dual-Lobe Henyey-Greenstein Multi-Scattering (`nubisMultiScatterEnergy`, `NubisClouds.h:205-228`):**
   - **Dual-Lobe Phase (`nubisDualLobePhase`):** Combines strong forward silver-lining lobe (`kNubisForwardG = 0.80f`) with gentle back-scatter (`kNubisBackwardG = -0.35f`, weight `kNubisDualLobeWeight = 0.72f`):
     $$\Phi_{\text{dual}}(\cos\theta, g_1, g_2) = (1 - w)\,p_{\text{HG}}(\cos\theta, g_2) + w\,p_{\text{HG}}(\cos\theta, g_1)$$
   - **4 Wrenninge/Schneider Multi-Scatter Octaves** (`a_n = b_n = c_n = 0.5^n`, exact geometric series normalization $\sum_{n=0}^{3} 0.5^n = 1.875$):
     $$E_{\text{ms}}(\tau, \cos\theta) = \frac{4\pi}{1.875} \sum_{n=0}^{3} 0.5^n \cdot e^{-\tau \cdot 0.5^n} \cdot \Phi_{\text{dual}}(\cos\theta,\ 0.80 \cdot 0.5^n,\ -0.35 \cdot 0.5^n)$$
   - **GPU Fast Evaluation (`NubisClouds.metal:614-622, 657-663, 746-752`):** Precomputes the 4-element `half4 rayPhaseOct` **once per ray**, then computes all 4 Beer-Lambert exponentials from a **single `exp()` call** via repeated squaring: `e3 = exp(-tau * 0.125h); e2 = e3*e3; e1 = e2*e2; e0 = e1*e1;`, reducing the 4-octave integral to one FP16 `dot(half4(e0,e1,e2,e3), rayPhaseOct)`.
   - **Decima Powder Edge Darkening & Silver-Lining Boost:**
     $$P(\tau) = 1 - e^{-2\tau}, \qquad \text{fwdRel} = 0.28 \cdot \text{smoothstep}(0.78, 0.99, \cos\theta)$$
     $$\text{silverGain} = 1 + \text{silverBoost} \cdot \text{smoothstep}(0.75, 0.995, \cos\theta)$$
     $$E_{\text{final}} = E_{\text{ms}} \cdot \text{silverGain} \cdot \text{mix}\!\big(1,\ \text{mix}(P(\tau_{\text{edge}}),\ 1,\ \text{fwdRel}),\ \text{powderStrength}\big)$$

3. **Two-Pass Raymarch + Widening 6-Tap Sun Cone + Empty-Space Skipping (`nubisEvaluateRay`, lines 542-791):**
   - **Threadgroup Cone Precomp (`NubisConePrecomp`):** Thread `lid == 0` computes all 6 far-field and 6 near-field widening cone UVW offsets, height offsets, and segment lengths once per threadgroup in SRAM.
   - **Pass 1 (`< 200 m`, Nubis³ Near-Field SDF):** Sphere-traces empty space using `sdfM > 0.5 m` (`t += max(sdfM * 0.98, 3.0)`) in up to `32` steps, switching to `dt = 6 m` inside billowing lobes and caching `nubisLightConeNearFast` every 2nd hit unless `|Δdensity| > 0.08`.
   - **Pass 2 (`> 200 m`, Far Tropospheric Layer):** Adaptive coarse (`4× fineStepM`, `baseMip = 2.0`) → fine (`max(spanM / maxSteps, 28 m)`, `1 + 0.06*s` growth) raymarch with exact empty-sky 3D-texture early-out (`if (heightGrad + coverage <= 1.002h) return 0`), conditional `32³` Worley detail erosion (`baseDensity > 0.01 && t < 11 km && transmittance > 0.14`), and 3-to-6-tap distance-adaptive `nubisLightConeFarFast` cached every 3rd hit.
   - **Superstorm Cyclonic Vortex & Internal Lightning (`nubisApplyWindAndVortex`, `nubisEvaluateLightning`):** Rotates sample positions around `vortexCenterM` with eyewall intensification (`eyeCarve * wallFalloff`), and evaluates up to `kNubisMaxLightningBolts = 8` internal thunderhead point flashes with inverse-square + internal Beer-Lambert attenuation (`exp(-localDensity * distM * 0.0045)`). On CPU, `NubisCloudSystem::tick(dtSec)` decays bolt intensities exponentially via `exp(-dtSec * 6.5f)` and prunes bolts below `0.005f`.
   - **Analytical Aerial Perspective:** Tracks opacity-weighted mean cloud distance `meanDistM = weightedDistSum / distWeightSum` and blends horizon haze `aerialT = exp(-meanDistM * aerialPerspective.w)`.

### 5.3 4×4 Bayer Temporal Reprojection, 4K Split Resolve & God-Ray / GI Pipeline

To hit **`< 1.500 ms` at native 4K (`3840 × 2160`) on Apple M5 Max**, `NubisClouds` splits evaluation into 3 compute dispatches (`nubisRaymarchQuarter4x4` → `nubisTemporalResolveFast` → indirect `nubisEvalDiscontinuityEdges`), then hands off cloud transmittance and storm illumination downstream:

```mermaid
flowchart LR
    subgraph Startup["Startup Zero-Disk GPU Synthesis"]
        S1["nubisBuildBaseNoise128 (128^3 + mips)"]
        S2["nubisBuildDetailNoise32 (32^3 Worley)"]
        S3["nubisBuildWeatherMap (512^2 + Vortex)"]
        S4["nubisBuildSdfCloudscape (128x128x64 RG16F)"]
    end

    subgraph Frame4K["Per-Frame 4K Split Cloud Pipeline (< 1.5 ms on M5 Max)"]
        P1["Pass 1: nubisRaymarchQuarter4x4 (960x540, 16x4 TG, 4x4 Bayer + fused edgeArgs reset)"]
        P2["Pass 2: nubisTemporalResolveFast (8x8 TG -> 16x16 px, 2x2 px/thread, 6x6 SRAM cache + 4-tap bilateral history + projective reproj + SIMD ballot)"]
        P3["Pass 3: nubisEvalDiscontinuityEdges (Indirect dispatch, 64T/TG, 0 TGs in steady open sky)"]
        P1 -->|"quarterCloud + quarterDepth"| P2
        P2 -->|"edgePixels + atomic_fetch_max edgeArgs"| P3
    end

    subgraph Downstream["Downstream Volumetric & GI Consumers"]
        G1["GtaoAndTemporalVisuals::cloudGodRayFroxelKernel (projects sun rays onto texCloudShadowMap)"]
        G2["GtaoAndTemporalVisuals::cloudGodRayCompositeKernel (single 3D trilinear froxel composite)"]
        GI["VoxelIrradiance::IrradianceSampleParams (overcast + dynamicLightningRgb + lightningDir)"]
    end

    S1 & S2 & S3 & S4 --> P1
    S1 & S2 & S3 & S4 --> P3
    P2 & P3 -->|"RGBA16F Resolved Sky + Transmittance"| G1
    G1 -->|"3D Froxel Grid (inScatter, trans)"| G2
    P2 -->|"Superstorm coverage + active bolts"| GI
```

#### High-Occupancy `nubisTemporalResolveFast` & Zero-Compromise Silhouette Temporal Integrity (`NubisClouds.metal:1181-1695`)

1. **SRAM 6×6 Block Cache + O(1) Sky Clamp:** Each `8×8` threadgroup covers `16×16` full-res pixels (`4×4` quarter blocks + 1-block cross halo = `36` entries in `tgCloud[36]` / `tgDepth[36]`). Only `16` lanes precompute padded 5-tap cross-neighborhood bounds `tgSkyMin[16]` / `tgSkyMax[16]` once per `4×4` block (`16×` less clamping work).
2. **Permanent Silhouette Edge Disocclusion (No `frameIdx < 16u` Kill-Switch):** Silhouette disocclusion rejection and edge-list emission execute unconditionally on **every frame** (the legacy `frameIdx < 16u` startup bypass has been removed), preventing ghosting halos behind foreground silhouettes during the first second after startup or camera cuts.
3. **Depth-Weighted Bilateral 4-Tap Bilinear History Reconstruction (`nubisSampleHistoryBilateral`, `NubisClouds.metal:1183-1248`):** Eliminates the classic 1-pixel point-depth vs. bilinear-history mismatch across foreground/sky silhouettes by testing all 4 bilinear footprint taps against `prevDepthTex` with matching sky/foreground classification and Gaussian depth weighting (`exp(-3 * (relDiff / relThresh)^2)`). When all 4 history taps are disoccluded (`wSum <= 1e-4`), the resolve falls back to a current-frame depth-weighted bilateral 3×3 spatial filter (`alpha = 1.0`, or exact ray evaluation) rather than blending unclamped stale history.
4. **Exact Per-Pixel Projective Reprojection Across `2×2` Quads (`2.25` float4 FMAs/px):** Uses CPU-precomputed `currClipToPrevClip = prevViewProj * invViewProj`, stepping `baseClip00` incrementally across the `2×2` quad (`stepX`, `stepY`) with exact perspective division per pixel so camera roll and wide-FOV perspective turns never shear distant sky clouds. The 2×2 sky-quad ultra-fast path (`historyCloud.read(px)`) is restricted **strictly to static cameras** (`isStaticCam`) over open sky blocks; moving cameras always run exact per-pixel projective reprojection and trailing-silhouette validation (`|velocityPx|^2 > 0.5625`, i.e., `> 0.75 px`).
5. **Guarded SIMD Edge Compaction:** Over `99%` of steady-state SIMD groups satisfy `!simd_any(localCount != 0u)` and skip atomics completely. Edge SIMD groups use fast `simd_ballot`/`popcount` (when `maxLaneCnt <= 1`) or `simd_prefix_exclusive_sum`, updating `edgeArgs.threadgroupsX` directly via `atomic_fetch_max` — eliminating any separate finalize dispatch or barrier.
6. **Cloud-Shadow → Volumetric God-Rays (`GtaoAndTemporalVisuals.metal:577-682`):** `cloudGodRayFroxelKernel` performs a single-pass fused Z-sweep across logarithmic froxel depth slices (`nearCm * powr(far/near, fz/dimZ)`), projecting each froxel's world position along `sunDir` onto the cloud shadow plane (`cloudWorldXY = worldPos.xy + sunDir.xy * (dzCloud / max(sunDir.z, 0.08))`), sampling `texCloudShadowMap`, integrating dual-lobe Mie Henyey-Greenstein scattering (`0.85 * HG(g) + 0.15 * HG(-0.25)`), and compositing via a single 3D trilinear lookup in `cloudGodRayCompositeKernel` (`base.rgb * vol.a + vol.rgb`).
7. **Superstorm → `VoxelIrradiance` GI Handoff (`VoxelIrradiance.metal:659-835`):** `NubisCloudSystem`'s storm coverage and peak active `NubisLightningBolt` map directly into `IrradianceWeatherState::overcast` (tinting L1-SH indirect bounce toward `overcastTint` by `overcast * 0.72h`) and `dynamicLightningRgb` / `lightningDir` (injecting directional sky-occluded lightning bounce into every scene receiver). Downstream `VoxelIrradiance` further enforces **normal-weighted trilinear SH probe rejection** (eliminating thin-wall light leaks), **continuous `1³ <-> 8³` fine-voxel to brick-summary blending** (`sampleVoxelCascadeContinuous`, `lodT = saturate(log2(max(coneDiamCm / voxSize, 1.0)) / 3.0)`), and deterministic per-voxel **Cranley-Patterson azimuthal rotation** (`voxelCranleyPattersonPhi`) plus IGN start jitter for noise-free glossy cones. See [WorldPartitionAndClusterLodDag.md](WorldPartitionAndClusterLodDag.md#92-voxelirradiance-shared-gi-integration-reference-engineworldgivoxelirradiancehhpp) for full open-world GI and vista/hydrology coupling details.

### 5.4 Exact Byte-Offset Layouts (`NubisClouds.h`)

```text
NubisSynthParams (64 bytes)                     NubisLightningBolt (32 bytes)
+0x00 | weatherOriginScale : float4 (ox,oy,span,t) +0x00 | posRadiusM     : float4 (xyz m, w=radiusM)
+0x10 | coverageParams     : float4 (cov,p,type,s) +0x10 | colorIntensity : float4 (hdrRgb, w=flash01)
+0x20 | vortexParams       : float4 (uvX,uvY,r,I)
+0x30 | sdfBoxHalfExtM     : float4 (halfM, dScale) NubisEdgeIndirectArgs (16 bytes)
                                                    +0x00 | threadgroupsX(atomic u32), Y(u32), Z(u32), pixelCount(atomic u32)

NubisParams (688 bytes = 192 + 240 + 256, 16-byte aligned)
+0x000 ( 64B) | invViewProj        : float4x4 (NDC [-1,1], rev-Z [1,0] -> world cm)
+0x040 ( 64B) | prevViewProj       : float4x4 (world cm -> prev clip space)
+0x080 ( 64B) | currClipToPrevClip : float4x4 (prevViewProj * invViewProj)
+0x0C0 ( 16B) | cameraPosCm        : float4   (xyz = cam world cm, w = nearPlaneCm)
+0x0D0 ( 16B) | sunDirIntensity    : float4   (xyz = unit sunDir Z-up, w = radiance scale)
+0x0E0 ( 16B) | sunColor           : float4   (rgb = sun color, w = silverLiningBoost)
+0x0F0 ( 16B) | ambientBottom      : float4   (rgb = ground bounce, w = powderStrength [0..1])
+0x100 ( 16B) | ambientTop         : float4   (rgb = zenith sky, w = extinctionScale m^-1)
+0x110 ( 16B) | layerAltitudeM     : float4   (botM, topM, planetRadiusM, detailErosionScale)
+0x120 ( 16B) | windAndTime        : float4   (unitWindXY, windSpeedMps, timeSec)
+0x130 ( 16B) | windShearVortex    : float4   (topShearM, swirlRate, vortexRadiusM, stormIntensity)
+0x140 ( 16B) | vortexCenterM      : float4   (xyz = vortex center m, w = weatherTileSpanM)
+0x150 ( 16B) | nearFieldAnchorM   : float4   (xyz = SDF volume center m, w = nearFieldRadiusM)
+0x160 ( 16B) | nearFieldHalfExtM  : float4   (xyz = SDF half-extents m, w = sdfDensityMultiplier)
+0x170 ( 16B) | aerialPerspective  : float4   (rgb = horizon inscatter, w = aerialExtinction m^-1)
+0x180 ( 16B) | renderConfig       : float4   (fullW, fullH, depthDiscontinuityThresh, temporalAlpha)
+0x190 ( 16B) | precompParams      : float4   (skyReprojDepth, 0.5/(R+mid), 1/thick, 1/weatherSpan)
+0x1A0 ( 16B) | frameAndFlags      : uint4    (frameIndex, activeBoltCount, maxFarSteps, NubisFlagBits)
+0x1B0 (256B) | bolts[8]           : NubisLightningBolt[8] (8 * 32 B)
```

**`NubisFlagBits`:** `kNubisFlagTemporal = 1<<0`, `kNubisFlagForceFullEval = 1<<1`, `kNubisFlagNearFieldSdf = 1<<2`, `kNubisFlagSuperstorm = 1<<3`, `kNubisFlagAerialPerspective = 1<<4`, `kNubisFlagStaticCamera = 1<<5`.

### 5.5 Metal Kernel Bindings (`NubisClouds.metal` & God-Ray Handoff) & Config Schema

| Kernel Entry Point | Dispatch Grid / TG | `[[texture(N)]]` Bindings | `[[buffer(N)]]` Bindings |
|---|---|---|---|
| `nubisBuildBaseNoise128` | `128³` / `4×4×4` TG | `0`: `outNoise` (3D w) | `0`: `NubisSynthParams` |
| `nubisBuildDetailNoise32` | `32³` / `4×4×4` TG | `0`: `outDetail` (3D w) | `0`: `NubisSynthParams` |
| `nubisBuildWeatherMap` | `512²` / `16×16` TG | `0`: `outWeather` (2D w) | `0`: `NubisSynthParams` |
| `nubisBuildSdfCloudscape` | `128×128×64` / `4×4×4` TG | `0`: `outSdf` (3D w) | `0`: `NubisSynthParams` |
| `nubisRaymarchQuarter4x4` | `quarterDims` / `16×4` TG | `0`: `depth`, `1`: `base128`, `2`: `detail32`, `3`: `weather`, `4`: `sdf`, `5`: `outQCloud`, `6`: `outQDepth` | `0`: `NubisParams`, `1`: `edgeArgs` (rw) |
| `nubisTemporalResolve` | `fullDims` / `16×16` TG | `0`: `currD`, `1`: `prevD`, `2`: `qCloud`, `3`: `qDepth`, `4`: `hist`, `5`: `base128`, `6`: `detail32`, `7`: `weather`, `8`: `sdf`, `9`: `outResolved` | `0`: `NubisParams` |
| `nubisTemporalResolveFast` | `resolveFastTGs` / `8×8` TG | `0`: `currD`, `1`: `prevD`, `2`: `qCloud`, `3`: `qDepth`, `4`: `hist`, `5`: `outResolved` | `0`: `NubisParams`, `1`: `outEdgePixels`, `2`: `edgeArgs`, `3`: `maxEdgePixels` |
| `nubisEvalDiscontinuityEdges` | Indirect `edgeArgs` / `64×1` | `0`: `currD`, `1`: `base128`, `2`: `detail32`, `3`: `weather`, `4`: `sdf`, `5`: `outResolved` | `0`: `NubisParams`, `1`: `edgePixels`, `2`: `edgeArgsRaw`, `3`: `maxEdgePixels` |
| `cloudGodRayFroxelKernel` | `froxelDimXY` | `0`: `texCloudShadowMap`, `1`: `outFroxelGrid` (3D w) | `0`: `GtaoTemporalUniforms` |
| `cloudGodRayCompositeKernel` | `viewportXY` | `0`: `texDepth`, `1`: `texSceneIn`, `2`: `texFroxelGrid`, `3`: `outSceneHdr` | `0`: `GtaoTemporalUniforms` |

**`NubisWeatherPreset` Calibration (`NubisClouds.hpp:151-186`):**

| Preset | `coverage` | `precipitation` | `cloudType` | `superstormIntensity` | `windSpeedMps` | `windTopShearM` |
|---|---|---|---|---|---|---|
| `Clear` (`0`) | `0.24` | `0.06` | `0.30` | `0.0` | `8.0` | `350.0` |
| `FairCumulus` (`1`) | `0.56` | `0.22` | `0.55` | `0.0` | `14.0` | `650.0` |
| `OvercastStratus` (`2`) | `0.84` | `0.58` | `0.18` | `0.0` | `16.0` | `480.0` |
| `Superstorm` (`3`) | `0.88` | `0.85` | `0.96` | `1.0` | `32.0` | `1100.0` |

**Strict JSON Schema (`Engine/Config/World/Clouds/nubis_clouds_config.json`):**

| JSON Key | C++ Field (`NubisCloudConfig`) | Default | Valid Range (`fromConfig`) | Runtime Clamp / Notes |
|---|---|---|---|---|
| `schema_version` | *(checked)* | `1` | `== 1` | Required strict schema |
| `coverage` / `precipitation` / `cloud_type` | `coverage` / `precipitation` / `cloudType` | `0.56` / `0.24` / `0.55` | `[0.0, 1.0]` | Weather map synthesis bias |
| `seed` | `seed` | `1.0` | `[-1e6, 1e6]` | Deterministic PCG3D seed |
| `cloud_bottom_m` / `cloud_top_m` | `cloudBottomM` / `cloudTopM` | `1500.0` / `5000.0` | `[100, 20000]` / `[500, 40000]` | Tropospheric layer shell |
| `planet_radius_m` | `planetRadiusM` | `6360000.0` | `[100000, 1e8]` | Earth shell radius (m) |
| `detail_scale` | `detailScale` | `1.0` | `[0.01, 16.0]` | Floored to `0.25` in `nubisEvaluateRay` |
| `extinction_scale` | `extinctionScale` | `0.009` | `[0.0, 1.0]` | Floored to `0.001` CPU / `0.005` GPU |
| `powder_strength` | `powderStrength` | `1.0` | `[0.0, 2.0]` | Clamped to `[0.0, 1.0]` in `makeFrameParams` |
| `silver_lining_boost` | `silverLiningBoost` | `0.85` | `[0.0, 8.0]` | Forward-scatter rim gain |
| `wind_dir` / `wind_speed_mps` / `wind_top_shear_m` | `windDir` / `windSpeedMps` / `windTopShearM` | `[0.866, 0.5]` / `14.0` / `650.0` | `[-1,1]²` / `[0,200]` / `[-1e4,1e4]` | Drift + altitude shear |
| `weather_tile_span_m` | `weatherTileSpanM` | `36000.0` | `[500.0, 500000.0]` | `36 km` world weather tile |
| `vortex_center_m` / `vortex_radius_m` / `vortex_swirl_rate` | `vortexCenterM` / `vortexRadiusM` / `vortexSwirlRate` | `[6500,0,2800]` / `5500.0` / `0.55` | `[-1e6,1e6]³` / `[100,2e5]` / `[-10,10]` | Cyclonic superstorm swirl |
| `superstorm_intensity` | `superstormIntensity` | `0.0` | `[0.0, 1.0]` | Sets `kNubisFlagSuperstorm` when `> 0.001` |
| `near_field_anchor_m` / `near_field_half_ext_m` | `nearFieldAnchorM` / `nearFieldHalfExtM` | `[0,0,120]` / `[180,180,90]` | `[-1e6,1e6]³` / `[1,50000]³` | Nubis³ SDF box transform |
| `near_field_radius_m` / `near_field_density_scale` | `nearFieldRadiusM` / `nearFieldDensityScale` | `200.0` / `1.0` | `[1, 50000]` / `[0, 16]` | Pass 1 ↔ Pass 2 boundary |
| `aerial_horizon_color` / `aerial_extinction_per_m` | `aerialHorizonColor` / `aerialExtinctionPerM` | `[0.42,0.56,0.78]` / `2.6e-5` | `[0,4]³` / `[0,0.1]` | Analytical horizon haze |
| `max_far_steps` | `maxFarSteps` | `48` | `[4, 256]` | Floored to `16` in `nubisEvaluateRay` |
| `depth_discontinuity_thresh` | `depthDiscontinuityThresh` | `0.04` | `[0.0, 1.0]` | Floored to `0.02` in resolve kernels |
| `temporal_blend_alpha` | `temporalBlendAlpha` | `0.25` | `[0.01, 1.0]` | Clamped to `[0.05, 1.0]` in resolve kernels |
| `enable_temporal` / `enable_near_field_sdf` / `enable_aerial_perspective` / `force_full_eval` | `bool` flags | `true` / `true` / `true` / `false` | `bool` | Packed into `NubisFlagBits` |

---

## 6. `DestructionSystem`: Anisotropic Structural Fracture, Cantilever Collapse & Event-Driven 0 Hz Execution

**Files:** `Engine/World/Destruction/DestructionSystem.hpp` (`2,846` lines), `Engine/Config/World/Destruction/destruction_system_config.json` (`17` lines), verified in `tests/CombatDestructionTest.cpp` and `tests/VolumetricTerrainDeformationTest.mm`.

### 6.1 Physical Calibration Across 5 Structural Material Archetypes

Rather than using uniform health bars or isotropic Voronoi shattering, `DestructionSystem` models pre-partitioned structural cell graphs (convex architectural blocks or pre-fractured Voronoi sub-cells up to `kMaxStructuralCells = 128`, `kMaxStructuralBonds = 384`, `kMaxStructuralAdj = 768`, `kMaxDetachedIslands = 32`, `kMaxStructuresInWorld = 64`) governed by **Griffith fracture energy $G_c$**, **Mohr-Coulomb mortar clamping**, **Weibull weakest-link flaw dispersion** $w = (-\ln u)^{1/m} \in [0.55, 1.55]$, **USDA Wood Handbook orthotropic grain alignment**, and **Von Mises ductile plastic hinge bending**:

| `StructuralMaterialKind` | $\rho$ (`kg/m³`) | $E$ (`GPa`) | $K_{Ic}$ (`MPa√m`) | $G_c$ Split / Cross (`J/m²`) | $\sigma_t$ Perp / Par (`MPa`) | $\sigma_c$ / $\tau$ (`MPa`) | $\mu_{\text{MC}}$ | Weibull $m$ | $\sigma_y$ (`MPa`) / $\varepsilon_f$ | $c_{\text{wave}}$ (`m/s`) / Hop Att. | Spall Ratio / Phys Slot / Splinters |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `MasonryStone` (`0`) | `2410` | `24` | `0.75` | `180` / `180` | `0.42` / `0.42` | `28` / `0.95` | `0.68` | `6.5` | `0.42` / `0.00` | `3150` / `0.58` | `0.016` / `11` / `false` |
| `Timber` (`1`) | `670` | `12` | `0.42` | `320` / `4200` | `3.20` / `48.0` | `36` / `8.20` | `0.25` | `9.5` | `3.20` / `0.035` | `4200` / `0.66` | `0.012` / `14` / `true` |
| `CastWroughtIron` (`2`) | `7860` | `195` | `42.0` | `3800` / `3800` | `210` / `210` | `520` / `135` | `0.05` | `28.0` | `155` / `0.14` | `5100` / `0.78` | `0.004` / `13` / `false` |
| `LeadedGlass` (`3`) | `2510` | `70` | `0.75` | `120` / `120` | `12.0` / `12.0` | `350` / `9.50` | `0.05` | `5.0` | `12.0` / `0.00` | `5200` / `0.84` | `0.028` / `12` / `true` |
| `PlasterCeramic` (`4`) | `2050` | `10` | `0.28` | `45` / `45` | `0.85` / `0.85` | `12` / `0.70` | `0.35` | `6.0` | `0.85` / `0.00` | `2200` / `0.45` | `0.048` / `6` / `false` |

### 6.2 Structural Cell & Bond Fracture State Machine

```mermaid
stateDiagram-v2
    [*] --> Intact : "addCell + finalizeGraph (coincident face contact <= 1.25 cm, gravity clamping)"

    Intact --> Fatigued : "Brittle/Timber util in (0.32, 1.0) -> bond.damage += realizedAdd, cell.fatigue += 0.5*add"
    Intact --> DuctileYielded : "CastWroughtIron Von Mises util > 0.72 -> plasticStrain += dStrain, plasticBendRad += 1.6*dStrain"

    Fatigued --> WavefrontFractured : "Cumulative damage >= 0.999 or subsequent impact util >= fatigueFactor"
    Intact --> WavefrontFractured : "Direct impact util >= 1.0 and remainingEnergyJ >= 0.35 * remFractureJ"
    DuctileYielded --> WavefrontFractured : "plasticStrain >= fracturePlasticStrain (0.14) and energy >= 0.25 * remFractureJ"

    Intact --> CantileverCollapsed : "solveCantileverCore: gravity moment + shear >= fatigueFactor^2 (up to 8 cascade passes)"
    Fatigued --> CantileverCollapsed : "Damaged bond fails under redistributed gravity load"
    DuctileYielded --> CantileverCollapsed : "CastWroughtIron cantilever increments plasticStrain += 0.08 until fracture"

    WavefrontFractured --> DetachedRigidIsland : "newlyDetached = wasIntact & (~supported) -> Bitset128 island BFS + 3x3 Steiner inertia"
    CantileverCollapsed --> DetachedRigidIsland : "Unsupported span peels with gravitational torque impulse"

    DetachedRigidIsland --> FallingDebrisStrike : "DebrisDetachedEvent -> makeFallingDebrisStrike -> combat::resolveStrikeDirect"
    DetachedRigidIsland --> Intact : "StructuralInstanceState::resetFromTopology (O(k_dirty) reset)"
```

### 6.3 Zero-Allocation Wave 1 + Wave 2 Solver Pipeline (`solveImpactCore`)

Both `DestructibleStructure` (monolithic) and `StructuralTopologyResource` + `StructuralInstanceState` (Decima split) share one templated solver core (`detail::solveImpactCore`, `DestructionSystem.hpp:1136-1530`) guaranteeing exact numerical parity with **zero runtime heap allocations**:

1. **NEON Input Validation & 4-Wide AoSoA-4 Broadphase (`lines 1138-1290`):**
   - Validates `style.valid()`, finite vectors, unit normal (`0.90 <= |n|^2 <= 1.10`), and `energyJ >= 0` in 4-wide ARM NEON vector compares.
   - Sweeps `CellAabbQuad4` (`96 B`, 4 cells/NEON load) skipping any 4-cell block with `(wasIntact & 0xF) == 0`, preserving lowest-index tie-breaking and exiting early on `bestDistSq == 0.0f` for non-shockwave hits (`45 cm` reach cutoff; `Shockwave` seeds every intact cell inside `blastRadiusCm` with `att = 1 / (1 + d / (0.65 * shockR))`).
2. **Bounded 5-Hop CSR Wavefront Stress Propagation (`kMaxWavefrontHops = 5`, `lines 1292-1489`):**
   - Uses precomputed 64-byte `BondHot` records (zero runtime divides, sqrts, or `materialProps()` lookups in the hot loop) and `Bitset384 bondProcessed`.
   - **Axis-Aligned Normal Projection:** Uses `nCode = (flags >> 4) & 7` (`0..5` → `±X, ±Y, ±Z`) so axial impulse is a single scalar component lookup and `shearSq = max(0, effImpSq - axialNs^2)`.
   - **Modality Multipliers:** `Blunt` (`1.25×` tension, `1.20×` shear), `Shockwave` (`1.45×` tension, `1.15×` shear), `Thrust` (`1.65×`/`1.55×` at hop 0, `0.45×` beyond), `Cut` (`0.85×` tension, `1.85²` shear on Timber/Plaster/Glass vs `0.65²` on Stone/Iron), `LeadedGlass` spiderweb boost (`4.41×` radial, `3.0625×` concentric).
   - **Brittle / Mohr-Coulomb / Orthotropic Fracture:** Under compression (`axialNs > 0`), mortar shear resistance increases via `denom = shearDenomBase + frictionScale * axialNs`; under tension (`axialNs < 0`), tensile stress uses `invAxialTensile`. When `rawUtilSq >= fatigueFactor^2` and `remainingEnergyJ >= 0.35 * remFractureJ`, the bond breaks, deducting `paidJ = min(remainingEnergyJ, remFractureJ)` from the wave budget (`PlasterCeramic` marks both endpoints `cell_flags::kSpalled`). Sub-critical hits (`util > 0.32`) accumulate monotonic fatigue `bond.damage` (`fatigueFactor = max(0.15, 1 - 0.68 * damage)`), shattering once `damage >= 0.999`.
   - **Ductile `CastWroughtIron` Path:** Evaluates Von Mises equivalent stress $\sigma_{\text{eq}}^2 = (|\sigma_n| + 0.85 \sigma_{\text{bend}})^2 + 3 \tau^2$. Above `0.72` utilization, absorbs plastic hinge work `yieldPa * dStrain * hingeVolM3`, bends adjacent cells (`plasticBendRad += actualStrain * 1.6`), and only tears once `plasticStrain >= 0.14`.
3. **Reverse-Topological Gravitational Cantilever Collapse (`solveCantileverCore`, `lines 626-835`):**
   - Runs up to `8` cascade passes. Each pass performs a single register-pruned BFS from `anchoredMask & intactCells`, lazily tracking opposing external anchor envelopes (`extMinX/MaxX/MinY/MaxY`) via a single `16 B` `Bitset128`.
   - Accumulates subtree mass & horizontal center-of-mass `(subMass, subMx, subMy)` bottom-up using 32-byte `CellCantPrecomp` records (`0` `cells[]` loads).
   - Evaluates zero-division bending + shear utilization on each tree edge's parent bond (`mLeverSqM < 0.0144 * mSubSq` skips vertical columns within `12 cm` lever arm):
     $$\big(m_{\text{lever}}^2 \cdot c_{\text{bend}}^2 + m_{\text{sub}}^2 \cdot c_{\text{shear}}^2\big) \cdot s_{\text{relief}}^2 \ge f_{\text{fatigue}}^2$$
   - **Twin-Pier Arch Redundancy Relief:** When an opposing anchor lies on the opposite side of the bond from the subtree's center of mass (`mSub * (projX + projY) > 0.25 * (mdx^2 + mdy^2)`), arch compression reduces bending load by `reliefScaleSq = 0.18^2 * dramaScaleSq`, keeping intact stone archways and timber galleries 100% statically stable (`checkStaticEquilibrium() == 0`) while triggering authentic cantilever collapse the instant one pier or front post is destroyed.
4. **Energy-Conserving Rigid Island Construction (`buildDetachedIslandsCore`, `lines 838-1061`):**
   - Finds all detached cells in 2 bitwise ops: `newlyDetached = wasIntact & (~supported)`.
   - Decomposes `newlyDetached` into connected islands via pure register `Bitset128` BFS (fast-pathing 1-cell islands with exact diagonal `selfI00/11/22` and zero `3×3` solve).
   - For multi-cell islands, sums precomputed double-precision origin-shifted `CellMomentPrecomp` (`128 B`) records in a **single pass** and applies Steiner's parallel-axis theorem to build the exact `3×3` symmetric inertia tensor $I$, solving $I \boldsymbol{\omega} = \mathbf{L}$ analytically via `solveInertia3x3()` (adding gravitational peel torque if `cantileverCollapseBonds > 0`).
   - Enforces **strict post-fracture energy conservation**: reserves `dustWorkJ = min(0.15 * surplus, (fractureWorkJ + plasticWorkJ) * spallDustRatio * dustPlumeScale)`, then scales `vLocalMps` and `omegaLocalRadS` by `sqrt(islandBudgetJ / rawKe)` whenever `rawKe > islandBudgetJ` before applying `style.debrisVelocityScale` and `style.angularSpinScale`. Each cell receives exact rigid-body velocity $\mathbf{v}_i = \mathbf{v}_{\text{cm}} + \boldsymbol{\omega} \times \mathbf{r}_i$.

### 6.4 Decima Resource/Instance Split, `DestructionWorld` & 0 Hz Event-Driven Scheduler

- **Decima Resource / Instance Split (`lines 2026-2329`):**
  - `StructuralTopologyResource`: immutable shared asset holding `cells`, `bonds`, `adj`, `cellAabbQuads`, `cellCant`, `cellMoments`, `bondsHot`, and initial bitsets (`StructuralTopologyResource::fromStructure(s)`).
  - `StructuralInstanceState` (`alignas(128)`): compact per-instance mutable state (`< 1 KiB` active working set for a 13-cell archway). `resetFromTopology(topo)` uses `dirtyAdjCells`, `damagedBondMask`, `yieldedBondMask`, `fatiguedCellMask`, and `plasticCellMask` for **O(`k_dirty`) resets** (`~58×` smaller than copying `DestructibleStructure`).
- **Stack-Safe `DestructionWorld` (`lines 2450-2567`):** Heap-backed pool (`std::array<std::unique_ptr<DestructibleStructure>, 64>` + reusable `std::unique_ptr<FractureResult> scratch`) with `static_assert(sizeof(DestructionWorld) <= 4096)` (`528 B`), permanently eliminating a `2.20 MiB` stack overflow on `512 KiB` macOS worker threads while keeping `dispatchSpatialImpact()` 100% zero-allocation after structure insertion.
- **0 Hz `Domain::FractureDeformation` (`DestructionContract`, `makeFractureTickEffect`):**
  - **Consumes:** `events::CombatImpactEvent`, `events::RigidContactEvent` (wakes at exact causal nanosecond; executes `0` times / `0 CPU` when idle).
  - **Emits:** `StructureBreachedEvent` (ring `128`, exposes `shelterLossDelta`, `gasVentilationDelta`, `navPermeabilityDelta` for rain, gas/smoke, and HTN AI flanking), `DebrisDetachedEvent` (ring `256`), `DestructionDustEvent` (ring `256`), and `events::HtnAlertEvent` (`alertKind = 100u`, structural collapse acoustic alert).
  - **Falling Debris → Combat Bridge:** `makeFallingDebrisStrike()` & `resolveFallingDebrisImpact()` convert any `DebrisDetachedEvent` + fall time into a full kinetic `combat::StrikeInput` (`Cut` for `LeadedGlass`, `Blunt` otherwise, with `0.5*m*v^2 + 0.5*ω^T I ω` energy).
- **5 Calibrated Procedural Builders (`lines 2657-2844`):**
  1. `buildMasonryPillar(id, origin, width=60, height=320, courses=8, seed=101)`
  2. `buildStoneArchway(id, origin, span=240, pierHeight=220, thickness=55, seed=202)` (`13` cells: 2×4 pier courses + 5 voussoir crown blocks)
  3. `buildTimberGallery(id, origin, span=300, depth=180, height=240, seed=303)` (`24` cells: 3 ledger + 9 front post segments + 3 joists + 9 stone deck slabs)
  4. `buildCastIronBalustrade(id, origin, length=240, height=105, seed=404)` (`13` cells: 2 newels + 8 rails + 3 balusters)
  5. `buildLeadedGlassWindow(id, origin, width=140, height=190, cols=4, rows=5, seed=505)` (`4` masonry frame cells + `cols × rows` spiderweb-tagged glass panes)

### 6.5 Exact Byte-Offset Layouts (`DestructionSystem.hpp`) & Config Schema

```text
StructuralCell (64 bytes, alignas(64))        StructuralBond (64 bytes, alignas(64))
+0x00 (12B) | localPosCm[3]     : float[3]    +0x00 (12B) | centroidCm[3]       : float[3]
+0x0C (12B) | halfExtCm[3]      : float[3]    +0x0C ( 4B) | areaM2              : float
+0x18 (12B) | grainAxis[3]      : float[3]    +0x10 ( 4B) | invPulseArea        : float
+0x24 ( 4B) | massKg            : float       +0x14 ( 4B) | invPulseSecMod      : float
+0x28 ( 4B) | fatigue           : float       +0x18 ( 4B) | invSectionModulusM3 : float
+0x2C ( 4B) | plasticBendRad    : float       +0x1C ( 4B) | fractureWorkJ       : float
+0x30 ( 4B) | firstAdj          : uint32_t    +0x20 ( 4B) | strengthScale       : float (Weibull)
+0x34 ( 2B) | adjCount          : uint16_t    +0x24 ( 4B) | baseTensilePa       : float
+0x36 ( 2B) | islandId          : uint16_t    +0x28 ( 4B) | baseCompPa          : float
+0x38 ( 2B) | shelterOcclBits   : uint16_t    +0x2C ( 4B) | baseShearPa         : float
+0x3A ( 1B) | material          : uint8_t     +0x30 ( 4B) | damage              : float
+0x3B ( 1B) | flags (A/I/S/L)   : uint8_t     +0x34 ( 4B) | plasticStrain       : float
+0x3C ( 4B) | weibullSeed       : uint32_t    +0x38 ( 4B) | normalCompressionPa : float (Mohr-Coulomb)
                                              +0x3C ( 4B) | cellA(u8), cellB(u8), flags|nCode(u8), mat(u8)

BondHot (64 bytes, alignas(64))               CellCantPrecomp (32 bytes, alignas(32))
+0x00 (12B) | centroidCm[3]     : float[3]    +0x00 | massKg(f32), massXCm(f32), massYCm(f32), posXCm(f32)
+0x0C ( 4B) | areaM2            : float       +0x10 | posYCm(f32), firstAdj(u32), adjCount(u16), pad(u16)
+0x10 ( 4B) | fractureWorkJ     : float
+0x14 ( 4B) | invAxialTensile   : float       CellAabbQuad4 (96 bytes, alignas(32), 4 cells/NEON load)
+0x18 ( 4B) | invAxialComp      : float       +0x00 | minX[4], maxX[4], minY[4], maxY[4], minZ[4], maxZ[4]
+0x1C ( 4B) | shearDenomBase    : float
+0x20 ( 4B) | invShearDenomSq   : float       CellMomentPrecomp (128 bytes, alignas(64), fp64 Steiner)
+0x24 ( 4B) | invBendTensileSq  : float       +0x00 | mass, mxCm, myCm, mzCm (4 x f64)
+0x28 ( 4B) | frictionScale     : float       +0x20 | i00Orig, i11Orig, i22Orig, i01Orig (4 x f64)
+0x2C ( 4B) | cantBendCoeffSq   : float       +0x40 | i02Orig, i12Orig, selfI00, selfI11 (4 x f64)
+0x30 ( 4B) | cantShearCoeffSq  : float       +0x60 | selfI22, invSelfI00, invSelfI11, invSelfI22 (4 x f64)
+0x34 ( 4B) | boostScaleSq      : float
+0x38 ( 4B) | cutShearMultSq    : float       StructuralInstanceState Cache-Line Layout (alignas(128))
+0x3C ( 4B) | cellA,cellB,flags,interfaceMat  Line 0 (0..127 B)   : topology*, pose, intactCellMask, intactBondMask
                                              Line 1+ (128..447 B): dirtyAdjCells, damagedBondMask, cellIslandId[128]
                                              Rare (448..495 B)   : spalled/fatigued/plastic CellMasks (3 x 16 B)
                                              Hot (512..4095 B)   : alignas(128) liveAdjMask[128] + bondDamage[384]
                                              Cold (4096+ B)      : yieldedBondMask + bondPlasticStrain + cellFatigue/Bend
```

**`DestructionStyle` Presets & Strict JSON Schema (`Engine/Config/World/Destruction/destruction_system_config.json`):**

| Preset / JSON Key | `realismDefault()` / JSON Default | `cinematicAction()` | `stylizedAnime()` | Valid Range (`fromConfig`) |
|---|---|---|---|---|
| `style.debris_velocity_scale` | `1.0` | `1.35` | `2.10` | `[0.0, 10.0]` |
| `style.cascade_drama_scale` | `1.0` | `1.25` | `1.60` | `[0.1, 6.0]` |
| `style.dust_plume_scale` | `1.0` | `1.85` | `3.00` | `[0.0, 12.0]` |
| `style.angular_spin_scale` | `1.0` | `1.35` | `1.90` | `[0.0, 10.0]` |
| `style.hang_time_gravity_scale` | `1.0` | `0.90` | `0.72` | `[0.1, 4.0]` |
| `debris_budget.max_active_rigid_islands` | `32` | — | — | `[1, 1024]` (effective cap `min(32, val)`) |
| `debris_budget.max_dust_events_per_impact` | `8` | — | — | `[0, 256]` (emits `0` or `1` aggregate event) |
| `debris_budget.lod0_distance_m` | `15.0` | — | — | `[1.0, 500.0]` (`LOD0 <= 15 m`) |
| `debris_budget.lod1_distance_m` | `40.0` | — | — | `[1.0, 1000.0]` (`LOD1 <= 40 m`) |
| `debris_budget.lod2_distance_m` | `90.0` | — | — | `[1.0, 5000.0]` (`LOD2 <= 90 m`, else `LOD3`) |

---

## 7. Cross-System Production Recipes, `VoxelIrradiance` GI & Live Engine Couplings

### 7.1 End-to-End Siege Explosion & Superstorm Cascade

The sequence diagram below illustrates a single live combat frame where an artillery shockwave strikes a masonry archway over wet terrain during a `NubisClouds` superstorm with active thunderhead lightning:

```mermaid
sequenceDiagram
    participant Sim as Gameplay / Combat Impact
    participant SDF as VolumetricTerrainSdf (GPU)
    participant Hydro as TerrainSvtAndErosion (GPU)
    participant Dest as DestructionWorld (0 Hz CPU)
    participant Clouds as NubisClouds (4K Split GPU)
    participant GodRay as GtaoAndTemporalVisuals (Froxels)
    participant GI as VoxelIrradiance (L1-SH GI)

    Sim->>SDF: allocateBricksForEdit(makeBlastCrater) + stampVolumetricCsgKernel
    SDF->>SDF: extractSdfBricksKernel (21.5 KiB SRAM QEF, 0.167 ms p50)
    SDF-->>Sim: queryAuthoritativeSurfaceBatchKernel (0.0043 mm Visual-Physics lockstep)

    Sim->>Dest: CombatImpactEvent -> Domain::FractureDeformation wakeup
    Dest->>Dest: solveImpactCore (NEON AABB + 5-hop BondHot + Cantilever + 3x3 Steiner)
    Dest-->>Hydro: StructureBreachedEvent (shelterLossDelta opens overhead rain ingress)
    Dest-->>Sim: DebrisDetachedEvent -> makeFallingDebrisStrike + HtnAlertEvent (kind=100)

    Hydro->>Hydro: terrainHydroThermalFluxKernel + terrainHydroThermalStepKernel (0.029 ms)
    Hydro-->>Sim: puddleWetnessOut (puddleDepthMm, wetness01, reflectMask01 -> SubstrateMaterial)

    Sim->>Clouds: tick(dt) + addLightningBolt(posM, radiusM, hdrRgb, 1.0)
    Clouds->>Clouds: nubisRaymarchQuarter4x4 -> nubisTemporalResolveFast -> nubisEvalDiscontinuityEdges
    Clouds-->>GodRay: Sky Cloud Transmittance -> cloudGodRayFroxelKernel + cloudGodRayCompositeKernel
    Clouds-->>GI: overcast + peak bolt -> dynamicLightningRgb + lightningDir into L1-SH bounce
```

---

### 7.2 Recipe 1 — Strict Config Bootstrapping & `VoxelIrradiance` GI Heightfield Sync

Only `VolumetricTerrainSdfConfig` and `TerrainSvtAndErosionConfig` expose a static `loadDefaultConfig(ConfigRegistry&)` helper; `TerrainClipmapConfig`, `NubisCloudConfig`, and `DestructionSystemConfig` are loaded directly through `ConfigRegistry::loadEngine<T>(relPath)` (which maps to `Engine/Config/<relPath>_config.json` with strict `schema_version == 1` validation). After loading the backing heightfield, call `VoxelCache::voxelizeHeightfield()` so GI diffuse bounce and sky visibility remain locked to terrain geometry.

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"
#include "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp"
#include "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.hpp"

struct WorldStackRuntime {
    engine::world::terrain::TerrainClipmapSystem clipmap;
    engine::world::terrain::volumetric::VolumetricTerrainSdfSystem sdf;
    engine::world::terrain::volumetric::SvtPageCache svtCache;
    engine::world::clouds::NubisCloudSystem clouds;
    engine::world::destruction::DestructionWorld destruction;
    engine::world::destruction::DestructionSystemConfig destructionCfg;
    engine::world::gi::VoxelCache giCache;
};

engine::core::ConfigResult<WorldStackRuntime>
bootstrapWorldStack( engine::core::ConfigRegistry& reg,
                     std::span<const float> heightfieldCm,
                     uint32_t hfW, uint32_t hfH,
                     float hfOriginXCm, float hfOriginYCm, float hfCellCm ) {
    using namespace engine::world::terrain;
    using namespace engine::world::terrain::volumetric;
    using namespace engine::world::clouds;
    using namespace engine::world::destruction;
    using namespace engine::world::gi;

    // 1. Strict JSON loading (fail-loudly on unknown keys, missing fields, or schema != 1)
    auto rClip = reg.loadEngine<TerrainClipmapConfig>( "World/Terrain/TerrainClipmap" );
    if ( !rClip ) return engine::core::configErr<WorldStackRuntime>( rClip.error() );

    auto rSdf = VolumetricTerrainSdfConfig::loadDefaultConfig( reg );
    if ( !rSdf ) return engine::core::configErr<WorldStackRuntime>( rSdf.error() );

    auto rSvt = TerrainSvtAndErosionConfig::loadDefaultConfig( reg );
    if ( !rSvt ) return engine::core::configErr<WorldStackRuntime>( rSvt.error() );

    auto rClouds = reg.loadEngine<NubisCloudConfig>( "World/Clouds/NubisClouds" );
    if ( !rClouds ) return engine::core::configErr<WorldStackRuntime>( rClouds.error() );

    auto rDest = reg.loadEngine<DestructionSystemConfig>( "World/Destruction/DestructionSystem" );
    if ( !rDest ) return engine::core::configErr<WorldStackRuntime>( rDest.error() );

    auto rGi = reg.loadEngine<VoxelIrradianceConfig>( "World/GI/VoxelIrradiance" );
    if ( !rGi ) return engine::core::configErr<WorldStackRuntime>( rGi.error() );

    WorldStackRuntime rt{};
    rt.clipmap.config() = *rClip.value();
    rt.sdf.reset( *rSdf.value() );
    rt.sdf.setHeightfield( heightfieldCm, hfW, hfH, hfOriginXCm, hfOriginYCm, hfCellCm );
    rt.svtCache.reset( *rSvt.value() );
    rt.clouds.config() = *rClouds.value();
    rt.destructionCfg = *rDest.value();
    rt.giCache.reset( *rGi.value() );

    // 2. Synchronize static heightfield geometry into VoxelIrradiance sparse GI cascade
    //    so terrain slope normals & elevation drive L1-SH indirect bounce and sky visibility.
    rt.giCache.voxelizeHeightfield( heightfieldCm, hfW, hfH, hfOriginXCm, hfOriginYCm, hfCellCm );
    return engine::core::configOk<WorldStackRuntime>( std::move( rt ) );
}
```

---

### 7.3 Recipe 2 — Live GPU Blast Crater + Tunnel Carve, Lockstep IK Query & Puddle Runoff

This pattern mirrors `tests/VolumetricTerrainDeformationTest.mm` (`runVolumetricSdfSuite` + `runSvtAndErosionSuite`) to carve a genuine 3D overhanging tunnel and live GPU blast crater, verify zero vertex/triangle overflow, query floor + overhead ceiling clearance for character IK, and step shallow-water runoff so rain pools physically inside the crater depression:

```objc
// Objective-C++ Metal dispatch: 3D CSG Crater + Dual-Contouring Extract + Hydro/Thermal Step
using namespace engine::world::terrain::volumetric;

// 1. Allocate only sparse 16^3 bricks intersecting the blast crater (+ narrowBand & rim margin)
const SdfCsgEdit crater = VolumetricTerrainSdfSystem::makeBlastCrater(
    VsdfF3{ 700.0f, 0.0f, 500.0f }, /*radiusCm=*/175.0f, /*depthCm=*/135.0f,
    /*rimHeightCm=*/48.0f, /*rimWidthCm=*/85.0f,
    /*smoothBlendCm=*/sdf.config().defaultSmoothBlendCm, /*materialId=*/4u );
const std::vector<uint32_t> touchedSlots = sdf.allocateBricksForEdit( crater );

// Upload updated hashTable, brickMeta, portalMask, and newly initialized brickPool slots
// (on Apple Silicon UMA MTLResourceStorageModeShared, zero staging copies are needed!).
const SdfVolumeParams sdfParams = sdf.makeParams();
const uint32_t editCount = 1u;
std::memset( bufCounters.contents, 0, sizeof( SdfExtractCounters ) );

id<MTLCommandBuffer> cb = [queue commandBuffer];
id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

// Pass A: Stamp 3D CSG Crater into touched 16^3 bricks (1 TG = 256 threads per brick)
[enc setComputePipelineState:psoCsg];
[enc setBuffer:bufPool offset:0 atIndex:0];
[enc setBuffer:bufMeta offset:0 atIndex:1];
[enc setBuffer:bufTouchedSlots offset:0 atIndex:2];
[enc setBytes:&sdfParams length:sizeof( sdfParams ) atIndex:3];
[enc setBuffer:bufEdit offset:0 atIndex:4];
[enc setBytes:&editCount length:sizeof( editCount ) atIndex:5];
[enc dispatchThreadgroups:MTLSizeMake( touchedSlots.size(), 1, 1 )
    threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

// Pass B: Extract watertight QEF Dual-Contouring mesh (0.167 ms p50, 21.5 KiB TG SRAM)
[enc setComputePipelineState:psoExtract];
[enc setBuffer:bufHash offset:0 atIndex:0];
[enc setBuffer:bufPool offset:0 atIndex:1];
[enc setBuffer:bufMeta offset:0 atIndex:2];
[enc setBuffer:bufHf offset:0 atIndex:3];
[enc setBytes:&sdfParams length:sizeof( sdfParams ) atIndex:4];
[enc setBuffer:bufVerts offset:0 atIndex:5];
[enc setBuffer:bufIndices offset:0 atIndex:6];
[enc setBuffer:bufCounters offset:0 atIndex:7];
[enc dispatchThreadgroups:MTLSizeMake( sdfParams.activeBrickCount, 1, 1 )
    threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

// Pass C: Coupled GPU Shallow-Water Runoff + Thermal Talus Erosion (0.029 ms p50)
// Assumes texStateIn.w carries authoritative deformOffsetCm from crater/footprints!
const HydroThermalParams hydroP = svtCache.makeHydroThermalParams( kHydroFlagAll );
const MTLSize hydroTg = MTLSizeMake( 16, 16, 1 );
const MTLSize hydroGrid = MTLSizeMake( ( hydroP.width + 15u ) / 16u, ( hydroP.height + 15u ) / 16u, 1 );

[enc setComputePipelineState:psoHydroFlux];
[enc setTexture:texStateIn atIndex:0];
[enc setTexture:texFluxIn atIndex:1];
[enc setTexture:texStateRain atIndex:2];
[enc setTexture:texFluxOut atIndex:3];
[enc setTexture:texTalus atIndex:4];
[enc setBytes:&hydroP length:sizeof( hydroP ) atIndex:0];
[enc dispatchThreadgroups:hydroGrid threadsPerThreadgroup:hydroTg];
[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

[enc setComputePipelineState:psoHydroStep];
[enc setTexture:texStateRain atIndex:0];
[enc setTexture:texFluxOut atIndex:1];
[enc setTexture:texTalus atIndex:2];
[enc setTexture:texStateOut atIndex:3];
[enc setTexture:texPuddleWetness atIndex:4]; // R=puddleDepthMm, G=wet01, B=reflect01, A=netBedDelta
[enc setBytes:&hydroP length:sizeof( hydroP ) atIndex:0];
[enc dispatchThreadgroups:hydroGrid threadsPerThreadgroup:hydroTg];

[enc endEncoding];
[cb commit];
[cb waitUntilCompleted];

// Always check SdfExtractCounters::overflowFlags (bit 0 = vertex cap, bit 1 = triangle cap)!
const auto* ctrs = static_cast<const SdfExtractCounters*>( bufCounters.contents );
assert( ctrs->overflowFlags == 0u );

// Lockstep Character Foot/Head IK Query inside a carved tunnel:
// Returns both authoritative floor Z (0.0043 mm parity) AND overhead ceilingClearanceCm!
const AuthoritativeSurfaceHit ik = sdf.querySurfaceCpu( VsdfF3{ 0.0f, 0.0f, 160.0f }, /*deformNetCm=*/0.0f );
if ( ik.hasOverhangCeiling && ik.ceilingClearanceCm < 175.0f ) {
    // Trigger automatic crouch clearance constraint for character IK
}
```

---

### 7.4 Recipe 3 — 4K (`3840 × 2160`) Nubis³ Superstorm + Cloud God-Rays + `VoxelIrradiance` GI Lightning

This production render loop uses the 3-dispatch split fast path (`nubisRaymarchQuarter4x4` → `nubisTemporalResolveFast` → indirect `nubisEvalDiscontinuityEdges`, verified `< 1.500 ms` at 4K on M5 Max), then drives both `GtaoAndTemporalVisuals` volumetric froxel God-Rays and `VoxelIrradiance` dynamic storm GI:

```objc
using namespace engine::world::clouds;
using namespace engine::world::gi;

// 1. Advance wind, cyclonic vortex, and exponential bolt decay (exp(-dt * 6.5))
nubis.tick( dtSec );
if ( triggerStormStrike ) {
    nubis.addLightningBolt( simd_float3{ 4400.0f, 0.0f, 2400.0f }, /*radiusM=*/1600.0f,
                            simd_float3{ 18.0f, 22.0f, 36.0f }, /*intensity=*/1.0f );
}

// 2. Build 688-byte NubisParams (precomputes currClipToPrevClip, skyReprojDepth, invTwoRPlanet)
const NubisParams fp = nubis.makeFrameParams( camFrame, lightingState );
const simd_uint2 qDims = NubisCloudSystem::quarterDimensions( camFrame.width, camFrame.height );
const simd_uint2 fastTgs = NubisCloudSystem::resolveFastThreadgroups( camFrame.width, camFrame.height );
const uint32_t maxEdgePixels = camFrame.width * camFrame.height;

// 3. Synchronize storm overcast & peak lightning bolt into VoxelIrradiance GI weather state
IrradianceWeatherState giWeather{};
giWeather.overcast = std::clamp( nubis.config().coverage * ( 0.65f + 0.35f * nubis.config().superstormIntensity ),
                                 0.0f, 1.0f );
if ( fp.frameAndFlags.y > 0u ) {
    // Pick strongest active bolt to drive directional sky-occluded GI bounce
    float bestI = 0.0f;
    uint32_t bestIdx = 0u;
    for ( uint32_t b = 0u; b < fp.frameAndFlags.y; ++b ) {
        if ( fp.bolts[b].colorIntensity.w > bestI ) { bestI = fp.bolts[b].colorIntensity.w; bestIdx = b; }
    }
    const auto& bolt = fp.bolts[bestIdx];
    giWeather.lightningActive = bestI;
    giWeather.dynamicLightningRgb = simd_float3{ bolt.colorIntensity.x, bolt.colorIntensity.y, bolt.colorIntensity.z } * 0.12f;
    const simd_float3 boltDir = simd_normalize( bolt.posRadiusM.xyz - camFrame.cameraPosCm * kNubisCmToM );
    giWeather.lightningDir = boltDir;
}
const IrradianceSampleParams giParams = giCache.makeSampleParams( timeOfDayHours, giWeather );

// 4. Encode 3-Pass 4K Split Cloud Pipeline inside ONE compute command encoder
id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];

// Pass 1: 1/16th-res (4x4 Bayer) Raymarch + fused edgeArgs reset in thread (0,0)
[enc setComputePipelineState:psoQuarter];
[enc setTexture:currDepth atIndex:0];
[enc setTexture:baseNoise128 atIndex:1];
[enc setTexture:detailNoise32 atIndex:2];
[enc setTexture:weatherMap atIndex:3];
[enc setTexture:sdfCloud atIndex:4];
[enc setTexture:quarterCloud atIndex:5];
[enc setTexture:quarterDepth atIndex:6];
[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
[enc setBuffer:edgeArgsBuf offset:0 atIndex:1];
[enc dispatchThreads:MTLSizeMake( qDims.x, qDims.y, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 4, 1 )];
[enc memoryBarrierWithScope:MTLBarrierScopeTextures | MTLBarrierScopeBuffers];

// Pass 2: 2x2 px/thread Temporal Resolve + SRAM 6x6 Clamp + Guarded SIMD Edge Compaction
[enc setComputePipelineState:psoResolveFast];
[enc setTexture:currDepth atIndex:0];
[enc setTexture:prevDepth atIndex:1];
[enc setTexture:quarterCloud atIndex:2];
[enc setTexture:quarterDepth atIndex:3];
[enc setTexture:historyCloud atIndex:4];
[enc setTexture:resolvedCloud atIndex:5];
[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
[enc setBuffer:edgePixelsBuf offset:0 atIndex:1];
[enc setBuffer:edgeArgsBuf offset:0 atIndex:2];
[enc setBytes:&maxEdgePixels length:sizeof( maxEdgePixels ) atIndex:3];
[enc dispatchThreadgroups:MTLSizeMake( fastTgs.x, fastTgs.y, 1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

// Pass 3: Indirect Full-Precision Evaluation ONLY for Silhouette Discontinuity Pixels
[enc setComputePipelineState:psoEvalEdges];
[enc setTexture:currDepth atIndex:0];
[enc setTexture:baseNoise128 atIndex:1];
[enc setTexture:detailNoise32 atIndex:2];
[enc setTexture:weatherMap atIndex:3];
[enc setTexture:sdfCloud atIndex:4];
[enc setTexture:resolvedCloud atIndex:5];
[enc setBytes:&fp length:sizeof( fp ) atIndex:0];
[enc setBuffer:edgePixelsBuf offset:0 atIndex:1];
[enc setBuffer:edgeArgsBuf offset:0 atIndex:2];
[enc setBytes:&maxEdgePixels length:sizeof( maxEdgePixels ) atIndex:3];
[enc dispatchThreadgroupsWithIndirectBuffer:edgeArgsBuf
                       indirectBufferOffset:0
                      threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
[enc endEncoding];

// 5. Hand off 2D sky cloud-shadow transmittance into Froxel Volumetric God-Rays
//    (GtaoAndTemporalVisuals::encodeCloudGodRayFroxels + encodeCloudGodRayComposite)
visuals.encodeCloudGodRayFroxels( cb, gtaoUniforms, texCloudShadowMap, texFroxelGrid );
visuals.encodeCloudGodRayComposite( cb, gtaoUniforms, currDepth, sceneHdrIn, texFroxelGrid, sceneHdrOut );
```

---

### 7.5 Recipe 4 — Event-Driven 0 Hz `DestructionWorld`, Decima Instance Split & `StratifiedInterior` Exposure

```cpp
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

using namespace engine::world::destruction;
using namespace engine::materials::frontier;
using namespace engine::physics::deformation::multiscale;

// 1. Register all typed destruction events & wire 0 Hz Domain::FractureDeformation
engine::events::EventBus bus;
preRegisterDestructionEvents( bus );

DestructionWorld world;
world.addStructure( buildStoneArchway( 1001u, V3{ 0.f, 0.f, 0.f }, 240.f, 220.f, 55.f, 202u ) );
world.addStructure( buildTimberGallery( 1002u, V3{ 400.f, 0.f, 0.f }, 300.f, 180.f, 240.f, 303u ) );
world.addStructure( buildCastIronBalustrade( 1003u, V3{ -300.f, 0.f, 0.f } ) );

// Verify undamaged structures are 100% statically stable (0 cantilever failures!)
assert( world.find( 1001u )->checkStaticEquilibrium() == 0u );
assert( world.find( 1002u )->checkStaticEquilibrium() == 0u );

auto combatCur = bus.subscribe<engine::events::CombatImpactEvent>();
auto rigidCur  = bus.subscribe<engine::events::RigidContactEvent>();
uint64_t handledCount = 0u;
DestructionTickBinding bind{ &world, &combatCur, &rigidCur, &destCfg.style, &destCfg.debrisBudget, &handledCount };
auto fractureEffect = makeFractureTickEffect( bind ); // Closure <= 48 B -> zero-alloc TickEffect SBO!

// 2. Decima Resource/Instance Split for repeated props (e.g., 50 identical colonnade arches)
const DestructibleStructure protoArch = buildStoneArchway( 0u, V3{ 0.f, 0.f, 0.f } );
const StructuralTopologyResource sharedArchTopo = StructuralTopologyResource::fromStructure( protoArch );
StructuralInstanceState inst{};
inst.id = 2001u;
inst.setPose( V3{ 1200.f, 0.f, 0.f }, 0.f );
inst.resetFromTopology( sharedArchTopo ); // ~58x smaller reset; subsequent resets are O(k_dirty)!

// 3. Couple SurfaceDentGouge Inglis-Neuber K_t + StratifiedInterior on freshly gouged/fractured surfaces
ObjectSurfaceDentField oakDoor( dentCfg );
(void)oakDoor.recordStrike( DentF3{ 0.f, 0.f, 0.f }, DentF3{ 0.f, 0.f, 1.f }, DentF3{ 0.f, 1.f, 0.f },
                            220.f, 85.f, 5.5f, DentArchetypeWoodTimber, DentShapeSwordGouge );
const SurfaceDentEvalOutput dentEval = oakDoor.evaluatePointCpu(
    SurfaceDentQueryInput{ DentF4{ 0.f, 0.f, 0.f, 0.f }, DentF4{ 0.f, 0.f, 1.f, 0.f } } );

// Amplify structural impact energy by accumulated surface notch stress concentration K_t
StructuralImpact followUp{};
followUp.worldPosCm = V3{ 400.f, 180.f, 110.f };
followUp.normal = V3{ 0.f, -1.f, 0.f };
followUp.impulseNs = V3{ 0.f, 160.f, 0.f };
followUp.energyJ = 420.f * std::max( 1.0f, dentEval.strainKtRimDent.y );
followUp.modality = engine::combat::HitModality::Cut;

// Shade exposed wood core beneath >8 mm charred outer skin via StratifiedInterior
const StratifiedMaterialProfile timberProf = makeCharredTimberStratifiedProfile( 0.0f );
const StratifiedInteriorEval exposedCore = evaluateStratifiedInterior(
    timberProf, SiVec3{ 0.f, 0.f, 0.f }, dentEval.perturbedNormalAndStratumMm.w,
    0.f, 0.f, 0.08f, 0.06f, 0.45f, 0.12f );

// 4. Resolve any detached masonry island falling onto a combatant below
FractureResult res{};
if ( auto ok = inst.applyImpactInto( followUp, res, destCfg.style, destCfg.debrisBudget );
     ok && res.detachedIslandCount > 0u ) {
    const auto strikeRes = resolveFallingDebrisImpact(
        res.detachedIslands[0], /*fallTimeSec=*/0.65f, targetPosCm,
        engine::combat::HitZone::Head, guardState, armorStack, envCtx );
}
```

### 7.6 Multi-Scale Deformation Stack Handoff Reference

| Scale Band | Owning Subsystem | Spatial Pitch / Footprint | VRAM Footprint | Cross-System Consumer |
|---|---|---|---|---|
| **Macro Landscape (`1 m – 32 m`)** | `TerrainClipmap` | `6` rings (`100 cm → 3200 cm`), `3 km` shadow reach | Heightfield + 8-mip min-max pyramid | `VolumetricTerrainSdf` fallback, `VoxelCache` GI |
| **3D Volumetric Caverns (`25 cm`)** | `VolumetricTerrainSdf` | Sparse `16³` bricks (`4 m³`), `0.4885 mm` Q12 precision | `~0.15 MiB` active (`0.074%` dense) | `queryAuthoritativeSurface` (`0.0043 mm` IK/Physics) |
| **Watershed & Puddles (`20 cm`)** | `TerrainSvtAndErosion` | `256 × 256` (`51.2 m²`) + `64K²` `14.17 MiB` SVT | `14.17 MiB` SVT + `4.00 MiB` hydro | `SubstrateMaterial` wetness & `HybridReflections` puddles |
| **Footprints & Ruts (`1.5 / 6 / 24 cm`)** | `NestedDeformationClipmap` | 3 toroidal cascades + `PersistentDeformPageCache` (`100 m` roundtrip `< 0.05 mm`) | `16.00 MiB` RT + `~0.23 MiB` sparse pages | Feeds `deformOffsetCm` into `TerrainClipmap` & `TerrainSvtAndErosion` |
| **3D Object Dents & Gouges (`mm`)** | `SurfaceDentGouge` | `32 B` `SurfaceDentStamp` (64 stamps × 512 objects) | `1.00 MiB` stamp pool | Feeds `stratumMm` → `StratifiedInterior` & $K_t$ → `DestructionSystem` |
| **Architectural Fracture (`cm – m`)** | `DestructionSystem` | `128` cells / `384` bonds per structure (`<= 4 KiB` world) | `< 1 KiB` active `StructuralInstanceState` | `StructureBreachedEvent` → Weather/Gas/AI; `DebrisDetachedEvent` → Physics/Combat |

---

## 8. Audited Header-vs-Config Discrepancies, Verification Gates & Troubleshooting

### 8.1 Audited Header-vs-Config & Shader Nuances (Verbatim Disk Inspection)

The following 12 subtle discrepancies were verified directly against live disk headers, Metal shaders, and JSON config schemas. Engineers authoring overrides or extending these systems should account for every item below:

| # | Subsystem & Source Location | Strict Config / Header Declaration | Actual Runtime / Shader Behavior | Practical Impact & Mitigation |
|---|---|---|---|---|
| **1** | `TerrainClipmap` (`TerrainClipmap.hpp:75-83` vs `TerrainClipmap.metal:380-384, 606-611`) | `fromConfig()` accepts `focal_pixels >= 64`, `target_pixel_error >= 0.1`, `roughness_weight >= 0.0`, `sun_angular_radius_rad >= 0.0001`, `shadow_bias_cm >= 0.0`, `max_shadow_steps >= 4`. | Metal hard-floors to `focalPx >= 100.0`, `targetPx >= 0.25`, `roughWeight >= 0.25`, `sunAngRad >= 0.002`, `biasCm >= 2.0`, `maxSteps >= 32`. | Setting `roughness_weight = 0.0` or `shadow_bias_cm = 0.0` in JSON will not zero them out; GPU clamps to `0.25` and `2.0 cm`. |
| **2** | `TerrainClipmap` (`TerrainClipmap.metal:1008-1019`) | `clipmapBuildMinMaxHeightSpd` comment promises exact odd-dimension border folding across all 5 fused mips. | Mips 1–4 fold odd borders (`oddX`/`oddY`), whereas Mip 5 (`dstMip5`) only folds `tgB[0..1][0..1]` without a 3rd column/row when `d4Dims` is odd. | Keep heightfield dimensions power-of-two (e.g., `1024²`, `2048²`) or run `clipmapBuildMinMaxHeightMip` on odd top levels. |
| **3** | `VolumetricTerrainSdf` (`VolumetricTerrainSdf.hpp:54` vs `VolumetricTerrainSdf.metal:187`) | `fromConfig()` allows `qef_projection_iterations ∈ [1, 8]`. | `extractSdfBricksKernel` clamps `qefIters = clamp(params.qefIterations, 1u, 6u)`. | Values `7` and `8` silently execute `6` QEF iterations (default `3` is unaffected and already achieves `0.0043 mm` parity). |
| **4** | `VolumetricTerrainSdf` (`VolumetricTerrainSdf.hpp:31, 366, 379`) | `default_smooth_blend_cm` (`35.0`) is parsed into `cfg_.defaultSmoothBlendCm`. | Not stored in `SdfVolumeParams`; static builders `makeHorizontalTunnel()` and `makeBlastCrater()` default to `30.0f` and `25.0f`. | Pass `sdf.config().defaultSmoothBlendCm` explicitly when invoking static CSG edit builders. |
| **5** | `VolumetricTerrainSdf` (`VolumetricTerrainSdf.h:76-87` vs `VolumetricTerrainSdf.metal:95`) | `SdfBrickMeta` defines per-brick `kSdfFlagHasSurface`, `kSdfFlagHasOverhang`, `vertexOffset/Count`, and `triOffset/Count`. | `extractSdfBricksKernel` binds `brickMeta` as read-only `const device` and writes global totals exclusively to `counters[0..3]`. | Read draw counts from `SdfExtractCounters` (`counters[0..3]`), not per-brick `SdfBrickMeta` fields. |
| **6** | `TerrainSvtAndErosion` (`TerrainSvtAndErosion.hpp:233` vs `TerrainSvtAndErosion.h:360-430`) | `steep_cliff_threshold_deg` (`60.0`) is converted to `TerrainSvtParams::steepCliffCosThreshold = cos(60°)`. | `evalTerrainSvtTriplanar()` never reads `params.steepCliffCosThreshold`; it uses continuous `pow(|n_i|, triplanarSharpness)`. | Adjusting `steep_cliff_threshold_deg` in JSON currently has no shader effect; tune `triplanar_sharpness` (`6.0`) instead. |
| **7** | `TerrainSvtAndErosion` (`TerrainSvtAndErosion.hpp:266-277` vs `TerrainSvtAndErosion.h:389-424`) | `SvtPageCache::computeMemoryBudget()` budgets `RGBA8` (`9.0 MiB`) + `RG8` (`4.5 MiB`) physical cache textures (`14.17 MiB` total). | `evalTerrainSvtTriplanar()` evaluates procedural stochastic bombing + returns physical atlas UV (`svtUvAndStats.xy`) without sampling a bound physical tile atlas texture inside the kernel. | Downstream material passes consume `svtUvAndStats.xy` to sample physical albedo/normal cache textures when baked biome tiles are bound. |
| **8** | `NubisClouds` (`NubisClouds.hpp:69-70, 261-262` vs `NubisClouds.metal:608`) | `fromConfig()` permits `powder_strength ∈ [0.0, 2.0]` and `extinction_scale ∈ [0.0, 1.0]`. | `makeFrameParams()` clamps `powderStrength` to `[0.0, 1.0]` and floors `extinctionScale >= 0.001f`; `nubisEvaluateRay` floors `sigmaBase >= 0.005f`. | `powder_strength > 1.0` saturates at `1.0`; `extinction_scale < 0.005` cannot produce zero-density clouds (use `coverage = 0.0` instead). |
| **9** | `NubisClouds` (`NubisClouds.hpp:88-90` vs `NubisClouds.metal:684, 1209, 1250, 1378-1379`) | `fromConfig()` accepts `max_far_steps >= 4`, `depth_discontinuity_thresh >= 0.0`, `temporal_blend_alpha >= 0.01`. | Kernels hard-clamp `maxSteps >= 16u`, `relThresh >= 0.02f`, and `alphaH ∈ [0.05h, 1.0h]`. | Values below these shader floors are safely clamped to prevent banding or temporal ghosting. |
| **10** | `TerrainClipmap`, `NubisClouds`, `DestructionSystem` (`*.hpp`) | `VolumetricTerrainSdfConfig` and `TerrainSvtAndErosionConfig` provide static `loadDefaultConfig(ConfigRegistry&)`. | `TerrainClipmapConfig`, `NubisCloudConfig`, and `DestructionSystemConfig` only expose `fromConfig()`, lacking `loadDefaultConfig()`. | Load those three explicitly via `reg.loadEngine<T>("World/...")` as shown in Recipe 7.2. |
| **11** | `DestructionSystem` (`DestructionSystem.hpp:55, 287-290, 594, 1033-1034, 1101-1131`) | `fromConfig()` accepts `max_active_rigid_islands ∈ [1, 1024]` and `max_dust_events_per_impact ∈ [0, 256]`. | `kMaxDetachedIslands = 32` hard-caps emitted islands per impact; `emitBreachAndDustCore()` emits **at most 1** aggregate `DestructionDustEvent` per impact (only checking `maxDustEventsPerImpact > 0`). | Values `> 32` for islands or `> 1` for dust events per impact have no additional effect unless `kMaxDetachedIslands` or multi-source dust splitting is expanded. |
| **12** | `DestructionSystem` (`DestructionSystem.hpp:2601-2645`) | `StructuralImpact` supports `Blunt`, `Cut`, `Thrust`, and `Shockwave` modalities with distinct shear/tension physics. | `makeFractureTickEffect()` hardcodes `imp.modality = HitModality::Blunt` for both `CombatImpactEvent` and `RigidContactEvent` drained from `EventBus`. | For `Cut`, `Thrust`, or `Shockwave` blast fractures, call `world.dispatchSpatialImpact()` or `applyImpactEffect()` directly with explicit modality. |

---

### 8.2 Automated Verification Suites & Mandatory Roofline Gates

Before shipping any change to terrain, clouds, or destruction parameters/shaders, run the corresponding hardware test targets (serialized per `AGENTS.md` machine care rules — never launch concurrent heavy Metal/Unreal runs):

| Suite | Covered Subsystems | Hard Pass / Fail Gates |
|---|---|---|
| `tests/VolumetricTerrainDeformationTest.mm` | `VolumetricTerrainSdf`, `TerrainSvtAndErosion`, `NestedDeformationClipmap`, `SurfaceDentGouge`, `StratifiedInterior` | 4 strict configs (`schema_version=1`); SDF extract p50 `< 0.25 ms` (measured `0.167 ms`); Visual↔Physics lockstep `< 0.10 mm` (measured `0.0043 mm`); CPU↔GPU `< 0.02 mm`; sparse pool `< 1.0%` dense (`0.074%`); SVT `<= 16 MiB` (`14.17 MiB`); `75°` cliff stretch `< 1.10×`; hydro step p50 `< 0.25 ms` (`0.029 ms`); water err `< 0.05%`, solid err `< 0.005%`; sand repose `31°..37.5°`; 100 m restore `< 0.05 mm`; total VRAM `>= 10×` less than UE 5.9 (`35.55 MiB` vs `520 MiB` = `14.63×`) |
| `tests/NubisTerrainGiTest.mm` | `NubisClouds`, `TerrainClipmap`, `VoxelIrradiance` | Periodic `128³` noise seam `< 0.08`; Nubis³ SDF outside violations `== 0`; Powder darkening `< 0.96×`; Silver lining `> 1.8×`; Superstorm lightning boost `> 1.35×`; Depth-discontinuity non-Bayer edge max err `< 0.02` on both monolithic and 3-pass split fast path; 4K (`3840×2160`) median `< 1.500 ms`; `0.000 cm` clipmap ring seams; min-max shadow DDA parity |
| `tests/CombatDestructionTest.cpp` | `DestructionSystem`, `DamageModel`, `EventBus` | `sizeof(DestructionWorld) <= 4096`; undamaged arch & timber gallery `checkStaticEquilibrium() == 0`; pier destruction triggers cantilever collapse; `CastWroughtIron` plastic yield before tear; `LeadedGlass` radial/concentric shatter; zero-work impact breaks `0` bonds; exact energy conservation at `realismDefault()`; `StructuralInstanceState` exact parity vs `DestructibleStructure` |

---

### 8.3 Diagnostic & Troubleshooting Matrix

| Symptom | Subsystem | Exact Diagnostic Signal to Inspect | Root Cause & Concrete Fix |
|---|---|---|---|
| **Cracks or shimmering T-junctions along clipmap ring seams** | `TerrainClipmap` | Run `clipmapEvaluateVertices` compute verification across Ring $L$ outer edge vs Ring $L+1$ inner cutout | Vertex shader evaluated ring-dependent displacement, or `edgeTessellationFactor` was not pinned to `1.0h` on parent edges. Verify `ring.centerMorph.w == 1.0` for Rings `0..4` and ensure micro-displacement depends strictly on `worldXYCm` and camera distance. |
| **Terrain shadow rays punch through distant mountain ridges or take 128 steps** | `TerrainClipmap` | Inspect `HeightfieldShadowResult::steps` and `heightPyramid` mip 1+ `RG` channels | `heightPyramid` mip 0 was populated with only `R` (height) and `G = 0`, causing `clipmapBuildMinMaxHeightSpd` to compute `maxH = 0` or stale bounds! Initialize mip 0 with `R = G = rawHeight`, rebuild all batches from `planMinMaxMipBatches()`, and ensure `heightMipCount` matches texture mips. |
| **Carved tunnel/crater disappears or partially clips mid-mesh** | `VolumetricTerrainSdf` | Read `SdfExtractCounters::overflowFlags` (`counters[3]`: bit `0` = vert overflow, bit `1` = tri overflow) | Extracted geometry exceeded `max_extracted_vertices` (`262,144`) or `max_extracted_triangles` (`524,288`), or `ensureBrick()` returned `kInvalidSdfBrickSlot` because `activeBrickCount == max_bricks` (`1,024`). Increase pool capacities in `volumetric_terrain_sdf_config.json` (keeping `hash_table_capacity >= 2 * max_bricks`, power of two). |
| **Character snaps onto hilltop when walking inside a tunnel** | `VolumetricTerrainSdf` | Check `AuthoritativeSurfaceHit::isVolumetric`, `hasOverhangCeiling`, and `portalMask` bit | Either `markPortalColumn(bx, by)` fell outside `[portalOriginBrick, portalOriginBrick + portalDims)` (causing O(1) 2.5D fast path to bypass SDF!), or `probeWorldCm.z` was passed at hilltop elevation instead of character pelvis Z. Verify portal bounds cover the excavation and pass the character's current Z as probe. |
| **Dark seams or low-res blur patches on `64K²` terrain cliffs** | `TerrainSvtAndErosion` | Inspect `TerrainSvtSampleOutput::triplanarWeights.w` and `svtUvAndStats.w` (`hit01`) | Low `triplanar_sharpness` (`< 3.0`) causes triple-axis muddying; frequent `hit01 == 0.0` indicates `SvtPageCache` thrashing beyond `12×12 = 144` physical tiles (monitor `cache.evictions()`). Keep `triplanar_sharpness` at `6.0` and prioritize coarse fallback mips in LRU residency. |
| **Puddle water disappears or sand slope explodes/oscillates in erosion** | `TerrainSvtAndErosion` | Check total water/solid sum across `stateTex` (`R+B` solid, `G` water) | `evaporation_rate_per_s > 0` during a conservation test, or `erosion_dt_s` exceeded stability (`> 0.1 s` with high `pipe_flow_accel_cm_s2`), or Pass 1/Pass 2 ping-pong textures were aliased (`sIn == sOut`). Keep distinct ping-pong textures (`stateA/B`, `fluxA/B`) and verify `dtS <= 0.05`. |
| **Ghosting halos behind moving foreground roofs/characters in 4K clouds** | `NubisClouds` | Compare `nubisTemporalResolveFast` output vs `kNubisFlagForceFullEval` ground truth | `prevDepthTex` was not preserved from frame $N-1$, `resetTemporalHistory()` was omitted on a camera cut/teleport, `edgeArgs` was not bound to `nubisRaymarchQuarter4x4` (so `edgeArgs` wasn't reset), or `depth_discontinuity_thresh` was set too loose (`> 0.15`). Keep `depth_discontinuity_thresh = 0.04` and bind distinct `currDepth`/`prevDepth`. |
| **4K Nubis clouds exceed `1.500 ms` budget on M5 Max** | `NubisClouds` | Read `edgeArgs.pixelCount` and profile `nubisRaymarchQuarter4x4` vs `nubisTemporalResolveFast` vs `nubisEvalDiscontinuityEdges` | Using monolithic `nubisTemporalResolve` instead of the 3-pass split fast path (`nubisTemporalResolveFast`), leaving `force_full_eval = true`, or dispatching `nubisTemporalResolveFast` with wrong grid (`must` use `resolveFastThreadgroups(W, H)` with `8×8` TG, since each thread resolves `2×2` pixels!). |
| **Volumetric Cloud God-Rays missing or detached from sky cloud shadows** | `NubisClouds` / `GtaoAndTemporalVisuals` | Inspect `GtaoTemporalUniforms::flagsHistory & kGtaoFlagCloudGodRays` and `cloudPlaneParams` | `enable_cloud_god_rays` disabled in visuals config, `texCloudShadowMap` bound all-zero or all-one, or `cloudPlaneParams.w` (cloud deck altitude cm) mismatched `NubisCloudConfig::cloudBottomM * 100.0f`. Align `cloudPlaneParams.w = cloudBottomM * 100.0f` and `keyLightDirIntensity.xyz = sunDir`. |
| **Superstorm lightning flashes clouds but ground/characters stay dark** | `NubisClouds` / `VoxelIrradiance` | Inspect `IrradianceSampleParams::dynamicLightningRgb.w` and `VoxelIrradiance.metal:672` | `NubisCloudSystem` lightning bolts were not forwarded into `IrradianceWeatherState::dynamicLightningRgb` / `lightningActive` / `lightningDir` (see Recipe 7.4), or receiver is inside an enclosed cavern (`skyVisH == 0`, physically blocking sky lightning). |
| **Intact archway or gallery collapses spontaneously on spawn** | `DestructionSystem` | Call `structure.checkStaticEquilibrium()` immediately after `finalizeGraph()` | Anchor cells were not flagged `anchored = true` in `addCell()`, or adjacent cells had a gap `> contactToleranceCm` (`1.25 cm`), breaking the twin-pier compression loop so `anyExtAnchor` relief (`0.18^2`) never triggered. Tighten cell dimensions or pass larger `contactToleranceCm`. |
| **Impact returns `DestructionError::InvalidNormal` or breaks 0 bonds** | `DestructionSystem` | Check `fx::Result::error()` and `StructuralImpact::energyJ`, `worldPosCm`, `normal` | `impact.normal` was unnormalized (`|n|^2 ∉ [0.90, 1.10]`), `energyJ == 0`, or non-shockwave `worldPosCm` was `> 45 cm` away from every intact cell AABB. Normalize `normal` via `combat::safeNormalize()` and use `HitModality::Shockwave` with explicit `blastRadiusCm` for area blasts. |
| **Worker thread stack overflow when instantiating `DestructionWorld`** | `DestructionSystem` | Check `sizeof(DestructionWorld)` and local stack frames | Never allocate raw `DestructibleStructure` arrays (`~35 KiB` each) on `512 KiB` macOS worker thread stacks! Always hold structures inside `DestructionWorld` (`528 B` heap-backed) or use the Decima split (`StructuralTopologyResource` + `StructuralInstanceState`). |
| **Blade slash fails to expose bright steel / sapwood inside fractured prop** | `DestructionSystem` / `StratifiedInterior` | Inspect `SurfaceDentEvalOutput::perturbedNormalAndStratumMm.w` vs profile stratum thickness | Impact energy was too low to penetrate the exterior `0.40 mm` rust skin (`makeRustedSteelStratifiedProfile`) or `8.0 mm` char layer (`makeCharredTimberStratifiedProfile`, which requires repeated strikes or high energy), or `SurfaceDentGouge` depth was not forwarded into `evaluateStratifiedInterior()`. |
