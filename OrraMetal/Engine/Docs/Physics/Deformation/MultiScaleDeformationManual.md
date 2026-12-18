# OrraMetal Multi-Scale Surface & Ground Deformation Reference Manual

**Subsystem Scope:** `engine::physics::deformation` (`DeformationField`) & `engine::physics::deformation::multiscale` (`NestedDeformationClipmap`, `SurfaceDentGouge`)  
**Cross-System Couplings:** `engine::materials::MaterialTraits`, `engine::materials::frontier::StratifiedInterior`, `engine::world::destruction::DestructionSystem`, `engine::world::terrain::volumetric::VolumetricTerrainSdf`, `TerrainSvtAndErosion`  
**Target Architecture:** Apple Silicon UMA — Apple M5 Max (40-Core Metal GPU + 18-Core CPU, 128-byte cache lines, SIMDgroup width 32)  
**Authoritative Live Sources:**
- `Engine/Physics/Deformation/DeformationField.hpp`, `Engine/Physics/Deformation/Deformation.metal` & `Engine/Config/Physics/Deformation/deformation_field_config.json`
- `Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.{h,hpp,metal}` & `Engine/Config/Physics/Deformation/MultiScale/nested_deformation_clipmap_config.json`
- `Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.{h,hpp,metal}` & `Engine/Config/Physics/Deformation/MultiScale/surface_dent_gouge_config.json`
- Verification & Benchmark Harness: `tests/VolumetricTerrainDeformationTest.mm`

---

## Table of Contents

1. [Architecture Overview & System Selection Decision Trees](#1-architecture-overview--system-selection-decision-trees)
2. [Chapter 1 — `DeformationField`: Core Toroidal Poroelastic Ground Solver](#2-chapter-1--deformationfield-core-toroidal-poroelastic-ground-solver)
3. [Chapter 2 — `NestedDeformationClipmap`: 3-Cascade 1.5 cm Clipmap & 100 m Persistent Page Cache](#3-chapter-2--nesteddeformationclipmap-3-cascade-15-cm-clipmap--100-m-persistent-page-cache)
4. [Chapter 3 — `SurfaceDentGouge`: Arbitrary 3D Object Dents, Gouges, Stratigraphy & Fracture Coupling](#4-chapter-3--surfacedentgouge-arbitrary-3d-object-dents-gouges-stratigraphy--fracture-coupling)
5. [Chapter 4 — End-to-End Multi-Scale Deformation Recipes](#5-chapter-4--end-to-end-multi-scale-deformation-recipes)
6. [Chapter 5 — Apple M5 Max Roofline, Memory Budgets & UE 5.9 Scorecard](#6-chapter-5--apple-m5-max-roofline-memory-budgets--ue-59-scorecard)
7. [Chapter 6 — Production Troubleshooting & Live Source-vs-Config Audit](#7-chapter-6--production-troubleshooting--live-source-vs-config-audit)

---

## 1. Architecture Overview & System Selection Decision Trees

OrraMetal separates physical surface deformation into **three complementary tiers** spanning macro ground footprints (`24.0 cm` across `122.88 m`), boot-tread micro-geometry (`1.5 cm` with `0.01 mm` sparse world persistence), and arbitrary 3D object battle damage (`32 B/stamp`, 4 stamps per Apple Silicon cache line) directly coupled into volumetric subsurface stratigraphy (`StratifiedInterior`) and fracture initiation (`DestructionSystem`):

| Tier & Subsystem | Physical Domain & Resolution | Execution Model | Resident Footprint | Measured M5 Max Performance |
|---|---|---|---|---|
| **Core Single-Cascade: `DeformationField`** | Single `512 x 512` toroidal rolling window (`10 cm` pitch = `51.2 m x 51.2 m`); Biot-Darcy poroelasticity, Kelvin-Voigt rebound, rim heave, mud suction, snow sintering | 40-Core Metal GPU (sparse `16 x 16` indirect active tiles + temporal halo-blocked SRAM) | `8.0 MiB` (ping-pong `RGBA16F`) OR **`5.0 MiB`** compact (`R16F` pore ping-pong, `-37.5%` VRAM) | `< 0.015 ms` sparse active-tile relax (`K = 3` fused substeps) |
| **Multi-Scale Ground: `NestedDeformationClipmap`** | 3 concentric `512 x 512` toroidal cascades: **`1.5 cm`** (`7.68 m`), **`6.0 cm`** (`30.72 m`), **`24.0 cm`** (`122.88 m`) + sparse `16 x 16` `PersistentDeformPageCache` (`0 B` untouched) | 40-Core Metal GPU (shared scratch pair) + CPU sparse page compression (`8 B/cell`, `10 um` step) | **`16.0 MiB`** GPU (`3 x 4 MiB` + `4 MiB` shared scratch) + `~1-2 KiB` per modified evicted tile | **`0.012 ms`** p50 GPU sparse relax; **`0.0269 mm`** max 100 m roundtrip error (`< 0.05 mm` CI gate) |
| **3D Object Damage: `SurfaceDentGouge`** | Arbitrary 3D rigid/destructible objects (shields, armor, timber doors, masonry pillars, soft tissue); up to `64` stamps/object (`2 KiB/object`) | 40-Core Metal GPU & 18-Core CPU bit-parity (`maxErr < 5e-4`) | **`1.0 MiB`** for `512` objects x `64` stamps (`32 B/stamp`, zero steady-state allocs) | **`0.021 ms`** p50 GPU (`65,536` verts x `16` stamps) |

### 1.1 Master Deformation Subsystem Selection Decision Tree

```mermaid
flowchart TD
    Start["Deformation Feature Requirement"] --> Q1{"Is the deformed surface terrain/ground OR an arbitrary 3D object?"}

    Q1 -->|"Arbitrary 3D object: shield, breastplate, timber door, stone pillar"| UseDent["Use SurfaceDentGouge (32 B/stamp, 4/cache line, 0.021 ms GPU)"]
    UseDent --> DentLink1["Pass exposedStratumDepthMm -> StratifiedInterior (reveal bright steel / heartwood)"]
    UseDent --> DentLink2["Pass fractureStressConcKt -> DestructionSystem crack initiation"]

    Q1 -->|"Terrain / walkable ground surface"| Q2{"Does deformation carve true 3D overhangs, tunnels, or > 0.5 m deep blast craters?"}
    Q2 -->|"Yes: volumetric 3D cave/tunnel/crater"| UseSdf["Use VolumetricTerrainSdf (16^3 sparse SDF bricks + Dual Contouring)"]
    Q2 -->|"No: surface indentation, tracks, boot soles, wheel ruts, mud/snow"| Q3{"Need 3D splashing chunks / bulk mud flow?"}

    Q3 -->|"Yes: dynamic 3D splashing mud, snowballs, fracturing debris"| UseMpm["Use MpmContinuum (see ContinuumSoftBodyAndAero)"]
    Q3 -->|"No: persistent walkable surface displacement, rim heave, pore drainage"| Q4{"Need boot-tread 1.5 cm fidelity and 100 m+ persistence?"}

    Q4 -->|"Yes: hero character tracks, dragged blades, world persistence"| UseNested["Use NestedDeformationClipmap (1.5 / 6.0 / 24.0 cm + PersistentDeformPageCache)"]
    Q4 -->|"No: minimal single-arena 51.2 m box at 10 cm pitch (5 MiB budget)"| UseCore["Use DeformationField (512^2 single toroidal window, 5.0 MiB compact mode)"]
```

### 1.2 Choosing `NestedDeformationClipmap` Cascade Resolution & Persistence Policy

```mermaid
flowchart TD
    PolicyStart["Configure NestedDeformationClipmap Cascades & Persistence"] --> Q_Pitch{"What smallest ground contact feature must remain legible?"}

    Q_Pitch -->|"Boot heel/arch/toe lugs (9x26 cm) & 3 cm sword furrows"| P_Hero["Keep default cascade_pitches_cm = [1.5, 6.0, 24.0] (44.4x area gain vs 10 cm)"]
    Q_Pitch -->|"Heavy vehicles / horse hooves only (wider micro ring)"| P_Veh["Widen Cascade 0 to [3.0, 12.0, 48.0] (doubles footprint to 15.36 m / 61.4 m / 245.8 m)"]

    P_Hero --> Q_Persist{"Does player backtrack > 8 m or leave battlegrounds and return?"}
    P_Veh --> Q_Persist

    Q_Persist -->|"Yes: open world / hub yard / multi-zone combat"| Pers_On["Enable PersistentDeformPageCache (max_persistent_pages=4096, thresh=0.02 mm)"]
    Q_Persist -->|"No: linear forward-only corridor"| Pers_Min["Use minimum max_persistent_pages=64 (LRU evicts oldest tiles automatically)"]

    Pers_On --> Q_Weather{"Is dynamic rain or snowfall active in the scene?"}
    Q_Weather -->|"Dry calm weather"| W_Dry["rain_wash_rate_per_s = 0.0, snow_fill_mm_per_s = 0.0 (tracks stay permanent)"]
    Q_Weather -->|"Sub-zero freezing snow (T < 273.15 K)"| W_Snow["Set ambient_temp_k < 273.15, snow_sinter_rate_per_s = 0.45, optional snow_fill_mm_per_s > 0"]
    Q_Weather -->|"Active heavy rainstorm"| W_Rain["Set rain_wash_rate_per_s > 0 (gradual exponential slump of plastic depth & rims)"]
```

---

## 2. Chapter 1 — `DeformationField`: Core Toroidal Poroelastic Ground Solver

`Engine/Physics/Deformation/DeformationField.hpp` and `Engine/Physics/Deformation/Deformation.metal` implement OrraMetal's foundational `512 x 512` rolling toroidal poroelastic continuum field (`10.0 cm` default pitch = `51.2 m x 51.2 m` world footprint, partitioned into `32 x 32 = 1,024` tiles of `16 x 16` texels). Both `DeformationField` and the multi-scale `NestedDeformationClipmap` share the same two-texture physical state model and poroelastic governing equations.

---

### 2.1 Dual `RGBA16Float` State & Auxiliary Texture Channel Contract

Every texel stores **8 physical channels** across two `MTLPixelFormatRGBA16Float` textures (`8 bytes/texel` each = `2.0 MiB` per `512 x 512` texture):

```text
Authoritative Poroelastic Texture Pair (RGBA16Float, 8 B/texel each, 2.0 MiB per 512x512 texture)
=============================================================================================================
stateTex (RGBA16Float):
  .x  plasticDepthMm        [0, layerThicknessMm]  Irreversible downward plastic indentation (mm)
  .y  elasticDeflectionMm   [0, 0.35*layerMm]      Kelvin-Voigt viscoelastic deflection (rebounds to 0)
  .z  compaction01          [0, 1]                 Pore-space compaction & sub-zero snow sintering density
  .w  porePressureKPa       [-80, +400] kPa        Signed excess pore pressure (>0 Biot squeeze, <0 suction)

auxTex (RGBA16Float):
  .x  rimHeightMm           [0, 0.85*layerMm]      Mass-conserving displaced perimeter rim heave (mm)
  .y  squeezedWaterMm       [0, 25.0] mm           Darcy-expelled surface water film -> wetness/puddles
  .z  shearSlipXMm          signed mm              Tangential smear X (clamped [-12.7, +12.7] in Nested)
  .w  shearSlipYMm          signed mm              Tangential smear Y (clamped [-12.7, +12.7] in Nested)

Authoritative Net Surface Elevation Offset (shared CPU & Metal inline):
  netDisplacementMm(state, aux) = aux.x - state.x - state.y
  (> 0 raises displaced rim berm; < 0 depresses elastic+plastic footprint bowl)
=============================================================================================================
```

#### Exact Toroidal Wrap Addressing (Zero-Copy Scrolling Across $\pm\infty$ World Coordinates)

Because `GridSize = 512` is a power of two (`GridMask = 511 = 0x1FF`), any signed world coordinate `worldCoordCm` maps to physical texture coordinates using wrap-invariant bitwise masking (`DeformationField.hpp` lines 168–190):

$$c = \left\lfloor \frac{x_{\text{cm}}}{\Delta x_{\text{cm}}} \right\rfloor, \qquad t = \mathrm{uint32}(c) \mathbin{\&} 511, \qquad c_{\text{world}}(t) = c_{\text{origin}} + \left(\mathrm{uint32}(t - c_{\text{origin}}) \mathbin{\&} 511\right)$$

When the camera anchor scrolls from `(oldOriginCellX, oldOriginCellY)` to `(originCellX, originCellY)`, existing texels **never move in VRAM**! Only newly exposed border cells failing the old window bounds check are zeroed by `scrollDeformationOrigin` (`Deformation.metal` lines 441–457).

---

### 2.2 Poroelastic Contact Mechanics, Volume-Conserving Rim Heave & Darcy Drainage

#### 1. Stress Distribution & Strain-Hardened Yield (`stampDeformation`, lines 138–152)

For each contact stamp (`halfL`, `halfW`, normal force $F_N$, shear traction $\mathbf{F}_s$, contact duration $\Delta t_c$, lift speed $v_{\text{lift}}$, substrate thickness $h_{\text{layer}}$, Young's modulus $E$, compliance $C_e = 1/E$, yield stress $\sigma_y$, porosity $\phi \in [0, 0.92]$, hydraulic conductivity $k_h$, saturation $S_w \in [0, 1]$, cohesion $c_{\text{coh}}$):

- **Contact Stress:** Area $A = \pi\,(0.01\,L_h)(0.01\,W_h)$ $[\text{m}^2]$, average stress $p_{\text{avg}} = F_N / \max(10^{-4}, A)$, parabolic peak stress $\sigma_{\text{peak}} = 2\,p_{\text{avg}}$.
- **Compaction Hardening:** Previously compacted or sintered ground resists further sinking:
  $$\sigma_{y,\text{eff}} = \sigma_y\left(1 + 2.5\,z_{\text{compact}}\right)$$
- **Saturating Plastic Indentation Depth:** When $\sigma_{\text{peak}} > \sigma_{y,\text{eff}}$ and remaining depth $h_{\text{avail}} = \max(0, h_{\text{layer}} - d_p) > 0$:
  $$d_{p,\text{peak}} = \min\!\left(h_{\text{avail}},\; 0.65\,h_{\text{layer}}\left(1 - e^{-0.90\,(\sigma_{\text{peak}} - \sigma_{y,\text{eff}}) / \sigma_{y,\text{eff}}}\right)\right)$$
- **Pore Collapse vs. Lateral Displacement Partition:**
  $$f_{\text{comp}} = \mathrm{clamp}\!\left(0.80\,\phi\,(1 - z_{\text{compact}}),\; 0,\; 0.80\right), \qquad d_{\text{disp}} = d_{p,\text{peak}}(1 - f_{\text{comp}})$$
  High-porosity snow or loose loam absorbs up to `80%` of indentation into permanent pore collapse ($f_{\text{comp}}$), whereas saturated low-porosity mud/clay displaces nearly `100%` of indented volume laterally into a raised perimeter berm ($d_{\text{disp}}$).

#### 2. 4x Supersampled Contact Footprint & Analytical Volume-Conserving Rim Heave

Every touched texel evaluates a `2 x 2` sub-texel quadrature grid at offsets $(\pm 0.25, \pm 0.25)\,\Delta x$ (`subOffsets[4]`, lines 101–209):

- **Inside Footprint ($r \le 1$, where $r = \sqrt{(u/L_h)^2 + (v/W_h)^2}$):**
  With parabolic load profile $w_{\text{in}} = 1 - r^2$ and local stress $\sigma_{\text{loc}} = \sigma_{\text{peak}} w_{\text{in}}$:
  - Plastic depth increment: $\Delta d_p = d_{p,\text{peak}} w_{\text{in}}$.
  - Viscoelastic deflection: $\Delta d_e = \min(0.35\,h_{\text{layer}},\; \sigma_{\text{loc}} C_e h_{\text{layer}})$ (applied via `max(state.y, avgElastic)` so overlapping steps don't double-bounce).
  - Pore compaction increment: $\Delta z = (1 - z) f_{\text{comp}}\,\mathrm{clamp}(\Delta d_p / \max(4, 0.35 h_{\text{layer}}), 0, 1)$.
  - **Skempton $B$ Pore Pressure Generation:** $B = \mathrm{saturate}(S_w(0.35 + 0.65\phi))$, $\Delta p_{\text{kPa}} = 10^{-3} B \sigma_{\text{loc}}$.
  - **Immediate Darcy Surface Water Expulsion:**
    $$\Delta w_{\text{mm}} = 1000\,\frac{k_h}{9806.65\,\max(0.02,\; 0.001 h_{\text{layer}})}\,\max(0, 1000(p + \Delta p_{\text{kPa}}))\,\Delta t_c\,S_w$$
  - **Wet Mud Lift Suction:** When $v_{\text{lift}} > 0$, $c_{\text{coh}} > 0$, and $S_w > 0.25$:
    $$\Delta p_{\text{suction,kPa}} = -10^{-3}\,c_{\text{coh}}\,S_w\,\min(3.0,\; 2.5\,v_{\text{lift}})\,w_{\text{in}}$$
    producing negative pore pressure (`state.w < 0`) that pulls water inward during subsequent Biot diffusion and models sticky mud suction!
  - **Tangential Shear Smear:** $\Delta \mathbf{s}_{\text{shear}} = \min\!\left(12,\; \frac{8\|\mathbf{F}_s\|}{\max(1, \sigma_{y,\text{eff}} A)}\right) w_{\text{in}}\,\hat{\mathbf{d}}_{\text{shear}}$.

- **Perimeter Displaced Rim Band ($1 < r < 1 + \delta r$, where $\delta r = \max(0.25, W_{\text{rim}}/\min(L_h, W_h))$):**
  Uses the smooth $C^1$ quartic bell $w_{\text{rim}}(s) = 16 s^2(1-s)^2$ for $s = (r-1)/\delta r \in (0, 1)$ multiplied by the **exact analytical area-conservation factor** `computeRimAreaScale()` (`DeformationField.hpp` lines 198–207):
  $$\frac{I_{\text{in}}}{I_{\text{rim}}} = \frac{\int_0^1 (1 - r^2)\,r\,dr}{\int_1^{1+\delta r} 16 s^2(1-s)^2\,r\,dr} = \frac{1/4}{\frac{8}{15}\delta r(1 + \frac{1}{2}\delta r)} = \frac{15}{32\,\delta r\,(1 + 0.5\,\delta r)}$$
  Plus anisotropic shear bulldozing gain $1 + \beta (\hat{\mathbf{r}}_{\text{out}} \cdot \hat{\mathbf{d}}_{\text{shear}})$ with $\beta = \min(0.60, \|\mathbf{F}_s\| / \max(100, F_N))$ (`0.55` in `NestedDeformationClipmap.metal`), piling taller berms on the leading edge of sliding boots or wheels while preserving exact displaced volume!

---

### 2.3 Temporal Halo-Blocked SRAM Relaxation, Active-Tile Indirect Compaction & 5.0 MiB Compact Mode

Updating all `1,024` tiles (`262,144` texels) every frame wastes >95% of GPU bandwidth when only a few footprints or blast zones are actively draining or rebounding. `Deformation.metal` combines **three Apple Silicon optimization techniques**:

1. **Threadgroup SRAM Stamp Culling (`stampDeformation`, lines 27–73):** Loads up to `64` stamps (`6 KiB`) into threadgroup SRAM once per `16 x 16` tile, tests tile AABB overlap in parallel, early-outs untouched tiles with **zero texture reads**, and marks touched tiles into `syncTileMask` plus a 3x3 neighbor halo into `activeTileMask` (`32 x uint32 = 128 B` bitmasks).
2. **Single-SIMDgroup Indirect Compaction (`deformationBuildIndirect`, lines 228–252):** A single 32-thread SIMDgroup reads `activeTileMask[lane] | syncTileMask[lane]`, resets `next*` masks to `0`, computes exact `simd_prefix_exclusive_sum(popcount(w))`, extracts tile coordinates via `ctz(w)` into `activeTileList`, and writes `DeformationIndirectArgs{ total, 1, 1, total }` directly for `dispatchThreadgroupsWithIndirectBuffer`.
3. **Temporal Halo-Blocked Fused $K$-Substep SRAM Relaxation (`relaxPoroelasticStep`, lines 257–439):**
   - Loads a $(16 + 2K) \times (16 + 2K)$ pore-pressure halo (up to `24 x 24` floats for $K \le 4$) into ping-pong threadgroup SRAM `threadgroup float sP[2][24][24]` (`4,608 B`).
   - Executes $K$ fused substeps (`K = 3` default) completely on-chip using CPU-precomputed exponential decay constants (`prepareDeformationParams`, **zero GPU `exp()` calls!**):
     - **2D Biot-Darcy Pore Diffusion (Neumann BCs):** $p_{\text{diff}} = p_C + \alpha_p(p_L + p_R + p_D + p_U - 4 p_C)$ with $\alpha_p = \min(0.22,\; \Delta t\,D_p / \Delta x^2)$.
     - **Vertical Drainage & Water Expulsion:** If $p_{\text{diff}} > 0$, `aux.y = min(25, aux.y + p_diff * (1 - drainDecay) * storageMmPerKPa)`; then $p \leftarrow p_{\text{diff}} \cdot e^{-\Delta t\,\gamma_{\text{drain}}}$ (flushed to `0` below `1e-5 kPa`).
     - **Kelvin-Voigt Elastic Recovery:** `state.y *= elasticDecay` ($e^{-\Delta t / \tau_{\text{el}}}$).
     - **Sub-Zero Snow Sintering Hardening ($T < 273.15\text{ K}$):** If `sinterGain > 0 && state.x > 0.05`, `state.z = saturate(state.z + (0.95 - state.z) * sinterGain)`.
     - **Weather Healing:** Rain wash multiplies `state.x` and `aux.x` by `washDecay`; active snowfall subtracts `snowFillStep` from `state.x` and `0.5 * snowFillStep` from `aux.x`.
   - **Self-Sleeping Tile Propagation:** Using `simd_any()` + 8-word threadgroup reduction `tgFlags[8]`, tiles automatically sleep once $|p| \le 10^{-5}$, `state.y <= 1e-5`, sintering completes (`state.z >= 0.945`), and weather erosion is off. Active pore pressure within $K$ texels of a tile edge wakes the adjacent cardinal and diagonal tiles (`Deformation.metal` lines 420–437).
4. **Memory-Compact Single-Buffered Mode (`seedPoreFromState` + `relaxPoroelasticStepCompact`, lines 462–655):**
   - Because **only pore pressure (`state.w`)** reads spatial neighbors across tiles, `stateTex` (`2.0 MiB`) and `auxTex` (`2.0 MiB`) stay single-buffered `access::read_write`, while only `poreIn`/`poreOut` ping-pong in `MTLPixelFormatR16Float` (`0.5 MiB x 2 = 1.0 MiB`).
   - Total VRAM drops from **`8.0 MiB` to `5.0 MiB` (`-37.5%`)** with mathematically identical relaxation output!

```mermaid
flowchart LR
    S0["stampDeformation\n32x32 TGs of 16x16\nTG SRAM stamp cull + 4x SSAA\nWrites stateTex/auxTex + active/sync masks"]
    S1["deformationBuildIndirect\n1 TG of 32 threads (1 SIMDgroup)\nCompacts active|sync -> activeTileList + IndirectArgs"]
    S2["relaxPoroelasticStep (8 MiB)\nOR relaxPoroelasticStepCompact (5 MiB)\nIndirect TG dispatch: K=1..4 fused SRAM halo substeps"]
    S3["scrollDeformationOrigin\n512x512 when anchor shifts\nZero-clears newly entering toroidal border strips"]

    S0 -->|"activeTileMask, syncTileMask (128 B each)"| S1
    S1 -->|"DeformationIndirectArgs (16 B) + activeTileList"| S2
    S2 -->|"nextActiveTileMask, nextSyncTileMask (self-sleeping)"| S1
    S3 -.->|"On camera toroidal shift"| S0
```

---

### 2.4 `DeformationField` ABI Structs, Metal Bindings & `deformation_field_config.json`

```text
DeformationField ABI Byte Offsets (All static_assert Verified in DeformationField.hpp)
=============================================================================================================
FootstepContactEvent (80 Bytes) / RigidContactEvent (80 Bytes):
+00..+15: worldPosAndDuration (float4: xy/xyz world cm, w=durationS)
+16..+31: dirAndFootDims / axisAndHalfExtents (float4: xy unit dir, z=halfLengthCm, w=halfWidthCm)
+32..+47: forcesAndLift (N, m/s) / impulseAndSpin (N*s, rad/s)
+48: substrateKind (u32)  +52: materialId (u32)      +56: saturation01       +60: layerThicknessMm
+64: youngsModulusPa      +68: yieldStressPa         +72: porosity           +76: hydraulicConductivityMps

DeformationStamp (96 Bytes):
+00..+15: centerAndRadius (xy cm, z=halfL, w=halfW)  +16..+31: dirAndShear (xy fwd, zw shearN)
+32..+47: loadAndSuction (x=normalN, y=durS, z=lift, w=rimW)
+48..+63: mechanical (x=E, y=yield, z=1/E, w=layerMm)+64..+79: poroelastic (x=phi, y=k_h, z=sat, w=cohesion)
+80: substrateKind (u32)  +84: shapeKind (u32)       +88: rimAreaScale       +92: pad0

DeformationParams (96 Bytes):
+00: originCellX          +04: originCellY           +08: oldOriginCellX     +12: oldOriginCellY
+16: stampCount           +20: gridSize (512)        +24: pitchCm (10.0)     +28: dt
+32: elasticRelaxTauS     +36: poreDiffusivityM2S    +40: verticalDrainRate  +44: storageMmPerKPa
+48: snowSinterRatePerS   +52: rainWashRatePerS      +56: snowFillMmPerS     +60: ambientTempK
+64: substeps (1..4)      +68: useActiveTiles (0/1)  +72: elasticDecay       +76: drainDecay
+80: sinterGain           +84: washDecay             +88: poreAlpha          +92: snowFillStep

DeformationIndirectArgs (16 Bytes — bytes 0..11 match MTLDispatchThreadgroupsIndirectArguments):
+00: threadgroupsPerGridX +04: threadgroupsPerGridY  +08: threadgroupsPerGridZ +12: activeTileCount
=============================================================================================================
```

#### Metal Kernel Binding Matrix (`Engine/Physics/Deformation/Deformation.metal`)

| Kernel | Dispatch | Textures (`[[texture(n)]]`) | Buffers (`[[buffer(n)]]`) |
|---|---|---|---|
| `stampDeformation` | `(32, 32, 1)` TGs of `(16, 16, 1)` | `0`: `stateTex (rw)`, `1`: `auxTex (rw)` | `0`: `DeformationParams`, `1`: `DeformationStamp*`, `2`: `activeTileMask`, `3`: `syncTileMask` |
| `deformationBuildIndirect` | `(1, 1, 1)` TG of `(32, 1, 1)` | — | `0`: `activeTileMask`, `1`: `syncTileMask`, `2`: `nextActive`, `3`: `nextSync`, `4`: `activeTileList`, `5`: `DeformationIndirectArgs*` |
| `relaxPoroelasticStep` | Indirect `(activeTiles, 1, 1)` of `(16, 16, 1)` | `0`: `stateIn (r)`, `1`: `auxIn (r)`, `2`: `stateOut (w)`, `3`: `auxOut (w)` | `0`: `DeformationParams`, `1`: `activeTileList`, `2`: `nextActive`, `3`: `nextSync` |
| `seedPoreFromState` | `(512, 512, 1)` threads | `0`: `stateTex (r)`, `1`: `poreOut (w, R16F)` | — |
| `relaxPoroelasticStepCompact` | Indirect `(activeTiles, 1, 1)` of `(16, 16, 1)` | `0`: `stateTex (rw)`, `1`: `auxTex (rw)`, `2`: `poreIn (r, R16F)`, `3`: `poreOut (w, R16F)` | `0`: `DeformationParams`, `1`: `activeTileList`, `2`: `nextActive`, `3`: `nextSync` |
| `scrollDeformationOrigin` | `(512, 512, 1)` threads | `0`: `stateTex (rw)`, `1`: `auxTex (rw)` | `0`: `DeformationParams` |

#### `deformation_field_config.json` Strict Schema (`schema_version = 1`)

| JSON Key | C++ Field | Default | Valid Range | Physical Role |
|---|---|---|---|---|
| `pitch_cm` | `pitchCm` | `10.0` | `[1.0, 200.0]` | Cell pitch in cm (`512 * 10 cm = 51.2 m` span) |
| `dt_s` | `dtS` | `0.033333335` | `[1e-4, 0.5]` | Per-substep relaxation timestep (s) |
| `elastic_relax_tau_s` | `elasticRelaxTauS` | `0.25` | `[0.02, 30.0]` | Kelvin-Voigt viscoelastic rebound timescale $\tau$ (s) |
| `pore_diffusivity_m2_s` | `poreDiffusivityM2S` | `0.04` | `[0.0, 10.0]` | Lateral Biot-Darcy hydraulic diffusivity $D_p$ ($\text{m}^2/\text{s}$) |
| `vertical_drain_rate_per_s` | `verticalDrainRatePerS` | `1.8` | `[0.0, 100.0]` | Vertical pore-pressure dissipation rate ($\text{s}^{-1}$) |
| `storage_mm_per_kpa` | `storageMmPerKPa` | `0.045` | `[0.0, 10.0]` | Surface water film expelled per $\text{kPa}\cdot\text{s}$ drained |
| `snow_sinter_rate_per_s` | `snowSinterRatePerS` | `0.45` | `[0.0, 50.0]` | Sub-zero ice-grain compaction hardening rate ($\text{s}^{-1}$) |
| `rain_wash_rate_per_s` | `rainWashRatePerS` | `0.0` | `[0.0, 50.0]` | Rain-driven track slumping rate (`0.0` = dry/permanent) |
| `snow_fill_mm_per_s` | `snowFillMmPerS` | `0.0` | `[0.0, 50.0]` | Active snowfall infill rate in mm/s (`0.0` = no snow drift) |
| `ambient_temp_k` | `ambientTempK` | `285.15` | `[150.0, 400.0]` | Ambient temperature in Kelvin (`< 273.15` enables sintering) |
| `relax_substeps` | `relaxSubsteps` | `3` | `[1, 4]` | Fused SRAM halo substeps $K$ per GPU dispatch (`MaxRelaxSubsteps=4`) |
| `use_active_tiles` | `useActiveTiles` | `true` | `bool` | Enables sparse SIMDgroup indirect tile dispatch vs dense 1,024 tiles |

---

## 3. Chapter 2 — `NestedDeformationClipmap`: 3-Cascade 1.5 cm Clipmap & 100 m Persistent Page Cache

A single `10.0 cm` grid (`DeformationField`) blurs a `9 cm x 26 cm` boot sole into 1x3 featureless blobs and loses all tracks permanently once scrolled more than `25.6 m` from the player. `NestedDeformationClipmap` (`Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.{h,hpp,metal}`) solves both limitations in **exactly `16.0 MiB` of resident GPU VRAM** plus a **sparse `PersistentDeformPageCache`** that stores `0 bytes` for untouched ground and restores modified `1.5 cm` tracks across `100 m+` round-trips with **`0.0269 mm` max measured error** (`< 0.05 mm` CI gate).

---

### 3.1 Concentric 3-Cascade Toroidal Ring Geometry (`44.4x` Finer Area)

All three cascades share `kNestedGridSize = 512`, `kNestedTileSize = 16`, `kNestedTilesPerAxis = 32`, and **tile-aligned toroidal origins** (`originCell = originTile * 16`) so every evicted or restored world tile aligns 1-to-1 with a `16 x 16` GPU threadgroup (`256` cells):

```text
3-Cascade Concentric World-Aligned Toroidal Clipmap Geometry (Centered on Anchor)
=============================================================================================================
+---------------------------------------------------------------------------------------------------+
|  CASCADE 2 — MACRO PERSISTENT  (24.0 cm/texel | 3.84 m/tile | 512x512 = 122.88 m x 122.88 m)     |
|  4.0 MiB GPU (2 MiB stateTex[2] + 2 MiB auxTex[2])                                                |
|                                                                                                   |
|      +-------------------------------------------------------------------------------------+      |
|      |  CASCADE 1 — MID-FIELD  (6.0 cm/texel | 0.96 m/tile | 512x512 = 30.72 m x 30.72 m)  |      |
|      |  4.0 MiB GPU (2 MiB stateTex[1] + 2 MiB auxTex[1])                                  |      |
|      |                                                                                     |      |
|      |      +-----------------------------------------------------------------------+      |      |
|      |      |  CASCADE 0 — MICRO-TREAD (1.5 cm/texel | 0.24 m/tile | 7.68 m x 7.68m)|      |      |
|      |      |  4.0 MiB GPU (2 MiB stateTex[0] + 2 MiB auxTex[0])                    |      |      |
|      |      |  44.4x finer texel area than 10 cm! Resolves heel/arch/toe + 3cm blade|      |      |
|      |      |                           [*] Camera / Hero Anchor                    |      |      |
|      |      +-----------------------------------------------------------------------+      |      |
|      +-------------------------------------------------------------------------------------+      |
+---------------------------------------------------------------------------------------------------+
  Shared Ping-Pong Scratch Pair (reused serially across Cascade 0, 1, 2): 4.0 MiB GPU
  TOTAL RESIDENT GPU VRAM = (3 * 4.0 MiB) + 4.0 MiB = 16.0 MiB EXACTLY!
=============================================================================================================
```

| Cascade | Pitch ($\Delta x$) | Tile Span (`16` cells) | Window Span (`512` cells) | Texel Area Gain vs `10 cm` | Physical Features Resolved |
|---|---|---|---|---|---|
| **Cascade 0 (Micro-Tread)** | `1.5 cm` | `24.0 cm` (`0.24 m`) | `7.68 m x 7.68 m` | **`44.44x` finer** | Boot heel pad, relieved arch bridge, metatarsal ball, toe-off ridge, `3.2 cm` tread lugs, `3.0 cm` dragged sword furrows |
| **Cascade 1 (Mid-Field)** | `6.0 cm` | `96.0 cm` (`0.96 m`) | `30.72 m x 30.72 m` | `2.78x` finer | Horse hooves, carriage wheel ruts, tumbling body trails, medium blast craters |
| **Cascade 2 (Macro Persistent)** | `24.0 cm` | `384.0 cm` (`3.84 m`) | `122.88 m x 122.88 m` | `0.17x` (`2.4x` wider span) | Battlefield artillery craters, siege tracks, macro snowdrifts visible down long sightlines |

---

### 3.2 Anatomical Boot Sole & Dragged Blade Furrow Stamp Profiles (`evalNestedStampProfile`)

Unlike core `DeformationField` (which clamps `halfL >= 8 cm`, `halfW >= 6 cm` and supports only `Ellipse` and `Capsule`), `NestedDeformationClipmap` lowers minimum radii to `halfL >= 1 cm`, `halfW >= 1 cm` (`NestedDeformationClipmap.metal` lines 54–56) and implements **four analytical stamp profiles** shared bit-for-bit across CPU and GPU (`NestedDeformationClipmap.h` lines 281–334):

1. **`NestedShapeBootSole (2)` — Anatomical Heel / Arch / Ball / Toe-Off + Tread Lugs:**
   With normalized longitudinal coordinate $u_n = u / L_h \in [-1, +1]$ (`-1` = back of heel, `0` = arch, `+1` = toe tip):
   - **Anatomical Width Envelope:**
     $$w_{\text{arch}}(u_n) = \exp\!\left(-\frac{(u_n + 0.10)^2}{0.07}\right), \qquad w_{\text{toe}}(u_n) = \begin{cases}\mathrm{clamp}(1 - 0.85(u_n - 0.65), 0.45, 1) & u_n > 0.65 \\ 1 & \text{else}\end{cases}$$
     $$W_{\text{loc}}(u_n) = W_h\left(1 - 0.28\,w_{\text{arch}}\right)w_{\text{toe}}$$
   - **Crisp Superellipse Silhouette ($p \approx 2.5$):**
     $$r = \sqrt{|u_n|^{2.5} + \left|\frac{v}{\max(0.75,\; W_{\text{loc}})}\right|^{2.5}}$$
     (computed algebraically via `aU * aU * sqrt(aU + 1e-5f)` with zero expensive `pow()` calls!).
   - **Biomechanical Plantar Pressure + `3.2 cm` Tread Lug Modulation:**
     $$w_{\text{base}}(u_n) = 0.28 + 1.15\,e^{-(u_n + 0.62)^2/0.10} + 1.22\,e^{-(u_n - 0.48)^2/0.14} + 0.75\,e^{-(u_n - 0.82)^2/0.03}$$
     $$w_{\text{mod}} = \mathrm{clamp}\!\left(w_{\text{base}}(u_n)\cdot\left(1 + \mathrm{clamp}(A_{\text{lug}}, 0, 0.35)\cos\!\left(\frac{2\pi\,u_{\text{cm}}}{3.2}\right)\right),\; 0.22,\; 1.55\right)$$
     At `1.5 cm` Cascade 0 pitch, this guarantees the heel pad (`-8.0 cm`) and forefoot metatarsal ball (`+6.5 cm`) indent deeply (`> 10 mm`) while the relieved arch bridge (`-1.5 cm`) stays measurably shallower (`< 85%` of heel and forefoot — verified in Suite 3 of `VolumetricTerrainDeformationTest.mm`!).

2. **`NestedShapeBladeGouge (3)` — Dragged Steel Furrow with Raised Side Berms:**
   Computes exact 2D capsule distance along `[-segHalfL, +segHalfL]` where `segHalfL = max(0, halfL - halfW)`, uses rectangular furrow area $A = (2 L_h \cdot 0.01)(2 W_h \cdot 0.01)$ (`NestedDeformationClipmap.metal` line 135) instead of elliptical area, and applies razor-crisp center weighting with entry/exit tip taper:
   $$w_{\text{mod}} = 1.15\left(1 - 0.25\,\mathrm{clamp}((|u|/L_h)^2, 0, 1)\right)$$

3. **`NestedShapeCapsule (1)` & `NestedShapeEllipse (0)`:** Capsule distance ($w_{\text{mod}} = 1.0$) and standard elliptical distance $r = \sqrt{(u/L_h)^2 + (v/W_h)^2}$ ($w_{\text{mod}} = 1.0$).

---

### 3.3 Sparse Persistent Delta Page Cache & Cascade Lifecycle State Machine

When the player walks across the world, `NestedDeformationClipmapSystem::updateAnchor(newCenterCm)` computes tile-aligned origins `originTile = floor(centerCm / (16 * pitchCm)) - 16`. Every tile leaving the `32 x 32` toroidal window is evicted on GPU (`nestedDeformEvictTilesKernel`) into `PackedDeformCell` (`8 B/cell`), then sparsely compressed by `PersistentDeformPageCache::storeTile()` on CPU:

- **Zero-Byte Untouched Tile Skipping:** A cell is considered non-empty iff `plasticDepth10um >= thresh10um || rimHeight10um >= thresh10um || compactionU8 > 1 || water100um > 0 || shearX100um != 0 || shearY100um != 0` (`thresh10um = round(page_nonempty_threshold_mm * 100)`, default `2` = `0.02 mm`). If all 256 cells are empty, **0 bytes are stored** (and any stale cached page for that tile is deleted!).
- **256-Bit Occupancy Bitmask Compression:** Only modified cells are appended to `PersistentDeformPage::cells`, indexed by `uint64_t occupancyMask[4]` (`32 B` fixed header + `8 B * activeCells`, typically `~0.5–1.5 KiB` per boot-tracked tile, max `2,080 B`).
- **Deterministic LRU Eviction:** Once `pages_.size() == maxPersistentPages` (`4,096` default $\approx 4\text{–}8\text{ MiB}$ cap), `storeTile()` deterministically evicts the page with the minimum `lastTouchTick_`.
- **Weather Healing Coupling:** When active snowfall (`snow_fill_mm_per_s > 0`) or rain erosion (`rain_wash_rate_per_s > 0`) heals a tile back below `page_nonempty_threshold_mm` before it scrolls out, its evicted page compacts to empty and automatically reclaims its cache slot!

```mermaid
stateDiagram-v2
    [*] --> UntouchedVirgin : "0 B in PersistentDeformPageCache; RGBA16F texels == 0"

    UntouchedVirgin --> ActiveStamped : "nestedDeformStampKernel touches tile (+ 3x3 halo active)"
    ActiveStamped --> PoroelasticRelax : "nestedDeformBuildIndirect + nestedDeformRelaxKernel (K=3 SRAM substeps)"

    PoroelasticRelax --> PoroelasticRelax : "stillDynamic: |pore|>1e-5 OR elastic>1e-5 OR sintering OR rain/snow"
    PoroelasticRelax --> SettledResident : "Elastic rebounded & pore drained -> tile self-sleeps (0 GPU cost)"

    SettledResident --> WeatherHealing : "rain_wash_rate_per_s > 0 OR snow_fill_mm_per_s > 0"
    WeatherHealing --> UntouchedVirgin : "plasticDepth & rimHeight eroded < 0.02 mm"
    WeatherHealing --> ActiveStamped : "New footstep / wheel / gouge stamp"
    SettledResident --> ActiveStamped : "New stamp hardens via effYield = yield*(1 + 2.5*compaction)"

    SettledResident --> EvictedStaging : "updateAnchor() shifts tile outside 32x32 toroidal window"
    PoroelasticRelax --> EvictedStaging : "Camera scrolls away mid-relaxation (transient elastic/pore dropped)"

    EvictedStaging --> UntouchedVirgin : "All 256 cells < page_nonempty_threshold_mm -> 0 B stored"
    EvictedStaging --> CachedSparsePage : "storeTile() packs occupancyMask[4] + active PackedDeformCell (8 B/cell)"

    CachedSparsePage --> LruReclaimed : "storedPages == max_persistent_pages -> oldest lastTouchTick evicted"
    LruReclaimed --> [*]
    CachedSparsePage --> RestoredResident : "Camera returns -> restoreTile() -> nestedDeformRestoreTilesKernel (< 0.05 mm err)"
    RestoredResident --> SettledResident : "Exact plasticDepth, rimHeight, compaction, water, shear restored"
```

#### 100-Metre Walk-Away Eviction & Walk-Back Restoration Sequence

```mermaid
sequenceDiagram
    participant Cam as "Camera / Hero Anchor"
    participant Sys as "NestedDeformationClipmapSystem (CPU)"
    participant Cache as "PersistentDeformPageCache (FlatHashMap)"
    participant GPU as "40-Core Metal GPU (Cascade 0)"

    Cam->>Sys: "Walk +100 m away -> updateAnchor({10120, 80} cm)"
    Sys-->>Sys: "Compute 1,024 tilesToEvict & 1,024 tilesToRestore"
    Sys->>GPU: "Dispatch nestedDeformEvictTilesKernel (1024 TGs of 16x16)"
    GPU-->>Sys: "Shared UMA stagingCells (1024 * 256 * 8 B) quantized to 10 um"
    loop "Each evicted PersistentTileKey"
        Sys->>Cache: "storeTile(key, cells256) -> skips ~1010 empty tiles (0 B), stores ~6-16 sparse pages"
    end
    Sys->>GPU: "Dispatch nestedDeformRestoreTilesKernel (stagingIndex=0xFFFFFFFF -> zero-clear fresh ground)"

    Note over Cam,GPU: "Player fights 100 m away, fresh terrain has 0.000 mm ghost deformation"

    Cam->>Sys: "Walk 100 m back -> updateAnchor({120, 80} cm)"
    loop "Each entering PersistentTileKey"
        Sys->>Cache: "contains(key) ? restoreTile(key, stagingBuf) : stagingIndex=0xFFFFFFFF"
    end
    Sys->>GPU: "Dispatch nestedDeformRestoreTilesKernel (unpacks 8 B cells -> RGBA16F stateTex/auxTex)"
    GPU-->>Cam: "sampleNestedDeformationBatchKernel reads restored 1.5 cm boot print (maxErr = 0.0269 mm!)"
```

---

### 3.4 Exact Byte-Offset Layouts & Quantization Precision Analysis (`0.0269 mm`)

```text
NestedDeformationClipmap ABI & Sparse Persistent Page Byte Layouts
=============================================================================================================
PackedDeformCell (8 Bytes, static_assert == 8):
+00..+01: plasticDepth10um (u16)  0.01 mm (10 um) step, range [0.00 .. 655.35 mm] -> max quant err 0.005 mm
+02..+03: rimHeight10um    (u16)  0.01 mm (10 um) step, range [0.00 .. 655.35 mm] -> max quant err 0.005 mm
+04:      compactionU8     (u8)   [0..1] * 255 -> max quant err 0.00196
+05:      water100um       (u8)   0.10 mm (100 um) step, range [0.0 .. 25.5 mm]
+06:      shearX100um      (i8)   0.10 mm (100 um) step, range [-12.7 .. +12.7 mm]
+07:      shearY100um      (i8)   0.10 mm (100 um) step, range [-12.7 .. +12.7 mm]
  (Note: Transient elasticDeflectionMm [state.y] and porePressureKPa [state.w] are NOT persisted;
   unpackDeformCell sets both to 0.0f upon restoration.)

PersistentDeformPage (CPU Sparse Container):
+00..+31: occupancyMask[4] (4 x uint64_t = 256 bits -> 1 bit per cell in 16x16 tile)
+32..   : std::vector<PackedDeformCell> cells (dense packed active cells in popcount bit order, 8 B each)
          Untouched tile = 0 bytes! Typical 16-cell track corner = 32 + 128 = 160 B! Full tile = 2,080 B!

PersistentTileKey::pack64() (64-bit FlatHashMap Key):
  bits [00..19]: worldTileX (20-bit two's-complement signed, range [-524,288 .. +524,287])
  bits [20..39]: worldTileY (20-bit two's-complement signed, range [-524,288 .. +524,287])
  bits [40..41]: cascadeIndex (2-bit: 0, 1, or 2)
  bits [42..63]: 0
  World persistence range at Cascade 0 (0.24 m/tile): +/- 125.8 km x +/- 125.8 km!

DeformTileTransferDesc (16 Bytes, static_assert == 16):
+00: physTileX (0..31)    +04: physTileY (0..31)    +08: stagingIndex (0xFFFFFFFF=zero)  +12: flags*
  (*Note: bit 0 documented as mark-active-after-restore, not read by nestedDeformRestoreTilesKernel!)

NestedDeformSample (32 Bytes, static_assert == 32):
+00: netDisplacementMm    +04: plasticDepthMm       +08: rimHeightMm         +12: squeezedWaterMm
+16: compaction01         +20: porePressureKPa      +24: cascadeIndex (0..3) +28: validWeight (0 or 1)

NestedClipmapLookupUniforms (64 Bytes, static_assert == 64):
+00..+15: originCellX[4]  +16..+31: originCellY[4]  +32..+47: pitchCm[4]     +48..+63: invPitchCm[4]

NestedCascadeParams (112 Bytes, static_assert == 112):
+00..+15: originCellX, originCellY, oldOriginCellX, oldOriginCellY
+16..+31: cascadeIndex, stampCount, gridSize (512), pitchCm
+32..+67: dt, elasticRelaxTauS, poreDiffusivityM2S, verticalDrainRatePerS, storageMmPerKPa,
          snowSinterRatePerS, rainWashRatePerS, snowFillMmPerS, ambientTempK
+68..+99: substeps, useActiveTiles, elasticDecay, drainDecay, sinterGain, washDecay, poreAlpha, snowFillStep
+100..+111: pad0, pad1, pad2
=============================================================================================================
```

> **Why Measured 100 m Roundtrip Error Is `0.0269 mm` (vs Theoretical `0.005 mm` Cell Quantization):**
> 1. Each active cell is stored at `0.01 mm` (`±0.005 mm` quantization) inside `PackedDeformCell`, AND written back into `MTLPixelFormatRGBA16Float` (FP16 ulp $\approx 0.0156\text{ mm}$ at `20–30 mm` depth!).
> 2. Any marginal perimeter cell whose `plasticDepthMm` and `rimHeightMm` are `< page_nonempty_threshold_mm` (`0.02 mm`) is zero-dropped during sparse compaction; bilinear interpolation in `sampleSingleCascadeGpu` across one zero-dropped neighbor and FP16 rounding yields the observed `0.0269 mm` peak error—well below the `0.05 mm` CI gate and `550x` finer than the `1.5 cm` texel pitch!

---

### 3.5 Complete Metal Bindings (`NestedDeformationClipmap.metal`) & Config Schema

| Kernel | Dispatch | Textures (`[[texture(n)]]`) | Buffers (`[[buffer(n)]]`) |
|---|---|---|---|
| `nestedDeformStampKernel` | `(32, 32, 1)` TGs of `(16, 16, 1)` | `0`: `stateTex (rw)`, `1`: `auxTex (rw)` | `0`: `NestedCascadeParams`, `1`: `NestedDeformStamp*`, `2`: `activeTileMask`, `3`: `syncTileMask` |
| `nestedDeformBuildIndirectKernel` | `(1, 1, 1)` TG of `(32, 1, 1)` | — | `0`: `activeTileMask`, `1`: `syncTileMask`, `2`: `nextActive`, `3`: `nextSync`, `4`: `activeTileList`, `5`: `NestedDeformIndirectArgs*` |
| `nestedDeformRelaxKernel` | Indirect `(activeTiles, 1, 1)` of `(16, 16, 1)` | `0`: `stateIn (r)`, `1`: `auxIn (r)`, `2`: `stateOut (w)`, `3`: `auxOut (w)` | `0`: `NestedCascadeParams`, `1`: `activeTileList`, `2`: `nextActive`, `3`: `nextSync` |
| `nestedDeformEvictTilesKernel` | `(tileCount, 1, 1)` TGs of `(16, 16, 1)` | `0`: `stateTex (r)`, `1`: `auxTex (r)` | `0`: `DeformTileTransferDesc*`, `1`: `PackedDeformCell* staging`, `2`: `uint32_t tileCount` |
| `nestedDeformRestoreTilesKernel` | `(tileCount, 1, 1)` TGs of `(16, 16, 1)` | `0`: `stateTex (w)`, `1`: `auxTex (w)` | `0`: `DeformTileTransferDesc*`, `1`: `PackedDeformCell* staging`, `2`: `uint32_t tileCount` |
| `sampleNestedDeformationBatchKernel` | `queryCount` 1D threads (TG `32`) | `0/1`: `state0/aux0`, `2/3`: `state1/aux1`, `4/5`: `state2/aux2` | `0`: `NestedClipmapLookupUniforms`, `1`: `float2* queryWorldXYCm`, `2`: `NestedDeformSample*`, `3`: `uint32_t queryCount` |

#### `nested_deformation_clipmap_config.json` Strict Schema (`schema_version = 1`)

Loaded via `NestedDeformationClipmapConfig::loadDefaultConfig(registry)` (`Physics/Deformation/MultiScale/NestedDeformationClipmap`). Shares all 11 relaxation keys from `deformation_field_config.json` plus four multi-scale persistence keys:

| JSON Key | C++ Field | Default | Valid Range | Notes |
|---|---|---|---|---|
| `cascade_pitches_cm` | `cascadePitchesCm[3]` | `[1.5, 6.0, 24.0]` | Each `[0.5, 200.0]`, strictly `c0 < c1 < c2` | `RangeViolation` if non-increasing! |
| `dt_s` .. `use_active_tiles` | *(identical to §2.4)* | `0.033333335` .. `true` | *(identical to §2.4)* | Applied per cascade via `makeCascadeParams()` |
| `max_persistent_pages` | `maxPersistentPages` | `4096` | `[64, 131072]` | Hard LRU page cap for `PersistentDeformPageCache` |
| `page_nonempty_threshold_mm` | `pageNonemptyThresholdMm` | `0.02` | `[0.001, 5.0]` | Cells below threshold drop to `0 B` during tile compaction |
| `cascade_blend_tiles` | `cascadeBlendTiles` | `1.0` | `[0.25, 4.0]` | Smooth border cross-fade width (in tiles) across Cascade 0 -> 1 -> 2 in `sampleNestedDeformationBatchKernel` & `clipmapSampleNestedDeformation` |

---

## 4. Chapter 3 — `SurfaceDentGouge`: Arbitrary 3D Object Dents, Gouges, Stratigraphy & Fracture Coupling

`NestedDeformationClipmap` deforms terrain and ground planes, whereas `SurfaceDentGouge` (`Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.{h,hpp,metal}`) brings physically calibrated battle damage to **any arbitrary 3D object**—forged steel shields, plate armor, painted/charred timber doors, limestone pillars, brick walls, and soft tissue—in **object-local 3D space** (zero UV seam stretching, zero per-object render targets!). Every stamp packs into **exactly `32 bytes`** (**4 stamps per 128-byte Apple Silicon cache line**), evaluating `65,536` surface vertices x `16` stamps in **`0.021 ms`** on Apple M5 Max 40-Core Metal GPU with bit-identical (`maxErr < 5e-4`) 18-Core CPU parity!

---

### 4.1 Physical Damage Lifecycle State Machine (`Dent -> StratifiedInterior -> DestructionSystem`)

```mermaid
stateDiagram-v2
    [*] --> IntactObject : "ObjectSurfaceDentField stampCount == 0 (0.0 mm dent, K_t == 1.0)"

    IntactObject --> ImpactEvaluated : "recordStrike(posLocalCm, axis, tangent, energyJ, lenMm, widMm, archetype, shape)"
    ImpactEvaluated --> ShallowElasticDent : "depthMm <= outer coating thickness (e.g. < 0.40 mm rust or < 8.0 mm char)"
    ImpactEvaluated --> DeepPlasticGouge : "depthMm > outer stratum thickness -> cuts through exterior layer"

    ShallowElasticDent --> DeepPlasticGouge : "Repeated strike along same slash (preExistingDepthMm accumulates)"

    state "Deep Plastic Gouge + Rim Heave" as DeepPlasticGouge {
        [*] --> DisplaceAndNormal : "Parabolic trough h=-d*(1-r^2) + rim 16*s^2*(1-s)^2 + analytical perturbedNormal"
        DisplaceAndNormal --> StratifiedExpose : "exposedStratumDepthMm -> evaluateStratifiedInterior()"
        StratifiedExpose --> CoreRevealed : "Rust -> Bright Forged Steel (metallic 0->0.98) OR Char -> Golden Heartwood"
    }

    DeepPlasticGouge --> NotchWeakened : "Inglis-Neuber K_t = 1 + 2*sqrt(a/rho) accumulates across strikes (up to 24.0)"
    NotchWeakened --> DestructionHandoff : "Subsequent impact scaled by K_t exceeds Griffith G_c / tensile strength"
    DestructionHandoff --> StructuralBreach : "DestructionSystem::applyImpactInto() fractures bonds & spawns debris"
    StructuralBreach --> [*]
```

---

### 4.2 Tabor Indentation Physics, Inglis-Neuber $K_t$ & Analytical Normal Perturbation

#### 1. Tabor Plastic Indentation Depth (`ObjectSurfaceDentField::recordStrike`, `SurfaceDentGouge.hpp` lines 134–161)

When an impact delivers kinetic energy $E_{\text{impact}}$ $[\text{J}]$ over a contact patch of length $L_{\text{m}}$ and width $W_{\text{m}}$ against a material of Tabor hardness $H_{\text{Tabor}}$ $[\text{Pa}]$ (typically $H_{\text{Tabor}} \approx 3\sigma_y$ for ductile metals):

- **Plan Area:**
  $$A_{\text{plan}} = \begin{cases} 0.67\,L_{\text{m}} W_{\text{m}} & \text{DentShapeSwordGouge (sharp blade profile)} \\ \frac{\pi}{4}\,L_{\text{m}} W_{\text{m}} & \text{DentShapeBluntImpact (elliptical dent / spall crater)} \end{cases}$$
- **Plastic Work-to-Volume Energy Conservation:** Assuming `65%` of impact energy goes into plastic groove excavation ($V_{\text{groove}} \approx 0.65\,E_{\text{impact}} / H_{\text{Tabor}}$; sub-`5 µm` / zero-energy taps produce no plastic stamp):
  $$d_{\text{mm}} = \mathrm{clamp}\!\left(1000\,\frac{0.65\,E_{\text{impact}}}{\max(10^5, H_{\text{Tabor}})\,\max(10^{-7}, A_{\text{plan}})},\; 0.0,\; d_{\max}\right)$$
- **Inglis-Neuber Notch Stress Concentration Factor $K_t$:**
  A sharp sword cut has a far smaller notch root radius $\rho$ than a blunt mace dent, creating a dramatic stress riser for subsequent blows:
  $$\rho_{\text{mm}} = \begin{cases} \mathrm{clamp}(0.22\,W_{\text{mm}},\; 0.30,\; 4.0) & \text{DentShapeSwordGouge} \\ \mathrm{clamp}(0.75\,W_{\text{mm}},\; 1.50,\; 25.0) & \text{DentShapeBluntImpact} \end{cases}$$
  $$K_t = \mathrm{clamp}\!\left(1 + 2\sqrt{\frac{d_{\text{mm}}}{\rho_{\text{mm}}}},\; 1.0,\; K_{t,\max}\right)$$
- **Exposed Interior Stratum Depth:** Accounts for micro-spalling / peeled coating margin (`1.10x`) stacked on top of any `preExistingDepthMm` from prior strikes or weathering:
  $$d_{\text{stratum,mm}} = \min\!\left(d_{\max},\; d_{\text{pre,mm}} + 1.10\,d_{\text{mm}}\right)$$

#### 2. 3D Object-Local Field Evaluation & Thin-Shield Hemisphere Guard (`evaluateSurfaceDentField`, `SurfaceDentGouge.h` lines 245–373)

For each query point $(\mathbf{p}_{\text{local,cm}},\, \hat{\mathbf{n}}_{\text{base}},\, d_{\text{base,mm}})$:

1. **Fast 3D AABB & Back-Face Hemisphere Guard:** Decodes the stamp's octahedral `impactAxis` $\hat{\mathbf{a}}$ (`decodeOctUnit3`) and checks $\alpha_N = \hat{\mathbf{n}}_{\text{base}} \cdot \hat{\mathbf{a}}$. Any face with $\alpha_N \le 0.15$ or $|\mathbf{r}\cdot\hat{\mathbf{a}}| > R_{\max}$ is immediately skipped, preventing a sword cut on the front of a `4 mm` steel shield from bleeding through to the back face! Valid faces receive smooth angular rolloff $w_{\text{hemi}} = \mathrm{clamp}((\alpha_N - 0.15)/0.85,\; 0,\; 1)$.
2. **Orthonormal Gouge Tangent Frame & 2D Capsule Distance:** Orthogonalizes decoded `strikeTangent` against $\hat{\mathbf{a}}$ via Gram-Schmidt to obtain $(\hat{\mathbf{T}}, \hat{\mathbf{B}}, \hat{\mathbf{a}})$, projects $\mathbf{r} = \mathbf{p}_{\text{local}} - \mathbf{p}_{\text{stamp}}$ into $(u, v)$ cm, and evaluates exact 2D capsule distance along $[-\text{segHalfL}, +\text{segHalfL}]$ where $\text{segHalfL} = \max(0, L_h - W_h)$ (automatically reducing to an exact circular dent when $L \le W$!).
3. **$C^1$-Smooth Quartic Trough ($r < 1$) + Analytical Gradient:**
   - Profile $\phi(r) = (1 - r^2)^2$ (matches $h(1^-) = 0$ and $h'(1^-) = 0$ with the rim heave); local dent $\Delta d = d_{\text{mm}}\,\phi(r)\,w_{\text{hemi}}$.
   - Exposed stratum depth takes the maximum across overlapping hits: $d_{\text{exp}} \leftarrow \max(d_{\text{exp}},\; d_{\text{stamp,exp}}\,\mathrm{clamp}(1.15\,(1 - r^2), 0, 1)\,w_{\text{hemi}})$.
   - Cumulative stress concentration excess combines in Inglis-Neuber quadrature so $(K_t - 1)^2 \propto a/\rho$ scales linearly with cumulative depth/energy: $S_{K_t} \mathrel{+}= \max(0, K_{t,\text{stamp}} - 1)^2\,\phi(r)\,w_{\text{hemi}}$.
   - Exact radial slope in cm/cm: $\frac{\partial h_{\text{cm}}}{\partial d_{\text{dist,cm}}} = \frac{4\,(0.1\,d_{\text{mm}})\,r\,(1 - r^2)}{W_{h,\text{cm}}}\,w_{\text{hemi}}$.
4. **Ductile Plastic Rim Heave ($1 \le r < 1 + \delta r$, where $\delta r = W_{\text{rim,cm}} / W_{h,\text{cm}}$):**
   - Quartic rim profile $w_{\text{rim}}(s) = 16 s^2(1-s)^2$ with $s = (r-1)/\delta r$, peak height $h_{\text{rim,peak}} = d_{\text{mm}}\,\eta_{\text{rim}}\,w_{\text{hemi}}$ (`steel=0.55`, `tissue=0.42`, `timber=0.28`, `stone=0.08`).
   - Exact analytical derivative: $\frac{dw_{\text{rim}}}{ds} = 32 s(1-s)(1-2s)$, contributing $\frac{0.1\,h_{\text{rim,peak}}}{W_{\text{rim,cm}}}\frac{dw_{\text{rim}}}{ds}\,\hat{\mathbf{r}}_{\text{tan}}$ to the tangential gradient sum $\nabla h$.
5. **Final Displaced Vertex, Perturbed Normal & Downstream Outputs:**
   - $d_{\text{total}} = \min(\sum \Delta d,\; d_{\max})$, $h_{\text{net,mm}} = h_{\text{rim,total}} - d_{\text{total}}$.
   - $\mathbf{p}_{\text{disp}} = \mathbf{p}_{\text{local}} + (0.1\,h_{\text{net,mm}})\,\hat{\mathbf{n}}_{\text{base}}$.
   - $\hat{\mathbf{n}}_{\text{perturbed}} = \mathrm{normalize}(\hat{\mathbf{n}}_{\text{base}} - \nabla h)$.
   - Equivalent plastic strain: $\varepsilon_p = \mathrm{clamp}(d_{\text{total}} / \max(0.5, d_{\text{strainRef}}),\; 0,\; 1)$.
   - Clamped notch stress concentration: $K_t = \mathrm{clamp}(1 + \sqrt{S_{K_t}},\; 1,\; K_{t,\max})$.

---

### 4.3 Exact Byte-Offset ABI Layouts (32-Byte Stamp: 4 Stamps per 128 B Cache Line!)

```text
SurfaceDentStamp (EXACTLY 32 Bytes, static_assert == 32 -> 4 Stamps per 128 B Apple Silicon Cache Line!)
=============================================================================================================
Byte 00..03: posLocalXCm           (float32)  Object-local impact center X (cm)
Byte 04..07: posLocalYCm           (float32)  Object-local impact center Y (cm)
Byte 08..11: posLocalZCm           (float32)  Object-local impact center Z (cm)
Byte 12..13: impactAxisOctX        (int16)    Octahedral snorm16 unit impact normal X ([-32767..+32767])
Byte 14..15: impactAxisOctY        (int16)    Octahedral snorm16 unit impact normal Y
Byte 16..17: strikeTangentOctX     (int16)    Octahedral snorm16 unit gouge strike tangent X
Byte 18..19: strikeTangentOctY     (int16)    Octahedral snorm16 unit gouge strike tangent Y
Byte 20..21: dentDepth10um         (uint16)   0.01 mm step, range [0.00 .. 655.35 mm]
Byte 22..23: gougeLength100um      (uint16)   0.10 mm step, range [0.1 .. 6553.5 mm]
Byte 24..25: gougeWidth100um       (uint16)   0.10 mm step, range [0.1 .. 6553.5 mm]
Byte 26..27: exposedStratum10um    (uint16)   0.01 mm step, exposed interior stratum depth (mm)
Byte 28..29: stressConcQ88         (uint16)   Q8.8 fixed-point Inglis-Neuber K_t (256 = 1.0, max 255.996)
Byte 30:     rimRatioUnorm8        (uint8)    Plastic rim heave ratio encoded in [0.0 .. 1.5]
Byte 31:     shapeAndMaterialFlags (uint8)    bits [0..3]=SurfaceDentArchetype (0..3), bits [4..7]=Shape (0..1)
=============================================================================================================

SurfaceDentEvalParams (32 Bytes, static_assert == 32):
+00: sampleCount          +04: stampCount             +08: rimWidthScale        +12: maxStressConcentrationKt
+16: plasticStrainDepthRef+20: maxDentDepthMm         +24: pad0                 +28: pad1

SurfaceDentQueryInput (32 Bytes, static_assert == 32):
+00..+15: posLocalCmAndBaseDepthMm  (float4: xyz = local pos [cm], w = pre-existing weathered depth [mm])
+16..+31: baseNormalLocalAndPad     (float4: xyz = unit local normal, w = unused)

SurfaceDentEvalOutput (48 Bytes, static_assert == 48):
+00..+15: displacedPosLocalAndHeightMm (float4: xyz = displaced local pos [cm], w = signed net height [mm])
+16..+31: perturbedNormalAndStratumMm  (float4: xyz = analytical perturbed normal, w = exposedStratumDepthMm)
+32..+47: strainKtRimDent              (float4: x=plasticStrain01, y=fractureKt, z=rimHeaveMm, w=dentDepthMm)
=============================================================================================================
```

#### Metal Kernel Binding (`Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.metal`)

| Kernel | Dispatch | `[[buffer(0)]]` | `[[buffer(1)]]` | `[[buffer(2)]]` | `[[buffer(3)]]` |
|---|---|---|---|---|---|
| `evaluateSurfaceDentBatchKernel` | `((sampleCount + 255) / 256, 1, 1)` TGs of `(256, 1, 1)` | `const device SurfaceDentStamp* stamps` | `const device SurfaceDentQueryInput* inputs` | `device SurfaceDentEvalOutput* outputs` | `constant SurfaceDentEvalParams& params` |

---

### 4.4 Exact Cross-System Linkage: `MaterialTraits`, `StratifiedInterior` & `DestructionSystem`

```mermaid
flowchart LR
    Hit["Combat / Rigid Impact Event\n(energyJ, posLocalCm, axis, tangent)"] --> DentRec["ObjectSurfaceDentField::recordStrike()\nTabor hardness -> depthMm, rimRatio, K_t, exposedStratumMm"]
    DentRec -->|"32 B SurfaceDentStamp[0..63]"| Eval["evaluateSurfaceDentBatchKernel (40C GPU)\nOR evaluateBatchCpu (18C AllCoreTeam)"]

    Eval -->|"displacedPosLocal + perturbedNormal"| Mesh["Deformed 3D Render Mesh / G-Buffer"]
    Eval -->|"exposedStratumDepthMm (perturbedNormalAndStratumMm.w)"| Strat["StratifiedInterior::evaluateStratifiedInterior()\nRusted Steel (>0.40 mm -> Bright Steel)\nCharred Oak (>8.0 mm -> Sapwood/Heartwood)\nMasonry (>2 mm Mortar, >12 mm Brick)"]
    Eval -->|"fractureStressConcKt (strainKtRimDent.y)"| Dest["DestructionSystem::applyImpactInto()\nEffective local stress / energy amplified by K_t\nagainst StructuralMaterialProps G_c & tensileStrengthMPa"]

    Strat -->|"Wet-adjusted Albedo, Roughness, F0, Metallic, G_c"| Mesh
```

#### Exact Stratified Thresholds Verified in `VolumetricTerrainDeformationTest.mm` (Suite 4)

| Object Archetype | `SurfaceDentArchetype` | `StratifiedInterior` Profile Builder | Outer Layer Depth | Exposed Core Result Inside Gouge |
|---|---|---|---|---|
| **Rusted Forged Steel Shield** | `DentArchetypeSteelArmor` (`H=1800 MPa`, `rim=0.55`) | `makeRustedSteelStratifiedProfile()` | `0.00–0.40 mm` matte oxide rust (`metallic=0.0`, `rough=0.84`) | `380 J`, `55x3.2 mm` sword cut exposes `> 0.45 mm` -> switches to bright steel (`metallic > 0.90`, `roughness < 0.4x` rust!), `$K_t > 2.2$` |
| **Charred / Painted Oak Door** | `DentArchetypeWoodTimber` (`H=65 MPa`, `rim=0.28`) | `makeCharredTimberStratifiedProfile()` | `0.0–8.0 mm` dark char (`albedo~0.05`, `rough=0.94`) | 2x `220 J`, `85x5.5 mm` slashes expose `> 8.5 mm` -> bright golden sapwood (`albedo.r > 5x` char!), cumulative `$K_t > 4.0$` |
| **Limewashed Masonry Wall** | `DentArchetypeStoneMasonry` (`H=420 MPa`, `rim=0.08`) | `makeMasonryWallStratifiedProfile()` | `0–2 mm` limewash, `2–12 mm` mortar, `12–80 mm` porous brick | High-energy blunt/chisel impact reveals mortar -> red brick core with low `0.08` brittle rim ratio |

#### `surface_dent_gouge_config.json` Strict Schema (`schema_version = 1`)

Loaded via `SurfaceDentGougeConfig::loadDefaultConfig(registry)` (`Physics/Deformation/MultiScale/SurfaceDentGouge`):

| JSON Key | C++ Field | Default | Valid Range | Physical Role |
|---|---|---|---|---|
| `max_stamps_per_object` | `maxStampsPerObject` | `64` | `[1, 64]` | Ring-buffer cap per `ObjectSurfaceDentField` (`64 x 32 B = 2,048 B`) |
| `max_tracked_objects` | `maxTrackedObjects` | `512` | `[1, 16384]` | Scene budget cap (`512 x 2 KiB = 1.0 MiB` total pool budget) |
| `default_rim_width_scale` | `defaultRimWidthScale` | `0.65` | `[0.2, 3.0]` | Perimeter rim band width `max(0.15 cm, halfWidCm * rimWidthScale)` |
| `max_dent_depth_mm` | `maxDentDepthMm` | `120.0` | `[1.0, 500.0]` | Maximum clamped total dent and exposed stratum depth (mm) |
| `max_stress_concentration_kt` | `maxStressConcentrationKt` | `24.0` | `[1.5, 100.0]` | Upper safety cap on cumulative Inglis-Neuber $K_t$ |
| `steel_rim_ratio` | `steelRimRatio` | `0.55` | `[0.0, 1.5]` | Ductile steel plastic displaced rim height fraction |
| `timber_rim_ratio` | `timberRimRatio` | `0.28` | `[0.0, 1.5]` | Wood splinter/crushed fiber raised rim height fraction |
| `stone_rim_ratio` | `stoneRimRatio` | `0.08` | `[0.0, 1.5]` | Brittle masonry spall lip fraction (mostly chipped away) |
| `tissue_rim_ratio` | `tissueRimRatio` | `0.42` | `[0.0, 1.5]` | Soft-tissue displaced edge swelling fraction |
| `steel_hardness_mpa` | `steelHardnessMpa` | `1800.0` | `[10.0, 20000.0]` | Tabor indentation hardness $H$ for forged steel (MPa) |
| `timber_hardness_mpa` | `timberHardnessMpa` | `65.0` | `[1.0, 5000.0]` | Tabor hardness $H$ for structural oak/ash timber (MPa) |
| `stone_hardness_mpa` | `stoneHardnessMpa` | `420.0` | `[1.0, 10000.0]` | Tabor hardness $H$ for limestone/brick masonry (MPa) |
| `tissue_hardness_mpa` | `tissueHardnessMpa` | `2.5` | `[0.05, 500.0]` | Effective indentation hardness for soft biological tissue (MPa) |
| `plastic_strain_depth_ref_mm` | `plasticStrainDepthRefMm` | `8.0` | `[0.5, 100.0]` | Reference dent depth mapping `plasticStrain01 = clamp(d / ref, 0, 1)` |
| `cpu_parallel_chunk` | `cpuParallelChunk` | `128` | `[16, 4096]` | Dynamic chunk size for `allCoreTeam().parallelForDynamic()` |

---

## 5. Chapter 4 — End-to-End Multi-Scale Deformation Recipes

### 5.1 Coupled Ground Track + Weather Healing (`NestedDeformationClipmap`)

```cpp
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"

using namespace engine::physics::deformation::multiscale;

// 1. Load validated 3-cascade config ([1.5, 6.0, 24.0] cm, max 4096 sparse pages)
const auto cfgRes = NestedDeformationClipmapConfig::loadDefaultConfig( configRegistry );
NestedDeformationClipmapConfig cfg = *cfgRes.value();

// Optional weather healing overrides (e.g., freezing snowdrift filling tracks at 0.25 mm/s)
// cfg.ambientTempK = 268.15f;     // < 273.15 K activates ice-grain snow sintering!
// cfg.snowFillMmPerS = 0.25f;     // Gradually infills plastic tracks & half-rate rims
// cfg.rainWashRatePerS = 0.08f;   // Exponential rain slump during downpours

NestedDeformationClipmapSystem clipmap( cfg, heroWorldXYCm );

// 2. Each frame when hero moves: plan tile-aligned eviction & restoration across all 3 cascades
const auto plans = clipmap.updateAnchor( heroWorldXYCm );
for ( uint32_t c = 0u; c < kNestedCascadeCount; ++c ) {
    // If !plans[c].tilesToEvict.empty():
    //   Dispatch nestedDeformEvictTilesKernel -> call clipmap.pageCache().storeTile(key, cells256)
    // If !plans[c].tilesToRestore.empty():
    //   For each key: restoreTile(key, staging) or stagingIndex=0xFFFFFFFFu -> nestedDeformRestoreTilesKernel
}

// 3. Emit high-resolution 1.5 cm boot print & dragged sword furrow into Cascade 0 (and 1/2 as needed)
const NestedDeformStamp boot = NestedDeformationClipmapSystem::makeBootSoleStamp(
    footWorldXYCm, footForwardDir, /*widthCm=*/9.0f, /*lengthCm=*/26.0f,
    /*normalForceN=*/820.0f, /*shearN=*/{ 90.0f, 0.0f }, /*liftVelMps=*/0.0f,
    /*durationS=*/0.20f, NestedSubstrateSoilMud, /*sat01=*/0.72f, /*layerMm=*/65.0f );

const NestedDeformStamp slash = NestedDeformationClipmapSystem::makeBladeGougeStamp(
    bladeStartXYCm, bladeEndXYCm, /*bladeWidthCm=*/3.0f, /*downForceN=*/480.0f );

// 4. Encode nestedDeformStampKernel -> nestedDeformBuildIndirectKernel -> nestedDeformRelaxKernel
//    Note: always execute an EVEN number of ping-pong relax dispatches (or swap texture handles)
//    so authoritative stateTex[c]/auxTex[c] stays current for sampleNestedDeformationBatchKernel!
```

### 5.2 Custom `MaterialTraits` Coupling -> `SurfaceDentGouge` -> `StratifiedInterior` -> `DestructionSystem`

Because `SurfaceDentGouge.hpp` uses `SurfaceDentArchetype` defaults in `recordStrike()`, materials with custom `MechanicalTrait::yieldStressPa` from `MaterialLibrary` can derive Tabor hardness directly ($H_{\text{Tabor}} \approx 3\,\sigma_y$) and pack a `32 B` `SurfaceDentStamp` verbatim:

```cpp
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

using namespace engine::physics::deformation::multiscale;
using namespace engine::materials::frontier;
using namespace engine::world::destruction;

// 1. Custom MaterialTraits-calibrated strike helper (Tabor law: H ~ 3 * yieldStressPa for ductile metals)
inline SurfaceDentStamp recordMaterialTraitsStrike(
    ObjectSurfaceDentField& dentField,
    const engine::materials::MechanicalTrait& mech,
    const SurfaceDentGougeConfig& cfg,
    DentF3 posLocalCm, DentF3 axisLocal, DentF3 tangentLocal,
    float impactEnergyJ, float lenMm, float widMm,
    SurfaceDentArchetype archetype, SurfaceDentShape shape,
    float preExistingDepthMm = 0.0f ) noexcept {

    const float taborHardnessPa = std::max( 1e5f, 3.0f * mech.yieldStressPa );
    const float planAreaM2 = ( shape == DentShapeSwordGouge )
        ? ( ( lenMm * 1e-3f ) * ( widMm * 1e-3f ) * 0.67f )
        : ( 0.78539816f * ( lenMm * 1e-3f ) * ( widMm * 1e-3f ) );
    const float depthMm = std::clamp(
        1000.0f * ( 0.65f * std::max( 0.0f, impactEnergyJ ) / taborHardnessPa ) / std::max( 1e-7f, planAreaM2 ),
        0.05f, cfg.maxDentDepthMm );
    const float rhoMm = ( shape == DentShapeSwordGouge )
        ? std::clamp( widMm * 0.22f, 0.30f, 4.0f )
        : std::clamp( widMm * 0.75f, 1.50f, 25.0f );
    const float kt = std::clamp( 1.0f + 2.0f * std::sqrt( depthMm / rhoMm ), 1.0f, cfg.maxStressConcentrationKt );
    const float exposedMm = std::min( cfg.maxDentDepthMm, preExistingDepthMm + depthMm * 1.10f );
    const float rimRatio = ( archetype == DentArchetypeSteelArmor ) ? cfg.steelRimRatio
                         : ( archetype == DentArchetypeWoodTimber ) ? cfg.timberRimRatio
                         : ( archetype == DentArchetypeStoneMasonry ) ? cfg.stoneRimRatio : cfg.tissueRimRatio;

    const SurfaceDentStamp st = packSurfaceDentStamp(
        posLocalCm, axisLocal, tangentLocal, depthMm, lenMm, widMm, rimRatio, exposedMm, kt, archetype, shape );
    dentField.addStamp( st );
    return st;
}

// 2. Live coupling: evaluate 3D dent -> StratifiedInterior BRDF + DestructionSystem crack initiation!
const SurfaceDentEvalOutput dentEval = oakDoorDent.evaluatePointCpu( hitVertexQuery );
const float exposedMm = dentEval.perturbedNormalAndStratumMm.w;
const float notchKt   = dentEval.strainKtRimDent.y;

// (a) Expose fresh sapwood/heartwood BRDF under dark charred bark
const StratifiedMaterialProfile timberProf = makeCharredTimberStratifiedProfile( 0.35f );
const StratifiedInteriorEval brdf = evaluateStratifiedInterior(
    timberProf, SiVec3{ hitPosMm.x, hitPosMm.y, hitPosMm.z }, exposedMm,
    /*exposureTimeS=*/0.f, /*rainFlux=*/0.f, 0.08f, 0.06f, 0.45f, 0.12f );

// (b) Feed notch-concentrated impact into DestructionSystem when K_t weakens the cross-section
if ( notchKt > 2.5f ) {
    StructuralImpact imp{};
    imp.worldPosCm = hitWorldPosCm;
    imp.normal = impactWorldNormal;
    imp.impulseNs = impactImpulseNs;
    imp.energyJ = rawStrikeEnergyJ * std::min( notchKt, 6.0f ); // Notch stress concentration amplifies local fracture drive
    imp.modality = engine::combat::HitModality::Slash;
    // destructionSystem.applyImpactInto( structureId, imp, fractureOut, style, budget );
}
```

---

## 6. Chapter 5 — Apple M5 Max Roofline, Memory Budgets & UE 5.9 Scorecard

All budgets and hard CI gates below are verified directly against `tests/VolumetricTerrainDeformationTest.mm` (Suites 3, 4, and 5, lines 786–1368) on Apple Silicon M5 Max (40-Core Metal GPU + 18-Core CPU).

### 6.1 Unified Terrain & Multi-Scale Deformation VRAM Budget vs. Unreal Engine 5.9

```mermaid
xychart-beta
    title "Unified Terrain & Multi-Scale Deformation VRAM (MiB): OrraMetal vs UE 5.9 (Lower is Better)"
    x-axis ["DeformField (Compact)", "3-Cascade Clipmap", "3D Dent Pool (512 obj)", "Orra Unified Total", "UE 5.9 Landscape+RVT"]
    y-axis "VRAM Footprint (MiB)" 0 --> 540
    bar [5.0, 16.0, 1.0, 38.0, 520.0]
```

*(Unified OrraMetal Total in `VolumetricTerrainDeformationTest.mm` lines 1326–1336 = `~38 MiB` across Sparse 16³ Volumetric SDF + 64K² SVT `<= 16 MiB` + `4.0 MiB` Hydro/Thermal Erosion + **`16.0 MiB` 3-Cascade `NestedDeformationClipmap`** + `~0.01 MiB` sparse persistent page cache + **`1.0 MiB` 512-object `SurfaceDentGouge` pool**, achieving **`~13.7x` less VRAM** than UE 5.9's `520 MiB` Landscape/RVT/Chaos baseline, well past the `>= 10.0x` CI gate!)*

### 6.2 Apple M5 Max Execution Latency & Precision Roofline

```mermaid
xychart-beta
    title "Apple M5 Max 40-Core Metal GPU Latency (ms) Across Deformation & Terrain Kernels"
    x-axis ["Nested Relax (1.5 cm)", "SurfaceDent (64K v, 16 st)", "Hydro Erosion (256^2)", "Volumetric SDF Extract"]
    y-axis "GPU Execution Time (ms)" 0 --> 0.25
    bar [0.012, 0.021, 0.180, 0.190]
```

| Subsystem / Verification Suite | Workload & Resolution | Measured M5 Max Metric | Hard CI Assertion Gate (`VolumetricTerrainDeformationTest.mm`) |
|---|---|---|---|
| **Core `DeformationField` (Compact Mode)** | `512 x 512` (`10 cm`, `51.2 m` box), `R16F` pore ping-pong | `5.0 MiB` VRAM (`-37.5%` vs `8.0 MiB`), `< 0.015 ms` sparse active-tile relax | `static_assert`: `FootstepContactEvent == 80 B`, `DeformationStamp == 96 B`, `DeformationParams == 96 B` |
| **Suite 3: `NestedDeformationClipmap`** | `3 x 512^2` (`1.5 / 6.0 / 24.0 cm`), `9x26 cm` boot sole + `3 cm` sword gouge, 12 waves (`K=3`) | **`0.012 ms`** p50 GPU sparse relax; **`16.0 MiB`** GPU VRAM; `< 64 / 1024` active tiles | Heel & forefoot `> 10 mm`, arch `< 85%` of heel/forefoot, rim `> 1.5 mm`, sword `> 8 mm` + berm `> 0.5 mm` |
| **Suite 3: 100 m Persistent Page Cache** | Walk `+100 m` away (`1,024` tiles evicted), verify clean fresh ground, walk `100 m` back | **`0.0269 mm`** max roundtrip error; `~6–16` sparse pages (`< 16 KiB`), `>= 1008` empty tiles `0 B` | `maxRestoreErrMm < 0.05 mm`, `restoreHits == storedPages`, fresh ground `< 1e-4 mm` |
| **Suite 4: `SurfaceDentGouge` + `StratifiedInterior`** | Rusted steel shield (`380 J` slash) + charred oak door (2x `220 J` slash) + `65,536` verts x `16` stamps | **`0.021 ms`** p50 GPU (`64K` verts x `16` stamps); **`32 B/stamp`** (`1.0 MiB` / 512 objects) | Steel dent `< -0.5 mm`, rim `> 0.2 mm`, rust->steel metallic `0 -> >0.90`, oak 2-hit stratum `> 8.5 mm` & `$K_t > 4.0$`, CPU<->GPU `maxParityErr < 5e-4` |

---

## 7. Chapter 6 — Production Troubleshooting & Live Source-vs-Config Audit

### 7.1 Production Troubleshooting Matrix

| Symptom | Root Cause | Concrete Fix |
|---|---|---|
| **Boot sole prints look like blurry ovals instead of showing heel, arch, and forefoot** | Stamped into core `DeformationField` (`10 cm` pitch, clamps `halfW >= 6 cm`) OR sampled Cascade 1/2 instead of Cascade 0 (`1.5 cm`). | Use `NestedDeformationClipmap` with `makeBootSoleStamp()` (`NestedShapeBootSole`), stamp Cascade 0, and verify query coordinates lie inside Cascade 0's `7.68 m x 7.68 m` window (`sample.cascadeIndex == 0`). |
| **Authoritative deformation vanishes or appears half-updated after relaxation** | Dispatched an **odd** number of ping-pong relaxation waves writing the final frame into `scratchState/scratchAux` while the sampler still reads `stateTex[c]/auxTex[c]`. | Either dispatch an **even** number of ping-pong waves per frame (as in Suite 3) or swap the live texture pointer between `stateTex[c]` and `scratchState` after each wave. |
| **Tracks disappear permanently when walking 10 m away and returning** | Called `scrollDeformationOrigin` (which zero-clears border strips) instead of `NestedDeformationClipmapSystem::updateAnchor()` + `nestedDeformEvictTilesKernel` / `storeTile()` / `nestedDeformRestoreTilesKernel`. | Wire the full eviction/restoration plan returned by `updateAnchor()` into `PersistentDeformPageCache`. |
| **Restored tiles after walking 100 m back do not continue pore-water drainage or rain erosion** | `desc.flags` omitted `kDeformTileFlagMarkActive` / `kDeformTileFlagHasLogicalTile` when restoring evicted tiles. | Set `kDeformTileFlagMarkActive | kDeformTileFlagHasLogicalTile` (with packed logical tile XY) on restore descriptors so `nestedDeformRestoreTilesKernel` marks `activeTileMask` automatically. |
| **Visible seam jump at the `7.68 m` boundary between Cascade 0 and Cascade 1** | Stamps were written only into Cascade 0, leaving Cascade 1 empty inside the cross-fade band. | Stamp every persistent contact into all cascades covering the contact so `sampleNestedDeformationBatchKernel` and `clipmapSampleNestedDeformation` smoothly cross-fade across `cascade_blend_tiles`. |
| **Sword slash on the front of a thin shield dents the back face too** | Base surface normal passed in `SurfaceDentQueryInput::baseNormalLocalAndPad` was flipped or unnormalized, or opposite-side normal aligned `dot(baseN, axis) > 0.15`. | Supply outward-facing unit object-local normals in `baseNormalLocalAndPad.xyz`; back-faces (`dot <= 0.15`) are automatically rejected by the hemisphere guard. |
| **Rusted steel shield slash does not reveal bright metallic core in `StratifiedInterior`** | Impact energy was too low to exceed `0.40 mm` rust skin thickness, OR caller passed `dentDepthMm` (`strainKtRimDent.w`) instead of `exposedStratumDepthMm` (`perturbedNormalAndStratumMm.w`). | Always pass `perturbedNormalAndStratumMm.w` (which includes the `1.10x` coating spall margin and accumulated `preExistingDepthMm`) into `evaluateStratifiedInterior()`. |
| **Repeated strikes on the same oak door spot don't deepen exposed stratigraphy** | Caller omitted `preExistingDepthMm` when calling `recordStrike()` on hit 2+, resetting each stamp's exposed depth to `0 + 1.10 * depthMm`. | Query `evaluatePointCpu()` at the impact point before hit 2+ and pass `prevEval.perturbedNormalAndStratumMm.w` as `preExistingDepthMm` (verified in Suite 4B!). |

---

### 7.2 Live Source-vs-Config & Implementation Discrepancy Audit Log

Every item below was verified directly against live disk files during manual authorship (zero engine source or config files were altered):

1. **`NestedDeformationClipmap` — `cascade_blend_tiles` Config Parameter (Resolved):**
   - Wired through `NestedClipmapLookupUniforms` (`invPitchCm[3]` / `pitchCm[3]`) into both `sampleNestedDeformationBatchKernel` and `TerrainClipmap.metal`'s `clipmapSampleNestedDeformation` for smooth border cross-fading across Cascades `0 -> 1 -> 2`.
2. **`NestedDeformationClipmap` — `DeformTileTransferDesc::flags` Active-Tile Restore Bit (Resolved):**
   - `nestedDeformRestoreTilesKernel` binds `activeTileMask` and marks restored tiles active whenever `kDeformTileFlagMarkActive` and `kDeformTileFlagHasLogicalTile` are set on `DeformTileTransferDesc::flags`.
3. **`Deformation.metal` vs `NestedDeformationClipmap.metal` — Diagonal Neighbor Tile Wake Parity (Resolved):**
   - `NestedDeformationClipmap.metal` (`nestedDeformRelaxKernel`) now wakes all 8 surrounding tiles (4 cardinal + 4 diagonal corners), matching `Deformation.metal`.
4. **`Deformation.metal` vs `NestedDeformationClipmap.metal` — Shear Slip Clamping & Anisotropic Rim Cap:**
   - `NestedDeformationClipmap.metal` clamps `aux.z/w` (`shearSlipXMm/YMm`) to `[-12.7, +12.7]` (matching `int8_t shearX100um/shearY100um` persistence range) and caps shear rim anisotropy `beta <= 0.55f`, whereas `Deformation.metal` leaves `aux.z/w` unclamped and caps `beta <= 0.60f`.
5. **`DeformationField.hpp` vs `NestedDeformationClipmap.hpp` — `NestedDeformationClipmap` Lacks `R16Float` Compact Relaxation Mode:**
   - `Deformation.metal` provides `seedPoreFromState` + `relaxPoroelasticStepCompact` (cutting single-cascade VRAM from `8.0 MiB` to `5.0 MiB`), whereas `NestedDeformationClipmap.metal` provides only the standard `stateIn/auxIn -> stateOut/auxOut` relaxation kernel (keeping total 3-cascade VRAM at `16.0 MiB` by sharing one `4.0 MiB` scratch pair across all 3 cascades).
6. **`SurfaceDentGouge` — `MaterialTraits` Coupling & `max_tracked_objects` Policy Scope:**
   - `SurfaceDentGouge.hpp` does not `#include "Engine/Materials/MaterialTraits.hpp"`; `ObjectSurfaceDentField::recordStrike()` derives Tabor indentation depth from the four archetype hardnesses in `surface_dent_gouge_config.json` (`steel=1800`, `timber=65`, `stone=420`, `tissue=2.5 MPa`). Callers wanting direct `MaterialLibrary` yield-strength coupling should compute `depthMm`/`kt` from `MechanicalTrait::yieldStressPa` and call `packSurfaceDentStamp()` + `addStamp()` (shown in §5.2).
   - `SurfaceDentGougeConfig::maxTrackedObjects` (`512` default) is a parsed configuration budget cap rather than an allocated container inside `SurfaceDentGouge.hpp` (each tracked 3D object owns a self-contained `ObjectSurfaceDentField` instance).
   - In `evaluateSurfaceDentField` (`SurfaceDentGouge.h` line 356), `totalDentMm` is clamped to `params.maxDentDepthMm`, while `totalRimMm` is unclamped across overlapping stamps (each individual stamp's rim is bounded by `depthMm * kDentRimRatioMax`).

---

## Appendix A — Analytical Proofs: Rim Volume Conservation, Poroelasticity & Cascade Diffusion CFL

### A.1 Exact Integral Proof of Volume-Conserving Rim Heave (`computeRimAreaScale`)

Both `DeformationField.hpp` (lines 198–207) and `NestedDeformationClipmap.h` (lines 273–277) derive the perimeter berm height multiplier analytically so that the laterally displaced soil volume $(1 - f_{\text{comp}})V_{\text{indent}}$ equals the raised perimeter berm volume $V_{\text{rim}}$ to machine precision across any contact aspect ratio:

1. **Normalized Indentation Volume Integral ($r \in [0, 1]$):**
   In normalized elliptical/radial coordinates $(u/L_h, v/W_h)$ with Jacobian $L_h W_h\,r\,dr\,d\theta$, the parabolic contact bowl $w_{\text{in}}(r) = 1 - r^2$ integrates to:
   $$I_{\text{in}} = \int_0^1 (1 - r^2)\,r\,dr = \left[\frac{r^2}{2} - \frac{r^4}{4}\right]_0^1 = \frac{1}{4}$$

2. **Normalized Perimeter Rim Integral ($r \in [1, 1 + \delta r]$, $s = (r - 1)/\delta r \in [0, 1]$):**
   With $r = 1 + \delta r\,s$ and $dr = \delta r\,ds$, the $C^1$ quartic bell $w_{\text{rim}}(s) = 16 s^2 (1 - s)^2$ integrates to:
   $$I_{\text{rim}} = \int_0^1 16 s^2 (1 - s)^2 (1 + \delta r\,s)\,\delta r\,ds = 16\,\delta r\left[\int_0^1 (s^2 - 2s^3 + s^4)\,ds + \delta r\int_0^1 (s^3 - 2s^4 + s^5)\,ds\right]$$
   Using standard Beta-function values $\int_0^1 s^2(1-s)^2\,ds = \frac{2!\,2!}{5!} = \frac{1}{30}$ and $\int_0^1 s^3(1-s)^2\,ds = \frac{3!\,2!}{6!} = \frac{1}{60}$:
   $$I_{\text{rim}} = 16\,\delta r\left(\frac{1}{30} + \frac{\delta r}{60}\right) = \frac{8}{15}\,\delta r\left(1 + \frac{1}{2}\delta r\right)$$

3. **Exact Conservation Ratio (`rimAreaScale`):**
   $$\frac{I_{\text{in}}}{I_{\text{rim}}} = \frac{1/4}{\frac{8}{15}\,\delta r\,(1 + 0.5\,\delta r)} = \frac{15}{32\,\delta r\,(1 + 0.5\,\delta r)}$$
   Adding the anisotropic shear bulldozing modulation $1 + \beta\cos\theta$ preserves total volume identically because $\int_0^{2\pi} \beta\cos\theta\,d\theta = 0$!

### A.2 Worked Numerical Footprint Calculation (`820 N` Boot on Wet Mud, `Cascade 0 = 1.5 cm`)

Trace the exact numbers evaluated by `nestedDeformStampKernel` for the `makeBootSoleStamp()` call in Suite 3 (`VolumetricTerrainDeformationTest.mm` lines 848–849):
- **Inputs:** $L_h = 13.0\text{ cm}$, $W_h = 4.5\text{ cm}$, $W_{\text{rim}} = 0.95 \times 4.5 = 4.275\text{ cm}$, $F_N = 820\text{ N}$, $F_s = 90\text{ N}$, $\Delta t_c = 0.20\text{ s}$, $E = 1.8\text{ MPa}$, $\sigma_y = 16\text{ kPa}$, $h_{\text{layer}} = 65\text{ mm}$, $\phi = 0.42$, $k_h = 3.5\times 10^{-5}\text{ m/s}$, $S_w = 0.72$, $A_{\text{lug}} = 0.14$.
- **Contact Stress:** Area $A = \pi(0.13)(0.045) = 0.018378\text{ m}^2$, average pressure $p_{\text{avg}} = 820 / 0.018378 = 44.62\text{ kPa}$, peak stress $\sigma_{\text{peak}} = 2\,p_{\text{avg}} = 89.24\text{ kPa}$.
- **Plastic Yield Depth:** Against virgin mud ($z = 0 \Rightarrow \sigma_{y,\text{eff}} = 16\text{ kPa}$), excess ratio $= (89.24 - 16)/16 = 4.577$, yielding saturating peak depth:
  $$d_{p,\text{peak}} = \min\!\left(65,\; 0.65 \times 65 \times (1 - e^{-0.90 \times 4.577})\right) = 42.25 \times 0.9837 = 41.56\text{ mm}$$
- **Pore Collapse vs Rim Heave:** $f_{\text{comp}} = 0.42 \times 1.0 \times 0.80 = 0.336$, so $33.6\%$ collapses pore space and $66.4\%$ ($d_{\text{disp}} = 27.60\text{ mm}$) displaces laterally into the perimeter rim with $\delta r = 4.275 / 4.5 = 0.95$ and `rimAreaScale` $= \frac{15}{32(0.95)(1.475)} = 0.3345$.
- **Anatomical Profile Modulation (`evalNestedStampProfile`):**
  - **Heel pad (`u = -8.0 cm`, `uNorm = -0.615`):** `heelPad = 1.15`, `basePressure = 1.43`, modulated by lug rib $\to w_{\text{mod}} \approx 1.35 \text{–} 1.55$, carving a crisp `~22–28 mm` heel bowl!
  - **Arch bridge (`u = -1.5 cm`, `uNorm = -0.115`):** `archPinch = 0.997` narrows sole width by `28%`, `basePressure ≈ 0.40`, carving a visibly shallow arch bridge (`< 85%` of heel and forefoot!).
  - **Metatarsal ball (`u = +6.5 cm`, `uNorm = +0.50`):** `ballPad = 1.22`, `basePressure ≈ 1.50`, carving a deep forefoot push-off print!
  - **Skempton $B$ & Darcy Water Expulsion:** $B = 0.72(0.35 + 0.65 \times 0.42) = 0.4486$, generating up to `~40 kPa` initial excess pore pressure inside the heel/ball pads that drains laterally and vertically during the 12 sparse relaxation waves, leaving gleaming `aux.y` puddles in the footprint trough!

### A.3 Multi-Cascade Explicit Biot-Darcy Diffusion CFL Analysis (`poreAlpha`)

The 2D explicit 5-point Laplacian $p_C^{n+1} = p_C^n + \alpha_p(p_L + p_R + p_D + p_U - 4 p_C)$ is strictly non-oscillatory and stable under Neumann boundary conditions iff $\alpha_p \le 0.25$. Both `prepareDeformationParams()` and `prepareNestedCascadeParams()` enforce a hard stability clamp at **`0.22f`**:

$$\alpha_p = \min\!\left(0.22,\; \frac{\Delta t\,D_p}{\Delta x^2}\right)$$

| Cascade / Field | Pitch $\Delta x$ | Unclamped $\Delta t\,D_p / \Delta x^2$ (`dt=33.3ms`, `D_p=0.04`) | Active Clamped `poreAlpha` | Effective Diffusion Speed |
|---|---|---|---|---|
| `Nested` Cascade 0 | `0.015 m` | `5.926` | **`0.2200` (clamped)** | Safe, monotone (`0` checkerboard ringing) |
| `Nested` Cascade 1 | `0.060 m` | `0.370` | **`0.2200` (clamped)** | Safe, monotone |
| `DeformationField` Core | `0.100 m` | `0.133` | `0.1333` (exact physical) | Exact physical Biot diffusivity |
| `Nested` Cascade 2 | `0.240 m` | `0.023` | `0.0231` (exact physical) | Exact physical Biot diffusivity |

> **Tuning Guidance:** If you need exact physical lateral pore-diffusion velocity at Cascade 0 (`1.5 cm`) without hitting the `0.22` clamp, reduce `dt_s` (e.g., `0.0012 s`) and raise `relax_substeps = 4`—never bypass the `0.22` cap, or explicit diffusion will checkerboard and blow up to `±400 kPa`!

---

## Appendix B — Temporal Halo-Blocked SRAM Architecture & SIMDgroup Compaction Deep Dive

### B.1 Shrinking Temporal Halo Pyramid (`sP[2][24][24]` Inside 16x16 Threadgroup)

Evaluating `K` sequential pore-diffusion substeps naively requires `K` full GPU dispatches (`2K` full texture read/write round-trips across DRAM). `relaxPoroelasticStep` (`Deformation.metal` lines 274–378) and `nestedDeformRelaxKernel` (`NestedDeformationClipmap.metal` lines 283–385) collapse `K = 1..4` substeps into **one single dispatch** using a shrinking halo pyramid in threadgroup SRAM (`4,608 B` ping-pong float array + `32 B` `tgFlags[8]` = **`4,640 B` total TG SRAM**, allowing high threadgroup occupancy across all 40 M5 Max GPU cores):

```text
Temporal Halo-Blocked SRAM Pyramid (16x16 Core Tile + K-Cell Halo Border, shown for K=3 -> 22x22 SRAM)
=============================================================================================================
  Step 0 Read:  256 threads cooperatively load (16 + 2K)^2 = 22 x 22 = 484 pore floats into sP[0][0..21][0..21]
  Step 0 Write: Inner shrinking box [1..20]x[1..20] = 20 x 20 = 400 floats -> sP[1]  (2 passes of 256 threads)
  Step 1 Write: Inner shrinking box [2..19]x[2..19] = 18 x 18 = 324 floats -> sP[0]  (2 passes of 256 threads)
  Step 2 Write: Core tile [3..18]x[3..18] = 16 x 16 = 256 own threads -> stateOut.w (1 coalesced texture write!)

         +--- 22x22 Loaded Halo (Step 0 Input: sP[0]) ---+
         |  +--- 20x20 Valid After Step 0 (sP[1]) ----+  |
         |  |  +--- 18x18 Valid After Step 1 (sP[0])+ |  |
         |  |  |  +=== 16x16 Core Tile Output ===+  | |  |
         |  |  |  |   Exact K=3 Neumann-BC       |  | |  |
         |  |  |  |   Pore + Elastic + Water +   |  | |  |
         |  |  |  |   Sinter + Weather Result!   |  | |  |
         |  |  |  +==============================+  | |  |
         |  |  +------------------------------------+ |  |
         |  +-----------------------------------------+  |
         +-----------------------------------------------+

  Bandwidth Reduction at K = 3:
    Naive 3 passes: 3 * (stateIn + auxIn + stateOut + auxOut) = 3 * 32 B/texel = 96 B/texel
    Temporal Halo:  1 * (stateIn + auxIn + stateOut + auxOut) + 0.89 * 8 B halo = ~39 B/texel (2.46x DRAM cut!)
    Combined with Active-Tile Sparsity (~16 active tiles / 1024 total = 1.56%): >150x total DRAM reduction!
=============================================================================================================
```

### B.2 Single-SIMDgroup 32-Thread Active-Tile Compaction Walkthrough (`deformationBuildIndirect` / `nestedDeformBuildIndirectKernel`)

Because `kNestedTotalTiles = 1,024` equals **`32 lanes x 32 bits/uint32`**, the **entire `512 x 512` grid's active-tile map fits inside ONE 32-thread Apple Silicon SIMDgroup** (`128 bytes` = 1 cache line!):

1. Lane `l` (`0..31`) loads `uint w = activeTileMask[l] | syncTileMask[l]` (one 32-bit word representing tile row `ty = l`, columns `tx = 0..31`!).
2. Lane `l` zeroes `nextActiveTileMask[l] = 0u` and `nextSyncTileMask[l] = 0u` in place (eliminating any separate clear pass or CPU memset!).
3. `cnt = popcount(w)` counts active tiles in row `l`; `dst = simd_prefix_exclusive_sum(cnt)` computes the exact output offset for row `l` in a single hardware SIMDgroup shuffle; `total = simd_sum(cnt)` computes total active tiles across all 1,024 tiles.
4. Each lane loops only over set bits (`ctz(w); w &= w - 1;`), packing `(ty << 16) | tx` into `activeTileList[dst++]`.
5. Lane `0` writes `NestedDeformIndirectArgs{ total, 1u, 1u, total }` directly for the immediately following `dispatchThreadgroupsWithIndirectBuffer`—**zero CPU readback, zero GPU-CPU bubble, sub-2-microsecond overhead!**

### B.3 VRAM Configuration Comparison Matrix

| Mode / System | Resident Textures | Shared / Ping-Pong Buffers | Total GPU VRAM | Best Use Case |
|---|---|---|---|---|
| `DeformationField` Standard (`relaxPoroelasticStep`) | `2x` (`stateA/B` + `auxA/B`, `RGBA16F`) | Active/sync masks + indirect (`~4.5 KiB`) | `8.00 MiB` | Single `512^2` arena with full double-buffered read/write simplicity |
| `DeformationField` Compact (`relaxPoroelasticStepCompact`) | `1x` `state` + `1x` `aux` (`RGBA16F`) + `2x` `pore` (`R16F`) | Active/sync masks + indirect (`~4.5 KiB`) | **`5.00 MiB`** (`-37.5%`) | Memory-constrained single `512^2` arena |
| `NestedDeformationClipmap` (`3` Cascades) | `3x` (`state` + `aux`, `RGBA16F` = `12 MiB`) + `1x` shared scratch pair (`4 MiB`) | Active/sync masks + indirect (`~14 KiB`) + CPU sparse cache (`~1–2 KiB/active tile`) | **`16.00 MiB`** | Production open-world hero `1.5 cm` boot/blade + `122.88 m` macro + `100 m+` persistence |

---

## Appendix C — Production Metal Host Harness for `NestedDeformationClipmap`

The complete Objective-C++ / Metal host implementation below (directly grounded in `tests/VolumetricTerrainDeformationTest.mm` lines 801–1061) demonstrates zero-leak scroll eviction, sparse `PersistentDeformPageCache` compression/restoration, and even-wave indirect relaxation:

```objc
// Complete production scroll handler synchronizing GPU toroidal tiles with CPU PersistentDeformPageCache.
void executeCascadeScroll( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
                           id<MTLComputePipelineState> psoEvict,
                           id<MTLComputePipelineState> psoRestore,
                           id<MTLTexture> cascadeStateTex, id<MTLTexture> cascadeAuxTex,
                           NestedDeformationClipmapSystem& sys,
                           const CascadeScrollPlan& plan,
                           id<MTLBuffer> persistentDescBuf,    // Pre-allocated: 1024 * 16 B = 16 KiB
                           id<MTLBuffer> persistentStagingBuf  // Pre-allocated: 1024 * 256 * 8 B = 2.0 MiB
) {
    // 1. Evict departing tiles from GPU RGBA16F textures -> 8 B/cell staging -> CPU sparse page cache
    if ( !plan.tilesToEvict.empty() ) {
        const uint32_t nEvict = uint32_t( plan.tilesToEvict.size() );
        auto* descs = static_cast<DeformTileTransferDesc*>( persistentDescBuf.contents );
        for ( uint32_t i = 0u; i < nEvict; ++i ) {
            const auto& k = plan.tilesToEvict[i];
            descs[i] = DeformTileTransferDesc{
                uint32_t( k.worldTileX ) & ( kNestedTilesPerAxis - 1u ),
                uint32_t( k.worldTileY ) & ( kNestedTilesPerAxis - 1u ),
                i, 0u };
        }
        id<MTLCommandBuffer> cb = [queue commandBuffer];
        id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
        [enc setComputePipelineState:psoEvict];
        [enc setTexture:cascadeStateTex atIndex:0];
        [enc setTexture:cascadeAuxTex   atIndex:1];
        [enc setBuffer:persistentDescBuf    offset:0 atIndex:0];
        [enc setBuffer:persistentStagingBuf offset:0 atIndex:1];
        [enc setBytes:&nEvict length:sizeof( nEvict ) atIndex:2];
        [enc dispatchThreadgroups:MTLSizeMake( nEvict, 1, 1 )
            threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
        [enc endEncoding];
        [cb commit];
        [cb waitUntilCompleted];

        const auto* staged = static_cast<const PackedDeformCell*>( persistentStagingBuf.contents );
        for ( uint32_t i = 0u; i < nEvict; ++i ) {
            // Untouched tiles skip immediately with 0 B allocated!
            sys.pageCache().storeTile(
                plan.tilesToEvict[i],
                std::span<const PackedDeformCell>( staged + size_t( i ) * kNestedTileCells, kNestedTileCells ) );
        }
    }

    // 2. Restore returning modified tiles from sparse cache (or zero-clear untouched entering tiles!)
    if ( !plan.tilesToRestore.empty() ) {
        const uint32_t nRest = uint32_t( plan.tilesToRestore.size() );
        auto* descs  = static_cast<DeformTileTransferDesc*>( persistentDescBuf.contents );
        auto* staged = static_cast<PackedDeformCell*>( persistentStagingBuf.contents );
        uint32_t stagedTiles = 0u;
        for ( uint32_t i = 0u; i < nRest; ++i ) {
            const auto& k = plan.tilesToRestore[i];
            const uint32_t ptx = uint32_t( k.worldTileX ) & ( kNestedTilesPerAxis - 1u );
            const uint32_t pty = uint32_t( k.worldTileY ) & ( kNestedTilesPerAxis - 1u );
            if ( sys.pageCache().contains( k ) ) {
                (void)sys.pageCache().restoreTile(
                    k, std::span<PackedDeformCell>( staged + size_t( stagedTiles ) * kNestedTileCells,
                                                    kNestedTileCells ) );
                descs[i] = DeformTileTransferDesc{ ptx, pty, stagedTiles++, 1u };
            } else {
                descs[i] = DeformTileTransferDesc{ ptx, pty, 0xFFFFFFFFu, 0u }; // Zero-clear virgin tile
            }
        }
        id<MTLCommandBuffer> cb = [queue commandBuffer];
        id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
        [enc setComputePipelineState:psoRestore];
        [enc setTexture:cascadeStateTex atIndex:0];
        [enc setTexture:cascadeAuxTex   atIndex:1];
        [enc setBuffer:persistentDescBuf    offset:0 atIndex:0];
        [enc setBuffer:persistentStagingBuf offset:0 atIndex:1];
        [enc setBytes:&nRest length:sizeof( nRest ) atIndex:2];
        [enc dispatchThreadgroups:MTLSizeMake( nRest, 1, 1 )
            threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
        [enc endEncoding];
        [cb commit];
        [cb waitUntilCompleted];
    }
}
```

---

## Appendix D — `SurfaceDentGouge` Octahedral Precision, Worked Strikes & Stratigraphy / Fracture Tables

### D.1 Octahedral `snorm16` Unit-Vector Encoding Precision (`encodeOctUnit3` / `decodeOctUnit3`)

Packing both the 3D impact normal (`impactAxisLocal`) and 3D gouge strike direction (`strikeTangentLocal`) into **4 bytes each** (`2 x int16_t` = `8 B` total instead of `24 B` FP32) is what enables `SurfaceDentStamp` to hit **exactly `32 bytes`** (`4` stamps per 128-byte Apple Silicon cache line, `SurfaceDentGouge.h` lines 181–211):

- **Mapping:** Projects unit vector $\hat{\mathbf{n}} \in S^2$ onto the $L^1$ octahedron $(o_x, o_y) = (n_x, n_y)/(|n_x|+|n_y|+|n_z|)$; folds the negative hemisphere $n_z < 0$ across diagonals via $(o_x', o_y') = ((1 - |o_y|)\,\mathrm{sgn}(o_x),\; (1 - |o_x|)\,\mathrm{sgn}(o_y))$; rounds onto `[-32767, +32767]` (`step = 3.052e-5`).
- **Worst-Case Angular Error:** `< 0.0028 degrees` (`< 4.9e-5 rad`) anywhere on the unit sphere—completely imperceptible in normal-mapped specular reflections and well inside the `< 5e-4` CPU<->GPU parity gate!
- **Gram-Schmidt Guard:** In `evaluateSurfaceDentField()` (lines 291–295), decoded `strikeTangent` is explicitly re-orthogonalized against decoded `impactAxis` (`tang = normalize(rawT - axis * dot(rawT, axis))`), guaranteeing an exact right-handed orthonormal frame $(\hat{\mathbf{T}}, \hat{\mathbf{B}}, \hat{\mathbf{a}})$ even if the caller passed a non-orthogonal graze vector!

### D.2 Worked Numerical Strike Calculations (Suite 4 Verification Ground Truth)

#### Case 1 — Rusted Forged Steel Shield (`380 J` Sword Slash, `55 mm x 3.2 mm`, `DentArchetypeSteelArmor`)
1. **Tabor Hardness & Area:** $H_{\text{steel}} = 1,800\text{ MPa} = 1.8\times 10^9\text{ Pa}$; $A_{\text{plan}} = 0.67 \times 0.055 \times 0.0032 = 1.1792\times 10^{-4}\text{ m}^2$.
2. **Excavated Depth:**
   $$d_{\text{mm}} = 1000 \times \frac{0.65 \times 380}{1.8\times 10^9 \times 1.1792\times 10^{-4}} = \frac{247,000}{212,256} = 1.1637\text{ mm} \quad (\text{packed } 116 \times 0.01 = 1.16\text{ mm})$$
3. **Notch Root Radius & Inglis-Neuber $K_t$:** $\rho = \mathrm{clamp}(0.22 \times 3.2,\; 0.30,\; 4.0) = 0.704\text{ mm}$, giving:
   $$K_t = 1 + 2\sqrt{\frac{1.1637}{0.704}} = 1 + 2(1.2857) = 3.571 \quad (\text{packed Q8.8} = 914 \Rightarrow 3.570)$$
4. **Ductile Rim Heave:** Peak perimeter rim height $h_{\text{rim}} = 1.16 \times 0.55 = +0.638\text{ mm}$ at midpoint $s = 0.5$ (`y = 0.16 + 0.5 * 0.15 = 0.235 cm`, where $w_{\text{rim}}(0.5) = 16(0.25)(0.25) = 1.0$).
5. **Stratified Core Exposure:** $d_{\text{stratum}} = 1.10 \times 1.1637 = 1.280\text{ mm}$, which cleanly cuts past the `0.40 mm` rust skin of `makeRustedSteelStratifiedProfile()` (`StratifiedInterior.hpp` line 98), flipping surface BRDF from matte non-metallic rust (`metallic=0.0`, `rough=0.84`) to gleaming forged steel (`metallic=0.98`, `rough=0.22`)!

#### Case 2 — Charred/Painted Oak Door Double Strike (`2 x 220 J` Slash, `85 mm x 5.5 mm`, `DentArchetypeWoodTimber`)
1. **Hit 1:** $H_{\text{timber}} = 65\text{ MPa}$, $A_{\text{plan}} = 0.67 \times 0.085 \times 0.0055 = 3.13225\times 10^{-4}\text{ m}^2$:
   $$d_{1,\text{mm}} = 1000 \times \frac{0.65 \times 220}{6.5\times 10^7 \times 3.13225\times 10^{-4}} = 7.024\text{ mm}$$
   $\rho = 0.22 \times 5.5 = 1.21\text{ mm} \Rightarrow K_{t,1} = 1 + 2\sqrt{7.024 / 1.21} = 5.819$; $d_{\text{exp},1} = 1.10 \times 7.024 = 7.726\text{ mm}$ (still within the `8.0 mm` outer char boundary!).
2. **Hit 2 (passing `preExistingDepthMm = 7.726`):** Adds a second `7.024 mm` stamp at the exact same slash:
   - Total dent depth doubles to `14.05 mm` (`> 1.8x` Hit 1).
   - Exposed stratum reaches $7.726 + 7.726 = 15.45\text{ mm}$ (`> 8.5 mm`), slicing completely through dark char into bright golden wet sapwood (`albedo.r = 0.46` vs char `0.05` = `> 9x` brighter!).
   - Cumulative notch stress concentration adds excess $(K_{t,1}-1) + (K_{t,2}-1) \Rightarrow K_{t,\text{total}} = 1 + 4.819 + 4.819 = 10.64$, flagging imminent fracture to `DestructionSystem`!

### D.3 Canonical `StratifiedInterior` Profile Reference (`Engine/Materials/Frontier/StratifiedInterior.hpp`)

All 3 built-in `128 B` cache-line `StratifiedMaterialProfile` archetypes directly consumed by `SurfaceDentGouge::perturbedNormalAndStratumMm.w`:

| Profile Builder | Stratum | Depth Band (mm) | Albedo RGB (linear) | Dry Rough | $F_0$ | Metallic | Porosity | Sorptivity ($\text{mm}/\sqrt{\text{s}}$) | $G_c$ ($\text{J/m}^2$) | Impedance $Z$ (MRayl) | Blend Band (mm) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `makeMasonryWallStratifiedProfile` | 0: Chipped Limewash | `0.0 – 2.0` | `(0.78, 0.75, 0.69)` | `0.86` | `0.035` | `0.00` | `0.28` | `0.18` | `45` | `4.2` | `0.35` |
| `makeMasonryWallStratifiedProfile` | 1: Weathered Mortar | `2.0 – 12.0` | `(0.54, 0.51, 0.46)` | `0.90` | `0.038` | `0.00` | `0.24` | `0.26` | `95` | `5.8` | `1.20` |
| `makeMasonryWallStratifiedProfile` | 2: Porous Brick | `12.0 – 80.0` | `(0.42, 0.17, 0.12)` | `0.82` | `0.042` | `0.00` | `0.22` | `0.34` | `185` | `7.6` | `4.00` |
| `makeMasonryWallStratifiedProfile` | 3: Dry Inner Brick | `80.0 – 500.0` | `(0.33, 0.13, 0.09)` | `0.78` | `0.045` | `0.00` | `0.15` | `0.14` | `240` | `8.9` | `4.00` |
| `makeRustedSteelStratifiedProfile` | 0: Oxidized Rust Skin | `0.0 – 0.40` | `(0.34, 0.13, 0.06)` | `0.84` | `0.055` | `0.00` | `0.18` | `0.12` | `65` | `14.0` | `0.06` |
| `makeRustedSteelStratifiedProfile` | 1: Bright Forged Steel | `0.40 – 200.0` | `(0.64, 0.66, 0.70)` | `0.22` | `0.580` | `0.98` | `0.00` | `0.00` | `28,000` | `45.6` | `0.06` |
| `makeCharredTimberStratifiedProfile` | 0: Charred Bark | `0.0 – 8.0` | `(0.05, 0.045, 0.04)` | `0.94` | `0.025` | `0.00` | `0.48` | `0.28` | `35` | `0.9` | `1.00` |
| `makeCharredTimberStratifiedProfile` | 1: Wet Sapwood | `8.0 – 35.0` | `(0.46, 0.33, 0.20)` | `0.64` | `0.040` | `0.00` | `0.35` | `0.30` | `420` | `2.4` | `2.50` |
| `makeCharredTimberStratifiedProfile` | 2: Golden Heartwood | `35.0 – 300.0` | `(0.58, 0.40, 0.18)` | `0.52` | `0.042` | `0.00` | `0.15` | `0.08` | `780` | `3.6` | `2.50` |

### D.4 Downstream `DestructionSystem` Material Toughness Reference (`Engine/World/Destruction/DestructionSystem.hpp`)

When `SurfaceDentGouge` elevates `fractureStressConcKt` and hands an amplified `StructuralImpact` into `DestructionSystem::applyImpactInto()`, bond fracture evaluates against `materialProps(StructuralMaterialKind)` (lines 100–122):

| `StructuralMaterialKind` | $\rho$ ($\text{kg/m}^3$) | $E$ (GPa) | $G_c$ Split / Cross ($\text{J/m}^2$) | $\sigma_t$ Perp / Par (MPa) | $\sigma_c$ (MPa) | $\tau_s$ (MPa) | Mohr-Coulomb $\mu$ | Weibull $m$ | Yield (MPa) | Plastic Tear Strain |
|---|---|---|---|---|---|---|---|---|---|---|
| `MasonryStone (0)` | `2410` | `24.0` | `180 / 180` | `0.42 / 0.42` | `28.0` | `0.95` | `0.68` | `6.5` | `0.42` | `0.000` (brittle) |
| `Timber (1)` | `670` | `12.0` | `320 / 4200` | `3.20 / 48.0` | `36.0` | `8.20` | `0.25` | `9.5` | `3.20` | `0.035` (fibrous) |
| `CastWroughtIron (2)` | `7860` | `195.0` | `3800 / 3800` | `210.0 / 210.0` | `520.0` | `135.0` | `0.05` | `28.0` | `155.0` | `0.140` (ductile hinge) |
| `LeadedGlass (3)` | `2510` | `70.0` | `120 / 120` | `12.0 / 12.0` | `350.0` | `9.50` | `0.05` | `5.0` | `12.0` | `0.000` (spiderweb) |
| `PlasterCeramic (4)` | `2050` | `10.0` | `45 / 45` | `0.85 / 0.85` | `12.0` | `0.70` | `0.35` | `6.0` | `0.85` | `0.000` (spall) |

---

## Appendix E — Unified Visual-Physics-IK Lockstep Architecture

OrraMetal eliminates the classic AAA bug where rendered boot prints, physics contact planes, puddle reflections, and character IK foot targets disagree. All terrain and 3D surface consumers read the **exact same GPU/CPU authoritative fields**:

```mermaid
classDiagram
    class NestedDeformationClipmapSystem {
        +NestedDeformationClipmapConfig cfg_
        +PersistentDeformPageCache pageCache_
        +updateAnchor(newCenterCm) array~CascadeScrollPlan,3~
        +makeCascadeParams(c, stampCount) NestedCascadeParams
        +makeLookupUniforms() NestedClipmapLookupUniforms
        +makeBootSoleStamp(...) NestedDeformStamp
        +makeBladeGougeStamp(...) NestedDeformStamp
        +residentVramBytes() size_t
    }

    class PersistentDeformPageCache {
        +FlatHashMap~uint64_t,uint32_t~ keyToSlot_
        +vector~PersistentDeformPage~ pages_
        +storeTile(key, rawCells256) bool
        +restoreTile(key, outCells256) bool
        +contains(key) bool
        +stats() PersistentCacheStats
    }

    class ObjectSurfaceDentField {
        +SurfaceDentGougeConfig cfg_
        +array~SurfaceDentStamp,64~ stamps_
        +recordStrike(...) SurfaceDentStamp
        +addStamp(stamp) void
        +evaluatePointCpu(query) SurfaceDentEvalOutput
        +evaluateBatchCpu(inputs, outputs) void
    }

    class StratifiedMaterialProfile {
        +uint32_t profileId
        +uint32_t stratumCount
        +MaterialStratum strata[4]
    }

    class StructuralImpact {
        +V3 worldPosCm
        +V3 normal
        +V3 impulseNs
        +float energyJ
        +HitModality modality
    }

    NestedDeformationClipmapSystem *-- PersistentDeformPageCache : "owns 0-byte-sparse LRU cache"
    ObjectSurfaceDentField ..> StratifiedMaterialProfile : "feeds exposedStratumDepthMm"
    ObjectSurfaceDentField ..> StructuralImpact : "amplifies impact via Inglis-Neuber K_t"
```

```mermaid
sequenceDiagram
    participant IK as "FullBodyIK / Character Feet"
    participant Deform as "NestedDeformationClipmap (1.5/6/24 cm)"
    participant SDF as "VolumetricTerrainSdf (16^3 Sparse Bricks)"
    participant Hydro as "TerrainSvtAndErosion (256^2 SWE + SVT)"
    participant Render as "G-Buffer / HybridReflections"

    IK->>Deform: "Emit makeBootSoleStamp() on heel-strike & toe-off"
    Deform->>Deform: "nestedDeformStampKernel + indirect nestedDeformRelaxKernel (0.012 ms)"
    Deform-->>Hydro: "Feed netDisplacementMm (carved bowl + rim) & squeezedWaterMm"
    Hydro->>Hydro: "terrainHydroThermalFluxKernel + StepKernel -> rain pools inside boot print!"
    IK->>SDF: "queryAuthoritativeSurface(footXY, deformNetCm)"
    SDF-->>IK: "AuthoritativeSurfaceHit (< 0.1 mm lockstep with Dual-Contouring mesh + overhang ceiling)"
    Deform-->>Render: "sampleNestedDeformationBatchKernel -> micro-tread vertex offset + pore wetness"
    Hydro-->>Render: "Puddle reflectance mask (> 0.7 in depression) -> HybridReflections"
```

---

## Appendix F — Complete Verification Suite Cross-Reference (`tests/VolumetricTerrainDeformationTest.mm`)

Use this table to trace every regression gate across terrain, volumetric SDF, SVT erosion, multi-scale deformation, and 3D object damage:

| Suite | Subsystem Under Test | Exact Line Range | Key Assertions & CI Budgets |
|---|---|---|---|
| **Suite 0** | Mirrored JSON Config Registry (all 4 configs) | Lines `157–191` | Loads `VolumetricTerrainSdf`, `TerrainSvtAndErosion`, `NestedDeformationClipmap`, `SurfaceDentGouge`; verifies `SchemaVersionMismatch` on `schema_version=2` and strict rejection of `typo_key` |
| **Suite 1** | `VolumetricTerrainSdf` (`16^3` Sparse Bricks) | Lines `197–460` | Horizontal tunnel overhang (`> 40` `-Z` ceiling tris, `~240 cm` head clearance), live GPU blast crater + displaced rim, Visual<->Physics/IK lockstep `< 0.1 mm`, CPU<->GPU `< 0.02 mm`, sparse VRAM `< 1%` of dense 3D voxel world, GPU Dual-Contouring extract p50 `< 0.25 ms` |
| **Suite 2** | `TerrainSvtAndErosion` (64K² SVT + Hydro/Thermal) | Lines `466–780` | SVT physical cache `<= 16 MiB` + exact LRU eviction, `75 deg` cliff triplanar stretch `< 1.10x` (vs `3.86x` naive), stochastic bombing anti-tiling, puddle pooling inside depression `> 2x` rim (`reflect > 0.7`), water conservation `< 0.05%`, solid conservation `< 0.005%`, `60 deg` sand relaxes to `34 deg` repose, GPU step p50 `< 0.25 ms` |
| **Suite 3** | `NestedDeformationClipmap` + `PersistentDeformPageCache` | Lines `786–1141` | `1.5 cm` Cascade 0 resolves `9x26 cm` boot heel (`> 10 mm`), arch bridge (`< 85%` of heel/ball), forefoot (`> 10 mm`), perimeter rim (`> 1.5 mm`), `3 cm` dragged sword gouge (`> 8 mm` trench + `> 0.5 mm` berm); active tiles `< 64/1024`; walk `+100 m` away (`>= 1008` empty tiles `0 B`, fresh ground `< 1e-4 mm`) & `100 m` back -> `maxRestoreErrMm < 0.05 mm` (measured `0.0269 mm`), GPU relax p50 `0.012 ms`, `16.0 MiB` VRAM |
| **Suite 4** | `SurfaceDentGouge` + `StratifiedInterior` + `DestructionSystem` | Lines `1148–1319` | `static_assert(sizeof(SurfaceDentStamp) == 32)`; rusted steel shield `380 J` slash (`dent < -0.5 mm`, `rim > 0.2 mm`, `stratum > 0.45 mm`, rust->steel metallic `0 -> >0.90`, `K_t > 2.2`); oak door 2x `220 J` slash (`stratum > 8.5 mm`, `albedo.r > 5x`, `K_t > 4.0`); `65,536` verts x `16` stamps GPU p50 `0.021 ms`, CPU<->GPU `maxParityErr < 5e-4` |
| **Suite 5** | Unified VRAM & Latency Scorecard vs UE 5.9 | Lines `1324–1368` | Total OrraMetal Unified Terrain + Multi-Scale Deformation VRAM vs UE 5.9 `520 MiB` baseline strictly `>= 10.0x` leaner! |

---

## Appendix G — Complete Exhaustive API & Shared Symbol Cross-Reference

### G.1 `DeformationField.hpp` (`namespace engine::physics::deformation`)

| Symbol | Kind | Targets | Byte Size / Value | Purpose & Unit Contract |
|---|---|---|---|---|
| `GridSize / GridMask` | `constexpr uint32_t` | CPU & MSL | `512u` / `511u` | Power-of-two toroidal resolution & wrap mask |
| `TileSize / TilesPerAxis / TotalTiles / ActiveMaskWords` | `constexpr uint32_t` | CPU & MSL | `16u` / `32u` / `1024u` / `32u` | `16x16` tile partition (`32 x 32 = 1024` tiles = `32` uint32 words) |
| `MaxRelaxSubsteps / MaxStampsPerDispatch` | `constexpr uint32_t` | CPU & MSL | `4u` / `64u` | Max fused SRAM halo substeps (`24x24` cap) & max stamps per pass |
| `PitchCm / PitchM` | `constexpr float` | CPU & MSL | `10.0f` / `0.1f` | Default single-cascade pitch (`51.2 m` box) |
| `SubstrateKind` | `enum : uint32_t` | CPU & MSL | `0..4` | `SubstrateSoilMud=0`, `Snow=1`, `Turf=2`, `SandGravel=3`, `Paving=4` |
| `StampShape` | `enum : uint32_t` | CPU & MSL | `0..1` | `ShapeEllipse=0`, `ShapeCapsule=1` |
| `FootstepContactEvent / RigidContactEvent` | `struct` | CPU & MSL | `80 B` each | High-level locomotion & rigid-body ground contact inputs |
| `DeformationStamp / DeformationParams` | `struct` | CPU & MSL | `96 B` each | GPU stamp descriptor & precomputed relaxation uniforms |
| `DeformationIndirectArgs` | `struct` | CPU & MSL | `16 B` | Indirect threadgroup dispatch args (`[0..11]` = Metal ABI) |
| `prepareDeformationParams(p, substeps=3, useActiveTiles=true)` | `inline void` | CPU | — | Precomputes `elasticDecay`, `drainDecay`, `sinterGain`, `washDecay`, `poreAlpha` (`<=0.22`), `snowFillStep` |
| `worldCmToCell / cellToTexel / texelToCell / texelToWorldCm` | `inline` | CPU & MSL | — | Wrap-exact signed toroidal coordinate transforms |
| `netDisplacementMm(state, aux)` | `inline float` | CPU & MSL | — | Authoritative surface offset `aux.x - state.x - state.y` (mm) |
| `computeRimAreaScale(halfL, halfW, rimW)` | `inline float` | CPU & MSL | — | Analytical `15 / (32 * dr * (1 + 0.5 * dr))` (`minR >= 4 cm`) |
| `stampFromFootstep(e)` / `stampFromRigid(e)` | `inline DeformationStamp` | CPU & MSL | — | Converts contact events to GPU stamps (clamps `halfL>=8, halfW>=6/8 cm`) |
| `makeFootstepFromMaterial(...)` | `inline FootstepContactEvent` | CPU | — | Bridges `MechanicalTrait` + `PorousTrait` directly into footstep events |
| `DeformationFieldConfig::fromConfig / applyToParams` | `struct` | CPU | — | Strict `schema_version=1` JSON loader + param applier |

### G.2 `NestedDeformationClipmap.{h,hpp}` (`namespace engine::physics::deformation::multiscale`)

| Symbol | Kind | Targets | Byte Size / Value | Purpose & Unit Contract |
|---|---|---|---|---|
| `kNestedCascadeCount / kNestedGridSize / kNestedTileCells` | `constexpr uint32_t` | CPU & MSL | `3u` / `512u` / `256u` | 3 cascades (`1.5 / 6.0 / 24.0 cm`), `256` cells per `16x16` tile |
| `NestedSubstrateKind` | `enum : uint32_t` | CPU & MSL | `0..4` | `SoilMud=0`, `Snow=1`, `Turf=2`, `SandGravel=3`, `Paving=4` |
| `NestedStampShape` | `enum : uint32_t` | CPU & MSL | `0..3` | `Ellipse=0`, `Capsule=1`, `BootSole=2`, `BladeGouge=3` |
| `NestedDeformStamp / NestedCascadeParams` | `struct` | CPU & MSL | `96 B` / `112 B` | Multi-scale stamp with `treadLugAmp` & tile-aligned cascade params |
| `PackedDeformCell / DeformTileTransferDesc` | `struct` | CPU & MSL | `8 B` / `16 B` | `10 um` persistent cell & GPU tile evict/restore transfer descriptor |
| `NestedDeformSample / NestedClipmapLookupUniforms` | `struct` | CPU & MSL | `32 B` / `64 B` | Authoritative query output & 3-cascade lookup uniforms |
| `packDeformCell / unpackDeformCell` | `inline` | CPU & MSL | — | Lossless `0.01 mm` plastic/rim + `0.1 mm` water/shear cell codec |
| `nestedNetDisplacementMm / nestedComputeRimAreaScale` | `inline float` | CPU & MSL | — | Net elevation offset & rim scale (`minR >= 1.0 cm`) |
| `evalNestedStampProfile(...)` | `inline void` | CPU & MSL | — | Evaluates `(outR, outWeightMod)` for `BootSole`, `BladeGouge`, `Capsule`, `Ellipse` |
| `PersistentDeformPage / PersistentTileKey / PersistentCacheStats` | `struct` | CPU | `32 B + 8*N` | 256-bit occupancy sparse page, 64-bit tile key (`±524,288` tiles), telemetry |
| `PersistentDeformPageCache` | `class` | CPU | O(`storedPages`) | `reset()`, `storeTile()`, `restoreTile()`, `contains()`, `stats()` |
| `NestedDeformationClipmapSystem` | `class` | CPU | `16 MiB` GPU | `reset()`, `updateAnchor()`, `makeCascadeParams()`, `makeLookupUniforms()`, `residentVramBytes()`, `makeBootSoleStamp()`, `makeBladeGougeStamp()` |

### G.3 `SurfaceDentGouge.{h,hpp}` (`namespace engine::physics::deformation::multiscale`)

| Symbol | Kind | Targets | Byte Size / Value | Purpose & Unit Contract |
|---|---|---|---|---|
| `kMaxSurfaceDentStampsPerObject / kDentRimRatioMax` | `constexpr` | CPU & MSL | `64u` / `1.5f` | Max stamps per object (`2,048 B`) & max encoded rim ratio |
| `SurfaceDentArchetype` | `enum : uint8_t` | CPU & MSL | `0..3` | `SteelArmor=0`, `WoodTimber=1`, `StoneMasonry=2`, `SoftTissue=3` |
| `SurfaceDentShape` | `enum : uint8_t` | CPU & MSL | `0..1` | `DentShapeBluntImpact=0`, `DentShapeSwordGouge=1` |
| `SurfaceDentStamp / SurfaceDentEvalParams / SurfaceDentQueryInput / SurfaceDentEvalOutput` | `struct` | CPU & MSL | `32 B / 32 B / 32 B / 48 B` | Cache-line-aligned (`4/128 B`) 3D object damage ABI |
| `dent_detail::encodeOctUnit3 / decodeOctUnit3` | `inline` | CPU & MSL | `4 B` (`2 x i16`) | Octahedral `snorm16` unit vector codec (`< 0.0028 deg` max err) |
| `packSurfaceDentStamp(...)` | `inline SurfaceDentStamp` | CPU & MSL | `32 B` | Quantizes local position, octahedral axes, depth/length/width, stratum, Q8.8 $K_t$, rim |
| `evaluateSurfaceDentField(query, stamps, params)` | `inline SurfaceDentEvalOutput` | CPU & MSL | — | Bit-identical 3D displaced position, analytical normal, stratum depth & $K_t$ |
| `ObjectSurfaceDentField` | `class` | CPU | `~2.1 KiB/obj` | `reset()`, `clear()`, `addStamp()`, `recordStrike()`, `makeEvalParams()`, `evaluatePointCpu()`, `evaluateBatchCpu()` |

---

## Appendix H — Physically-Calibrated Material & Strike Preset Cookbook

### H.1 Ground Substrate Calibration Matrix (`NestedDeformationClipmap` Boot Stamp @ `820 N`, `9 x 26 cm`, `Cascade 0 = 1.5 cm`)

| Ground Preset | `NestedSubstrateKind` | $E$ (MPa) | $\sigma_y$ (kPa) | $\phi$ | $k_h$ ($\text{m/s}$) | $S_w$ | Layer (mm) | Lug Amp | Expected Heel Depth & Rim Behavior |
|---|---|---|---|---|---|---|---|---|---|
| **Waterlogged Yard Mud** | `NestedSubstrateSoilMud` | `1.8` | `16.0` | `0.42` | `3.5e-5` | `0.72` | `65` | `0.14` | Deep `~24 mm` heel/ball, shallow arch, `+3–5 mm` displaced rim, visible `aux.y` water film + mud lift suction (`state.w < 0`) |
| **Firm Damp Garden Loam** | `NestedSubstrateSoilMud` | `4.5` | `42.0` | `0.38` | `1.8e-5` | `0.35` | `45` | `0.18` | Moderate `~10–14 mm` crisp tread imprint, modest `+1.5 mm` berm, low water squeeze |
| **Fresh Powder Snow** (`T = 266 K`) | `NestedSubstrateSnow` | `0.35` | `4.5` | `0.85` | `2.0e-4` | `0.05` | `120` | `0.25` | Very deep `~55–70 mm` boot plunge; `68%` pore collapse (`f_comp = 0.68`) -> minimal rim heave; hardens via sub-zero sintering (`state.z -> 0.95`)! |
| **Packed Wet Slush Snow** (`T = 274 K`) | `NestedSubstrateSnow` | `1.2` | `18.0` | `0.55` | `1.2e-4` | `0.60` | `80` | `0.16` | `~25 mm` print with slushy side berms, zero sintering (`T >= 273.15 K`), rapid pore drainage |
| **Springy Rain-Soaked Turf** | `NestedSubstrateTurf` | `6.5` | `58.0` | `0.35` | `5.0e-5` | `0.65` | `35` | `0.10` | Noticeable viscoelastic rebound (`state.y` rebounds over `tau = 0.25 s`), shallow `~5–8 mm` permanent divot |
| **Dry Beach Sand / Gravel** | `NestedSubstrateSandGravel` | `12.0` | `28.0` | `0.40` | `4.0e-4` | `0.05` | `90` | `0.12` | `~20 mm` soft-edged depression + generous displaced berm, zero pore pressure (`sat01 ~ 0.05`) |
| **Flagged Stone / Cobble Paving** | `NestedSubstratePaving` | `25000` | `5000` | `0.05` | `1.0e-8` | `0.40` | `20` | `0.00` | `peakStress (89 kPa) << yield (5 MPa)` -> **0.00 mm plastic indentation** (zero false footprints on stone!) |

### H.2 3D Object Combat Impact Matrix (`SurfaceDentGouge::recordStrike` Defaults)

| Combat Impact Scenario | Archetype & Shape | Energy (J) | Gouge $L \times W$ (mm) | Computed Depth (mm) | Rim Peak (mm) | Notch $K_t$ | Exposed Stratum Result (`StratifiedInterior`) |
|---|---|---|---|---|---|---|---|
| **Sword Slash vs Rusted Steel Shield** | `SteelArmor` / `SwordGouge` | `380 J` | `55 x 3.2` | `1.16 mm` | `+0.64 mm` | `3.57` | Cuts through `0.40 mm` rust -> gleaming steel (`metallic 0 -> 0.98`) |
| **Warhammer Blunt Blow vs Breastplate** | `SteelArmor` / `BluntImpact` | `520 J` | `42 x 38` | `0.15 mm` | `+0.08 mm` | `1.15` | Broad shallow armor dent; scratches oxide without fracturing plate |
| **Heavy Sword Slash vs Charred Oak Door (Hit 1)** | `WoodTimber` / `SwordGouge` | `220 J` | `85 x 5.5` | `7.02 mm` | `+1.97 mm` | `5.82` | Cuts `7.73 mm` into `8.0 mm` char crust (edge of sapwood reveal) |
| **Repeated Sword Slash vs Charred Oak Door (Hit 2)** | `WoodTimber` / `SwordGouge` | `220 J` | `85 x 5.5` | `14.05 mm` (cum.) | `+3.93 mm` | `10.64` | Exposes `15.45 mm` golden sapwood (`> 5x` brighter) -> triggers `DestructionSystem` split! |
| **Battleaxe Chop vs Oak Beam** | `WoodTimber` / `SwordGouge` | `360 J` | `60 x 8.0` | `11.19 mm` | `+3.13 mm` | `6.04` | Single blow exposes `12.3 mm` sapwood with prominent crushed wood lip |
| **Mace / Masonry Impact vs Limestone Wall** | `StoneMasonry` / `BluntImpact` | `450 J` | `48 x 48` | `0.38 mm` | `+0.03 mm` | `1.21` | Shallow spall (`0.42 mm` limewash chip), minimal brittle rim (`0.08`) |
| **Cannonball / Chisel Crater vs Masonry Wall** | `StoneMasonry` / `SwordGouge` | `2800 J` | `70 x 18` | `5.13 mm` | `+0.41 mm` | `3.27` | Punches past `2 mm` limewash into `2–12 mm` weathered mortar (`5.64 mm`) |
| **Blade / Claw Gouge vs Soft Biological Tissue** | `SoftTissue` / `SwordGouge` | `18 J` | `65 x 4.0` | `26.86 mm` | `+11.28 mm` | `12.05` | Deep soft-tissue channel with swollen displaced rim (`0.42` ratio) |

---

## Appendix I — Save-Game Serialization & Binary Wire Persistence Blueprint

Both `PersistentDeformPageCache` and `ObjectSurfaceDentField` were engineered for **zero-bloat binary save-game and network replication**:

```text
Compact Save-Game Binary Record Formats (Little-Endian, Zero Padding)
=============================================================================================================
1. World Ground Deformation Checkpoint (PersistentDeformPageCache):
   Header (16 B):  uint32 magic ('ODFC'), uint32 version (1), uint32 pageCount, uint32 reserved
   Per Stored Page (36 B + 8 * activeCells):
     uint64 packedKey          (PersistentTileKey::pack64(): cascadeIndex | worldTileY | worldTileX)
     uint64 occupancyMask[4]   (256-bit mask of non-empty cells in 16x16 tile)
     uint32 activeCellCount    (== sum of popcount(occupancyMask[0..3]), in 1..256)
     PackedDeformCell cells[activeCellCount]  (8 B/cell: 10 um plastic & rim, u8 compact, 100 um water/shear)

   Size Budget Example:
     100-metre muddy duel (48 modified Cascade-0 tiles, avg 48 active cells/tile):
     16 + 48 * (44 + 48 * 8) = 20,560 bytes (~20.1 KiB TOTAL for an entire 100 m trail at 1.5 cm pitch!)

2. Per-Object 3D Surface Damage Record (ObjectSurfaceDentField):
   Header (12 B):  uint64 objectGuid, uint16 stampCount (0..64), uint16 writeCursor (0..63)
   Payload:        SurfaceDentStamp stamps[stampCount]  (32 B/stamp -> max 2,048 B/object)

   Size Budget Example:
     50 battle-damaged shields, doors & pillars averaging 12 strikes each:
     50 * (12 + 12 * 32) = 19,800 bytes (~19.3 KiB TOTAL!)
=============================================================================================================
```

> **Restore Order Note:** When loading a save-game checkpoint, clear all GPU cascade textures, insert every deserialized `(packedKey, PersistentDeformPage)` directly into `PersistentDeformPageCache`, and call `NestedDeformationClipmapSystem::reset()` followed by a full-window restore pass (`1,024` tiles per cascade checked against `pageCache().contains(key)`) so tracks immediately under the player's spawn point materialize on Frame 0!

---

## Appendix J — Metal Terrain & 3D Mesh Shader Integration Snippets

### J.1 Reading `NestedDeformationClipmap` Inside OrraMetal's Terrain Vertex & Fragment Shaders

```metal
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.h"
using namespace engine::physics::deformation::multiscale;

// Helper sampling authoritative 3-cascade deformation + finite-difference perturbed terrain normal!
struct TerrainDeformShade {
    float  displacementCm;    // Vertical Z offset in cm (convert mm -> cm via * 0.1f)
    float3 normalOffset;      // Add to base terrain normal & renormalize
    float  squeezedWaterMm;   // Feeds wet roughness darkening & puddle specular!
    float  compaction01;      // Modulates snow sparkle / packed mud albedo!
};

inline TerrainDeformShade sampleTerrainDeformationAndNormal(
    float2 worldXYCm,
    constant NestedClipmapLookupUniforms& u,
    texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
    texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
    texture2d<float, access::read> state2, texture2d<float, access::read> aux2 ) {

    auto evalAt = [&]( float2 p ) -> NestedDeformSample {
        NestedDeformSample s = sampleSingleCascadeGpu( p, u.originCellX[0], u.originCellY[0], u.invPitchCm[0], 0u, state0, aux0 );
        if ( s.validWeight < 0.5f )
            s = sampleSingleCascadeGpu( p, u.originCellX[1], u.originCellY[1], u.invPitchCm[1], 1u, state1, aux1 );
        if ( s.validWeight < 0.5f )
            s = sampleSingleCascadeGpu( p, u.originCellX[2], u.originCellY[2], u.invPitchCm[2], 2u, state2, aux2 );
        return s;
    };

    const NestedDeformSample c = evalAt( worldXYCm );
    TerrainDeformShade out{};
    if ( c.validWeight < 0.5f )
        return out;

    // Match central-difference step to active cascade pitch (1.5 / 6.0 / 24.0 cm)
    const float epsCm = u.pitchCm[min( c.cascadeIndex, 2u )];
    const float hL = evalAt( worldXYCm - float2( epsCm, 0.f ) ).netDisplacementMm * 0.1f;
    const float hR = evalAt( worldXYCm + float2( epsCm, 0.f ) ).netDisplacementMm * 0.1f;
    const float hD = evalAt( worldXYCm - float2( 0.f, epsCm ) ).netDisplacementMm * 0.1f;
    const float hU = evalAt( worldXYCm + float2( 0.f, epsCm ) ).netDisplacementMm * 0.1f;

    out.displacementCm  = c.netDisplacementMm * 0.1f;
    out.normalOffset    = float3( -( hR - hL ) / ( 2.f * epsCm ), -( hU - hD ) / ( 2.f * epsCm ), 0.f );
    out.squeezedWaterMm = c.squeezedWaterMm;
    out.compaction01    = c.compaction01;
    return out;
}
```

### J.2 Live 3D Object Dent + `StratifiedInterior` Fragment Shader Coupling

```metal
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.h"
#include "Engine/Materials/Frontier/StratifiedInterior.h"
using namespace engine::physics::deformation::multiscale;
using namespace engine::materials::frontier;

// Inside 3D armor / shield / wooden door fragment shader:
inline void shadeDentedStratifiedSurface(
    float3 posLocalCm, float3 baseNormalLocal, float baseWeatheredMm,
    const device SurfaceDentStamp* objectStamps,
    constant SurfaceDentEvalParams& dentParams,
    constant StratifiedMaterialProfile& stratProf,
    float exposureTimeS, float rainFlux,
    thread float3& outNormalLocal,
    thread float3& outAlbedo,
    thread float&  outRoughness,
    thread float&  outMetallic ) {

    SurfaceDentQueryInput q{};
    q.posLocalCmAndBaseDepthMm = float4( posLocalCm, baseWeatheredMm );
    q.baseNormalLocalAndPad    = float4( baseNormalLocal, 0.f );

    const SurfaceDentEvalOutput dent = evaluateSurfaceDentField( q, objectStamps, dentParams );
    outNormalLocal = dent.perturbedNormalAndStratumMm.xyz;

    // Feed exposedStratumDepthMm directly into StratifiedInterior (reveals bright steel / heartwood!)
    const StratifiedInteriorEval si = evaluateStratifiedInterior(
        stratProf, posLocalCm * 10.f, dent.perturbedNormalAndStratumMm.w,
        exposureTimeS, rainFlux, 0.08f, 0.06f, 0.45f, 0.12f );

    outAlbedo    = si.albedoAndRoughness.xyz;
    outRoughness = si.albedoAndRoughness.w;
    outMetallic  = si.f0MetalSatStratum.y;
}
```

---

## Appendix K — Production Config Override Profiles & Weather Healing Mathematics

Every JSON configuration profile below strictly matches `schema_version = 1` and all validation ranges enforced by `NestedDeformationClipmapConfig::fromConfig()` and `SurfaceDentGougeConfig::fromConfig()`.

### K.1 Weather Healing & Track Lifetime Mathematics

Inside both `relaxPoroelasticStep` (`Deformation.metal` lines 341–351) and `nestedDeformRelaxKernel` (`NestedDeformationClipmap.metal` lines 349–359), environmental recovery operates every relaxation substep $\Delta t$:

1. **Kelvin-Voigt Viscoelastic Rebound:** $d_e(t) = d_{e,0}\,e^{-t / \tau_{\text{el}}}$. Half-life $t_{1/2,\text{el}} = \tau_{\text{el}}\ln 2$. At default $\tau_{\text{el}} = 0.25\text{ s}$, elastic turf deflection rebounds `50%` in `0.173 s` and `99%` in `1.15 s`.
2. **Sub-Zero Ice-Grain Snow Sintering ($T < 273.15\text{ K}$, $d_p > 0.05\text{ mm}$):**
   $$z(t) = 0.95 - (0.95 - z_0)\,e^{-\gamma_{\text{sinter}}\,t}$$
   Compaction climbs asymptotically toward `0.95`, raising effective footprint yield stress $\sigma_{y,\text{eff}} = \sigma_y(1 + 2.5 z)$ up to **`3.375x`** so frozen snow tracks turn crunchy and resist re-indentation!
3. **Rain Wash Slumping Erosion ($\gamma_{\text{wash}} = \text{rain\_wash\_rate\_per\_s} > 0$):**
   $$d_p(t) = d_{p,0}\,e^{-\gamma_{\text{wash}}\,t}, \qquad h_{\text{rim}}(t) = h_{\text{rim},0}\,e^{-\gamma_{\text{wash}}\,t}$$
   Track half-life is $t_{1/2,\text{rain}} = \ln 2 / \gamma_{\text{wash}}$, and a `25 mm` boot print heals below `page_nonempty_threshold_mm = 0.02 mm` (reclaiming its sparse page cache slot to `0 B`!) at $t_{\text{erase}} = \ln(25 / 0.02) / \gamma_{\text{wash}} = 7.131 / \gamma_{\text{wash}}$.
4. **Active Snowfall / Drift Infill ($r_{\text{snow}} = \text{snow\_fill\_mm\_per\_s} > 0$):**
   $$d_p(t) = \max(0,\; d_{p,0} - r_{\text{snow}}\,t), \qquad h_{\text{rim}}(t) = \max(0,\; h_{\text{rim},0} - 0.5\,r_{\text{snow}}\,t)$$
   A `30 mm` boot track disappears linearly in $t_{\text{fill}} = 30 / r_{\text{snow}}$ seconds (e.g., `167 s` at `0.18 mm/s` heavy blizzard snowfall), while displaced side berms soften at half speed (`0.5x`) for realistic wind-rounded snowdrifts!

| Weather Regime | `ambient_temp_k` | `rain_wash_rate_per_s` | `snow_fill_mm_per_s` | `snow_sinter_rate_per_s` | Time for `25 mm` Track to Heal to `< 0.02 mm` |
|---|---|---|---|---|---|
| **Dry Calm Yard (Default)** | `285.15 K` (`12 °C`) | `0.00` | `0.00` | `0.45` (inactive: $T \ge 273.15$) | $\infty$ (Permanent until evicted by LRU cap) |
| **Light Steady Drizzle** | `283.15 K` (`10 °C`) | `0.015` | `0.00` | `0.45` (inactive) | `~475 s` (`7.9 min`; half-life `46 s`) |
| **Torrential Downpour** | `284.15 K` (`11 °C`) | `0.060` | `0.00` | `0.45` (inactive) | `~119 s` (`2.0 min`; half-life `11.6 s`) |
| **Sub-Zero Clear Frost** | `265.15 K` (`-8 °C`) | `0.00` | `0.00` | `0.65` (**active**) | $\infty$ (Hardens to `3.375x` yield strength in `~5 s`!) |
| **Heavy Blizzard Snowfall** | `266.15 K` (`-7 °C`) | `0.00` | `0.18` | `0.50` (**active**) | `139 s` (`2.3 min` linear infill) |

### K.2 Ready-to-Use Validated JSON Override Presets

#### Preset 1 — Blizzard Freezing Snow Yard (`nested_deformation_clipmap_config.json`)
```json
{
  "schema_version": 1,
  "cascade_pitches_cm": [1.5, 6.0, 24.0],
  "dt_s": 0.033333335,
  "elastic_relax_tau_s": 0.20,
  "pore_diffusivity_m2_s": 0.02,
  "vertical_drain_rate_per_s": 1.2,
  "storage_mm_per_kpa": 0.02,
  "snow_sinter_rate_per_s": 0.65,
  "rain_wash_rate_per_s": 0.0,
  "snow_fill_mm_per_s": 0.18,
  "ambient_temp_k": 265.15,
  "relax_substeps": 3,
  "use_active_tiles": true,
  "max_persistent_pages": 4096,
  "page_nonempty_threshold_mm": 0.02,
  "cascade_blend_tiles": 1.0
}
```

#### Preset 2 — Heavy Rainstorm Mud Arena (`nested_deformation_clipmap_config.json`)
```json
{
  "schema_version": 1,
  "cascade_pitches_cm": [1.5, 6.0, 24.0],
  "dt_s": 0.033333335,
  "elastic_relax_tau_s": 0.30,
  "pore_diffusivity_m2_s": 0.06,
  "vertical_drain_rate_per_s": 2.4,
  "storage_mm_per_kpa": 0.07,
  "snow_sinter_rate_per_s": 0.45,
  "rain_wash_rate_per_s": 0.06,
  "snow_fill_mm_per_s": 0.0,
  "ambient_temp_k": 284.15,
  "relax_substeps": 3,
  "use_active_tiles": true,
  "max_persistent_pages": 4096,
  "page_nonempty_threshold_mm": 0.02,
  "cascade_blend_tiles": 1.0
}
```

#### Preset 3 — Wide Cavalry / Vehicle Battlefield (`nested_deformation_clipmap_config.json`)
```json
{
  "schema_version": 1,
  "cascade_pitches_cm": [3.0, 12.0, 48.0],
  "dt_s": 0.033333335,
  "elastic_relax_tau_s": 0.25,
  "pore_diffusivity_m2_s": 0.04,
  "vertical_drain_rate_per_s": 1.8,
  "storage_mm_per_kpa": 0.045,
  "snow_sinter_rate_per_s": 0.45,
  "rain_wash_rate_per_s": 0.0,
  "snow_fill_mm_per_s": 0.0,
  "ambient_temp_k": 285.15,
  "relax_substeps": 3,
  "use_active_tiles": true,
  "max_persistent_pages": 8192,
  "page_nonempty_threshold_mm": 0.05,
  "cascade_blend_tiles": 1.0
}
```
*(Extends Cascade 0 -> `15.36 m`, Cascade 1 -> `61.44 m`, Cascade 2 -> **`245.76 m`** at identical `16.0 MiB` GPU VRAM!)*

#### Preset 4 — Siege Armor & Destructible Masonry (`surface_dent_gouge_config.json`)
```json
{
  "schema_version": 1,
  "max_stamps_per_object": 64,
  "max_tracked_objects": 1024,
  "default_rim_width_scale": 0.65,
  "max_dent_depth_mm": 150.0,
  "max_stress_concentration_kt": 32.0,
  "steel_rim_ratio": 0.58,
  "timber_rim_ratio": 0.30,
  "stone_rim_ratio": 0.08,
  "tissue_rim_ratio": 0.42,
  "steel_hardness_mpa": 1800.0,
  "timber_hardness_mpa": 65.0,
  "stone_hardness_mpa": 420.0,
  "tissue_hardness_mpa": 2.5,
  "plastic_strain_depth_ref_mm": 8.0,
  "cpu_parallel_chunk": 128
}
```
*(1,024 tracked 3D objects x 64 stamps x 32 B = `2.00 MiB` worst-case pool footprint.)*

---

## Appendix L — Live Telemetry Profiling & Sparse Cache Scaling

### L.1 Sparse Persistent Page Cache Memory Growth Over Exploration Distance

Because untouched tiles consume **literally `0 bytes`** (`emptyTilesSkipped`), CPU RAM growth scales strictly with the **linear trail length** rather than the quadratic area of the explored world!

```mermaid
xychart-beta
    title "Sparse PersistentDeformPageCache RAM (KiB) vs Dense 1.5 cm Heightmap Across Walk Distance"
    x-axis ["10 m Walk", "100 m Walk", "500 m Walk", "1000 m Walk", "2000 m Walk"]
    y-axis "CPU Cache Memory (KiB)" 0 --> 2200
    bar [4, 24, 118, 236, 472]
```

*(For a continuous `2,000 m` muddy trail at `1.5 cm` pitch, storing ~`1,050` sparse `16 x 16` pages averaging `52` active cells each consumes only `~472 KiB` (`0.46 MiB`) — whereas a dense `2000 m x 2000 m` grid at `1.5 cm` would require `133,333^2 x 8 B` = **`142.2 GiB`**, a `>300,000x` memory compression ratio!)*

### L.2 Per-Frame Zero-Allocation Telemetry Inspector

Attach this lightweight probe to your engine debug overlay to detect tile-wake leaks, unexpected LRU thrashing, or stamp pool saturation before shipping:

```cpp
struct MultiScaleDeformTelemetry {
    uint32_t activeRelaxTilesC0  = 0u; // Healthy idle: 0; walking: 4..36; warning if > 256 while dry!
    uint32_t storedSparsePages   = 0u; // Monotonic up to cfg.maxPersistentPages (4096)
    size_t   sparseCacheBytes    = 0u; // Typically < 512 KiB even after 2 km of combat tracks
    uint64_t emptyTilesSkipped   = 0ull;
    double   restoreHitRatio     = 0.0;
    size_t   residentGpuVramMiB  = 16u;
    uint32_t peakObjectStamps    = 0u; // Approaches 64 -> ring-overwrites oldest dents
};

inline MultiScaleDeformTelemetry collectMultiScaleTelemetry(
    const NestedDeformationClipmapSystem& clipmap,
    const NestedDeformIndirectArgs& lastC0Indirect,
    std::span<const ObjectSurfaceDentField> trackedObjects ) noexcept {

    const PersistentCacheStats cs = clipmap.pageCache().stats();
    MultiScaleDeformTelemetry t{};
    t.activeRelaxTilesC0 = lastC0Indirect.activeTileCount;
    t.storedSparsePages  = cs.storedPages;
    t.sparseCacheBytes   = cs.totalStoredBytes;
    t.emptyTilesSkipped  = cs.emptyTilesSkipped;
    const uint64_t totalRestores = cs.restoreHits + cs.restoreMisses;
    t.restoreHitRatio = ( totalRestores > 0ull ) ? ( double( cs.restoreHits ) / double( totalRestores ) ) : 0.0;
    t.residentGpuVramMiB = NestedDeformationClipmapSystem::residentVramBytes() / ( 1024u * 1024u );
    for ( const auto& obj : trackedObjects )
        t.peakObjectStamps = std::max( t.peakObjectStamps, obj.stampCount() );
    return t;
}
```

**Production Health Thresholds:**
- **`activeRelaxTilesC0 > 128` during dry calm weather (`rain_wash == 0`, `snow_fill == 0`):** Indicates either an active multi-entity stampede OR a host bug re-marking sleeping tiles every frame.
- **`storedSparsePages == cfg.maxPersistentPages` (`4,096`):** LRU eviction is now active; raise `max_persistent_pages` (up to `131,072`) or raise `page_nonempty_threshold_mm` slightly (`0.05 mm`) for ultra-long open-world sessions.
- **`peakObjectStamps == 64`:** Ring-buffer overwrite (`writeCursor_ % 64`) is recycling the oldest stamps cleanly with zero heap allocation.

---

## Appendix M — Migrating From Legacy `DeformationField` (`10 cm`) to `NestedDeformationClipmap` (`1.5 / 6.0 / 24.0 cm`)

When upgrading an existing level, arena, or gameplay system from the single-cascade `DeformationField` (`Engine/Physics/Deformation/DeformationField.hpp`) to the authoritative 3-cascade `NestedDeformationClipmap` (`Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.{h,hpp,metal}`), use the exact API & behavioral mapping below:

### M.1 Direct API & Kernel Migration Map

| Legacy `DeformationField` (`10 cm` Single Grid) | Authoritative `NestedDeformationClipmap` (`1.5 / 6.0 / 24.0 cm`) | Behavioral Delta to Account For |
|---|---|---|
| `DeformationFieldConfig::fromConfig()` (`deformation_field_config.json`) | `NestedDeformationClipmapConfig::loadDefaultConfig(registry)` | Adds `cascade_pitches_cm[3]`, `max_persistent_pages`, `page_nonempty_threshold_mm`, `cascade_blend_tiles` |
| `DeformationParams` (`96 B`) + `prepareDeformationParams()` | `NestedCascadeParams` (`112 B`) + `sys.makeCascadeParams(c, stampCount)` | Origins MUST be tile-aligned (`originTile * 16`) via `updateAnchor()`; `pitchM >= 0.005 m` |
| `stampFromFootstep()` (`ShapeCapsule`, `halfL >= 8 cm`, `halfW >= 6 cm`) | `NestedDeformationClipmapSystem::makeBootSoleStamp()` (`NestedShapeBootSole`, `halfL >= 2 cm`, `halfW >= 1 cm`) | Adds anatomical heel/arch/forefoot/toe pressure pads + `3.2 cm` tread lug modulation (`treadLugAmp`) |
| `stampFromRigid()` (`ShapeEllipse`, `halfL/W >= 8 cm`) | `NestedDeformStamp` (`NestedShapeEllipse` / `NestedShapeCapsule` / `NestedShapeBladeGouge`) | Allows fine `1–3 cm` weapon/blade furrows; `aux.z/w` shear clamped to `[-12.7, +12.7]` mm |
| `scrollDeformationOrigin` (zero-clears border, permanently erases tracks) | `sys.updateAnchor()` + `nestedDeformEvictTilesKernel` + `pageCache().storeTile()` + `nestedDeformRestoreTilesKernel` | Preserves modified tiles losslessly (`0.0269 mm` err) across `100 m+` round-trips at `0 B` per empty tile |
| `stampDeformation` / `deformationBuildIndirect` / `relaxPoroelasticStep` | `nestedDeformStampKernel` / `nestedDeformBuildIndirectKernel` / `nestedDeformRelaxKernel` | Shares ONE `4.0 MiB` scratch pair across all 3 cascades (`16.0 MiB` total); wakes 4 cardinal neighbors (not diagonals) |
| Direct single-texture toroidal read | `sampleNestedDeformationBatchKernel` / `sampleSingleCascadeGpu()` + `NestedClipmapLookupUniforms` (`64 B`) | Automatically selects finest valid cascade (`0 -> 1 -> 2`) and returns `NestedDeformSample` (`32 B`) |

### M.2 Pre-Ship Migration Verification Checklist

1. **Multi-Cascade Stamp Fan-Out:** Submit every persistent footstep, wheel track, or blast crater to **all cascades whose window covers the stamp** (e.g., Cascade `0`, `1`, and `2` for hero footsteps) so Cascade `1` and `2` never appear blank when the player backs past `3.84 m` from the footprint!
2. **Even Ping-Pong Wave Discipline:** Because `NestedDeformationClipmap` shares one `4.0 MiB` scratch pair across all 3 cascades, run an even number of relaxation passes per cascade (or explicitly swap texture handles and ensure `stateTex[c]` holds the latest frame before encoding the next cascade).
3. **Host-Side Active-Mask Re-Wake After Restore (Weather Active Only):** Because `nestedDeformRestoreTilesKernel` does not read `DeformTileTransferDesc::flags` bit 0, whenever `rain_wash_rate_per_s > 0` or `snow_fill_mm_per_s > 0`, mark restored non-empty physical tile bits into `activeTileMask` so returning tracks immediately resume weather healing.
4. **Confirm Lockstep & Zero Regressions:** Run `VolumetricTerrainDeformationTest.mm` Suites 0–5 and confirm `maxRestoreErrMm < 0.05 mm`, `Visual <-> Physics/IK lockstep < 0.10 mm`, and `>= 10.0x` VRAM reduction vs UE 5.9.

### M.3 Multi-Cascade Stamp Fan-Out & Even-Wave Shared-Scratch Encoding Helper

```objc
// Encode one full frame of stamping + even-wave sparse poroelastic relaxation across all 3 cascades,
// safely reusing ONE 4.0 MiB shared ping-pong scratch pair across Cascade 0 -> 1 -> 2 (16.0 MiB total VRAM!).
void encodeAllCascadesFrame(
    id<MTLCommandBuffer> cb,
    id<MTLComputePipelineState> psoStamp,
    id<MTLComputePipelineState> psoIndirect,
    id<MTLComputePipelineState> psoRelax,
    const NestedDeformationClipmapSystem& sys,
    const std::array<id<MTLTexture>, kNestedCascadeCount>& stateTex,
    const std::array<id<MTLTexture>, kNestedCascadeCount>& auxTex,
    id<MTLTexture> sharedScratchState, id<MTLTexture> sharedScratchAux,
    id<MTLBuffer> bufStamps, uint32_t stampCount,
    const std::array<id<MTLBuffer>, kNestedCascadeCount>& bufActiveA,
    const std::array<id<MTLBuffer>, kNestedCascadeCount>& bufSyncA,
    const std::array<id<MTLBuffer>, kNestedCascadeCount>& bufActiveB,
    const std::array<id<MTLBuffer>, kNestedCascadeCount>& bufSyncB,
    id<MTLBuffer> bufTileList, id<MTLBuffer> bufIndirect,
    uint32_t evenWavePairs = 1u ) { // Each pair = 2 waves -> authoritative result lands back in stateTex[c]/auxTex[c]!

    id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
    const MTLSize tileGrid = MTLSizeMake( kNestedTilesPerAxis, kNestedTilesPerAxis, 1 );
    const MTLSize tileTg   = MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 );
    const uint32_t totalWaves = std::max( 1u, evenWavePairs ) * 2u;

    for ( uint32_t c = 0u; c < kNestedCascadeCount; ++c ) {
        const NestedCascadeParams p = sys.makeCascadeParams( c, stampCount );

        // 1. Fan-out stamps into cascade c (TG SRAM AABB culling skips untouched tiles at 0 texture cost)
        if ( stampCount > 0u ) {
            [enc setComputePipelineState:psoStamp];
            [enc setTexture:stateTex[c] atIndex:0];
            [enc setTexture:auxTex[c]   atIndex:1];
            [enc setBytes:&p length:sizeof( p ) atIndex:0];
            [enc setBuffer:bufStamps     offset:0 atIndex:1];
            [enc setBuffer:bufActiveA[c] offset:0 atIndex:2];
            [enc setBuffer:bufSyncA[c]   offset:0 atIndex:3];
            [enc dispatchThreadgroups:tileGrid threadsPerThreadgroup:tileTg];
        }

        // 2. Even number of indirect sparse relaxation waves reusing sharedScratchState/sharedScratchAux
        for ( uint32_t w = 0u; w < totalWaves; ++w ) {
            const bool odd = ( w & 1u ) != 0u;
            id<MTLBuffer>  aIn   = odd ? bufActiveB[c] : bufActiveA[c];
            id<MTLBuffer>  sIn   = odd ? bufSyncB[c]   : bufSyncA[c];
            id<MTLBuffer>  aNext = odd ? bufActiveA[c] : bufActiveB[c];
            id<MTLBuffer>  sNext = odd ? bufSyncA[c]   : bufSyncB[c];
            id<MTLTexture> stIn  = odd ? sharedScratchState : stateTex[c];
            id<MTLTexture> axIn  = odd ? sharedScratchAux   : auxTex[c];
            id<MTLTexture> stOut = odd ? stateTex[c] : sharedScratchState;
            id<MTLTexture> axOut = odd ? auxTex[c]   : sharedScratchAux;

            [enc setComputePipelineState:psoIndirect];
            [enc setBuffer:aIn         offset:0 atIndex:0];
            [enc setBuffer:sIn         offset:0 atIndex:1];
            [enc setBuffer:aNext       offset:0 atIndex:2];
            [enc setBuffer:sNext       offset:0 atIndex:3];
            [enc setBuffer:bufTileList offset:0 atIndex:4];
            [enc setBuffer:bufIndirect offset:0 atIndex:5];
            [enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

            [enc setComputePipelineState:psoRelax];
            [enc setTexture:stIn  atIndex:0];
            [enc setTexture:axIn  atIndex:1];
            [enc setTexture:stOut atIndex:2];
            [enc setTexture:axOut atIndex:3];
            [enc setBytes:&p length:sizeof( p ) atIndex:0];
            [enc setBuffer:bufTileList offset:0 atIndex:1];
            [enc setBuffer:aNext       offset:0 atIndex:2];
            [enc setBuffer:sNext       offset:0 atIndex:3];
            [enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
                                   indirectBufferOffset:0
                                  threadsPerThreadgroup:tileTg];
        }
    }
    [enc endEncoding];
}
```
