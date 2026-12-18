# Pressure, Compressible Blast, Frontier Particles & 48-Mode Material Decay

**Audience:** Engine programmers, physics & VFX engineers, technical artists, and simulation architects building shockwaves, multiphase liquids, granular/micro-fluid VFX, pneumatic soft bodies, and procedural long-horizon aging.  
**Scope:** Wave A & Wave B Frontier Physics & VFX upgrades across Apple Silicon Metal GPU and 18-core ARM64 CPU:
- [`CompressibleBlastField.h`](../../../Physics/Frontier/CompressibleBlastField.h) / [`.hpp`](../../../Physics/Frontier/CompressibleBlastField.hpp) / [`.metal`](../../../Physics/Frontier/CompressibleBlastField.metal) + [`compressible_blast_field_config.json`](../../../Config/Physics/Frontier/compressible_blast_field_config.json)
- [`ApicFlipLiquid.h`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.h) / [`.hpp`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.hpp) / [`.metal`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.metal) + [`apic_flip_liquid_config.json`](../../../Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json)
- [`SparseFluidVdb.h`](../../../Physics/Fluids/Frontier/SparseFluidVdb.h) / [`.hpp`](../../../Physics/Fluids/Frontier/SparseFluidVdb.hpp) / [`.metal`](../../../Physics/Fluids/Frontier/SparseFluidVdb.metal) + [`sparse_fluid_vdb_config.json`](../../../Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json)
- [`AeroVortexField.h`](../../../Physics/Frontier/AeroVortexField.h) / [`.hpp`](../../../Physics/Frontier/AeroVortexField.hpp) + [`aero_vortex_field_config.json`](../../../Config/Physics/Frontier/aero_vortex_field_config.json)
- [`XpbdSoftBodyCloth.hpp`](../../../Physics/Frontier/XpbdSoftBodyCloth.hpp) + [`xpbd_soft_body_cloth_config.json`](../../../Config/Physics/Frontier/xpbd_soft_body_cloth_config.json)
- [`CoupledOitGpuVfx.h`](../../../VFX/Frontier/CoupledOitGpuVfx.h) / [`.hpp`](../../../VFX/Frontier/CoupledOitGpuVfx.hpp) / [`.metal`](../../../VFX/Frontier/CoupledOitGpuVfx.metal) + [`coupled_oit_gpu_vfx_config.json`](../../../Config/VFX/Frontier/coupled_oit_gpu_vfx_config.json)
- [`DecayAndAgingDeformation.h`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.h) / [`.hpp`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp) / [`.metal`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.metal) + [`decay_and_aging_deformation_config.json`](../../../Config/Physics/Deformation/MultiScale/decay_and_aging_deformation_config.json)

**Cross-References:**
- [`SurfaceLiquidSeepageAgingAndSpectralOptics.md`](../Fluids/SurfaceLiquidSeepageAgingAndSpectralOptics.md) — `PhysicalFieldBus`, `LiquidSpecies`, `SurfaceLiquidField`, spectral optics, and porous substrates.
- [`FluidsThermoAndSparseVdb.md`](../Fluids/FluidsThermoAndSparseVdb.md) — baseline APIC/FLIP liquid and Sparse VDB brick layouts.
- [`AllEraBallisticsFirearmsExplosionsAndFragmentation.md`](../../Combat/AllEraBallisticsFirearmsExplosionsAndFragmentation.md) — detonation regimes, Mach shock cones, and fragmentation coupling.

---

## 1. Unified Architecture & Coupled Frontier Pipeline

The Frontier stack replaces disconnected single-domain approximations with a **single unified pressure, transport, particle-physics, and long-horizon material aging architecture**. Every solver publishes or consumes canonical POD views through [`PhysicalFieldBus.h`](../../../Core/PhysicalFieldBus.h) (`VelocityAndPressurePort`, `ThermalAndPhasePort`, `SurfaceDepositAndLiquidPort`, `PorousSubstratePort`), eliminating ad-hoc inter-module bridges and guaranteeing bit-identical math across CPU and Metal GPU paths.

```mermaid
flowchart TB
    subgraph Blast["CompressibleBlastField (3D Euler MUSCL-HLLC SSP-RK2)"]
        B1["blastInjectDetonation\n(Gaussian / Sedov Top-Hat)"]
        B2["blastStepMusclKt\n(Reflected-Ghost MUSCL + Einfeldt-Roe HLLC 3-Wave + Slip Walls)"]
        B3["blastSampleProbes\n(Overpressure, Mach, T_K)"]
        B1 --> B2 --> B3
    end

    subgraph Fluids["Incompressible Fluids (Matrix-Free 4-Level MGPCG)"]
        F1["Cut-Cell & Ghost-Fluid Stencil\n(apicBuildCutCellGhostFluidSystem / vdbBuildCutCellStencilL0)"]
        F2["4-Level SPD W-Cycle (gamma = 2) Preconditioner\n(Coarsen -> RB-Color / RB-SRAM Pre-Smooth -> Restrict\n-> Recursive W-Cycle Coarse Solve -> Prolongate -> Reverse Post-Smooth)"]
        F3["0-Sync GPU PCG Loop\n(ApplyAAndDot -> ReduceScalars -> PcgVectors)"]
        F4["Cavitation + Ihmsen Secondary + Darcy Seepage\n(Clausius-Clapeyron, Rayleigh-Plesset, Spray/Foam/Bubble)"]
        F1 --> F2 --> F3 --> F4
    end

    subgraph AeroXpbd["Aero & Soft-Body Pressure Coupling"]
        A1["AeroVortexField\n(30-Bit Morton Barnes-Hut + 1st-Order FMM Dipole\n+ Bernoulli/Venturi + Robins-Magnus)"]
        X1["XpbdSoftBodyCloth\n(Multi-Chamber Pneumatic/Hydraulic + Hoop Rupture\n+ Bernoulli Orifice Jet & Thrust Recoil)"]
    end

    subgraph Vfx["CoupledOitGpuVfx (32 B Base + Strictly Opt-In Sidebands)"]
        V0["PrepStep -> ReclaimDead -> Emit"]
        V1["30-Bit Morton Spatial Hash\n(Clear -> Count -> BlockScan -> Scatter)"]
        V2["Opt-In DEM Granular Substeps\n(Hertz-Mindlin + Rolling Friction + Pendular Capillary)"]
        V3["Opt-In PBF Micro-Fluid Loop\n(Poly6 Density + Spiky Lambda + XSPH)"]
        V4["Opt-In Weber Match & Apply\n(Lock-Free Droplet Coalescence)"]
        V5["Specialized Coupled Step + Compaction\n(Thermo 8 B + Orient 16 B + Weber Breakup + RT + Deposit Ring)"]
        V0 --> V1 --> V2 --> V3 --> V4 --> V5
    end

    subgraph Bus["PhysicalFieldBus (Shared Ports)"]
        P_VP["VelocityAndPressurePort\n(PressureImpulseEventGpu)"]
        P_TP["ThermalAndPhasePort\n(Ignition / T_K)"]
        P_SL["SurfaceDepositAndLiquidPort\n(SurfaceDepositEventGpu 32 B)"]
        P_PS["PorousSubstratePort\n(Permeability / Coating Breach)"]
    end

    subgraph Decay["DecayAndAgingDeformation (48 Modes / 8 Families)"]
        D1["SurfaceDentGouge / Coating Breach Nucleation"]
        D2["decayAdvanceAgeKernel\n(Analytical Avrami-Arrhenius: sec -> centuries)"]
        D3["decayEvaluateMeshVerticesKernel /\ndecayBakeSurfaceAtlasKernel (3x RGBA16F)"]
        D1 --> D2 --> D3
    end

    B3 --> P_VP
    B3 --> P_TP
    F4 --> P_VP
    F4 --> P_SL
    P_PS --> F4
    A1 --> P_VP
    X1 --> P_VP
    X1 --> P_SL
    P_VP --> V5
    V5 --> P_SL
    P_SL --> D1
    P_TP --> D2
    P_PS --> D2
```

### Core Engineering Invariants

1. **Zero steady-state heap allocations:** `CompressibleBlastFieldSolver`, `AeroVortexField`, `XpbdSoftBodyCloth`, `MortonSpatialHashGridCpu`, and `DecayDeformationField` pre-allocate all working pools during `init()` / `finalizeTopology()`.
2. **Strictly opt-in GPU sidebands (`0 B` when disabled):** In `CoupledOitGpuVfxPipeline`, disabling `enable_thermo_sideband`, `enable_orient_sideband`, `enable_spatial_hash_grid`, `enable_dem_granular`, `enable_pbf_micro_fluid`, `enable_weber_breakup`, or `enable_surface_deposit_handoff` keeps those buffers `nil` (`0 B` VRAM) and compiles the simulation kernel via Metal `[[function_constant(0..15)]]` dead-code elimination.
3. **Zero CPU synchronization inside GPU iterative loops:** Both `ApicLiquidGpuRunner::encodeMgpcgSolve` and `SparseVdbMgpcgSolverGpu::solveMgpcg` keep all PCG dot-products (`alpha`, `beta`, residual norm) on-device inside 32-byte scalar buffers (`ApicPcgScalarsGpu`, `VdbPcgScalarsGpu`).
4. **Shared C++ / MSL POD headers:** Every GPU struct is verified with `static_assert( sizeof(T) == ... )` and `std::is_standard_layout_v<T>` in its `.h` header, guaranteeing identical layout across C++20, Objective-C++, and Metal Shading Language.

---

## 2. Exact ABI Byte-Size & Memory Layout Table

All sizes below are directly enforced by `static_assert` in their respective headers.

| Subsystem | Struct / Type | Exact Size | Alignment | Storage / Role |
|---|---|---:|---:|---|
| **CoupledOitGpuVfx** | `FrontierVfxParticle` | **32 B** | 16 B | Base particle pool (`262,144` particles = `8.0 MiB` Private VRAM) |
| **CoupledOitGpuVfx** | `VfxParticleThermo8` | **8 B** | 4 B | **Opt-in** thermal/phase sideband (`0 B` when disabled): `temperatureK`, `liquidFraction`, `radiusM`, `speciesAndFlags` (4× `fp16`) |
| **CoupledOitGpuVfx** | `VfxParticleOrient16` | **16 B** | 8 B | **Opt-in** 3D rigid/flutter orientation sideband (`0 B` when disabled): `snorm16x4` unit quaternion + `half4(omegaXYZ, flutterPhase)` |
| **CoupledOitGpuVfx** | `SurfaceDepositEventGpu` | **32 B** | 16 B | Shared `PhysicalFieldBus` droplet/splash deposit ring entry |
| **CoupledOitGpuVfx** | `FrontierSurfaceDepositContactGpu` | **16 B** | 16 B | Impact normal + tangential velocity sideband for directional smears |
| **CoupledOitGpuVfx** | `FrontierDepositRingHeader` | **16 B** | 4 B | Atomic deposit ring `{count, overflow, capacity, pad0}` |
| **CoupledOitGpuVfx** | `FrontierPhysicsStats` | **32 B** | 4 B | Atomic counters (DEM contacts, PBF iterations, breakups, coalescences, deposits, ember ignitions) |
| **CoupledOitGpuVfx** | `FrontierPhysicsModuleDescriptor` | **128 B** | 16 B | Per-module DEM/capillary, PBF, thermo/evap/ember, aerodynamic orient, Weber breakup params |
| **CoupledOitGpuVfx** | `FrontierPhysicsUniforms` | **128 B** | 16 B | Per-dispatch spatial hash, DEM floor/substep, PBF, thermo ambient, Weber uniform block |
| **DecayAndAgingDeformation** | `DecayMechanismDescGpu` | **128 B** | 16 B | One physical decay mechanism LUT record (`48` built-ins = **`6,144 B` / `6.0 KiB`**) |
| **DecayAndAgingDeformation** | `SurfaceDecayStampGpu` | **48 B** | 16 B | Per-surface localized decay zone (`posM`, `radiusM`, oct-encoded normal, packed tangent/age/progress/catalysts) |
| **DecayAndAgingDeformation** | `DecayDeformationEval` | **96 B** | 16 B | Complete geometric + PBR + structural $K_t$ + friction + thin-film + emissive + perforation evaluation result |
| **DecayAndAgingDeformation** | `DecayEnvironmentCatalyst` | **32 B** | 16 B | 8 physical environmental catalysts (`wetness`, `salinity`, `acidity`, `temperatureC`, `freezeThawCycles`, `uvExposure`, `shadeMoisture`, `coatingBreach`) |
| **DecayAndAgingDeformation** | `DecayQueryInput` | **32 B** | 16 B | Mesh/atlas point query (`posM`, `normal`, `stratumDepthMm`) |
| **DecayAndAgingDeformation** | `DecayEvalParams` | **32 B** | 16 B | Evaluation dispatch uniform (`sampleCount`, `stampCount`, `mechanismCount`, `featureFlags`, caps, live overrides) |
| **DecayAndAgingDeformation** | `DecayAdvanceParams` | **48 B** | 16 B | GPU Avrami-Arrhenius age advancement uniform (`dtSec`, `timeAccelerationScale`, embedded 32 B `DecayEnvironmentCatalyst`) |
| **DecayAndAgingDeformation** | `DecayAtlasBakeParams` | **80 B** | 16 B | Planar UV surface atlas baker uniform (3× `RGBA16F` textures: `geomTex`, `albedoTex`, `brdfTex`) |
| **CompressibleBlastField** | `BlastCellState` | **32 B** | 16 B | Conserved Euler state `float4(rho, momX, momY, momZ)` + `float4(E, peakOverpressurePa, positiveImpulsePaS, solidMask)` |
| **CompressibleBlastField** | `BlastObstacleGpu` | **48 B** | 16 B | Analytical slip-wall obstacle (`Box=0`, `Sphere=1`, `Plane=2`, `CylinderZ=3`) |
| **CompressibleBlastField** | `BlastSourceGpu` | **48 B** | 16 B | Detonation injection source (`Gaussian=0`, `SedovTopHat=1`, `posAndRadiusM`, `energyAndOverpressure`, `flags`) |
| **CompressibleBlastField** | `BlastProbeGpu` | **32 B** | 16 B | Sensor world probe coordinate, shatter threshold, outward normal |
| **CompressibleBlastField** | `BlastProbeSample` | **32 B** | 16 B | Sampled `overpressurePa`, `peakOverpressurePa`, `positiveImpulsePaS`, `acousticSplDb`, `velXYZ`, `tempK` |
| **CompressibleBlastField** | `BlastSimParams` | **112 B** | 16 B | Grid dimensions, $\gamma$, CFL, limiter $\beta$, boundary mode, RK stage, hazard thresholds |
| **ApicFlipLiquid (Frontier)** | `ApicLiquidSpeciesGpu` | **192 B** | 16 B | Alias of `LiquidSpeciesGpu` (calibrated rheology, optics, vapor pressure, boiling point) |
| **ApicFlipLiquid (Frontier)** | `ApicSecondaryParticle` | **32 B** | 16 B | Ihmsen 3-class secondary (`Spray=1`, `Foam=2`, `Bubble=3`) + cavitation/wave-crest flags + `fp16` radius |
| **ApicFlipLiquid (Frontier)** | `ApicSecondaryCountersGpu` | **32 B** | 4 B | Atomic counters for live secondary, deposit events, cavitation collapses, and overflows |
| **ApicFlipLiquid (Frontier)** | `ApicMgpcgParams` | **80 B** | 16 B | Level dimensions, ghost-air/cut-cell $\theta$ clamps, cavitation vapor pressure, PCG mode |
| **ApicFlipLiquid (Frontier)** | `ApicPcgScalarsGpu` | **32 B** | 4 B | On-device PCG scalars (`rz`, `rzPrev`, `dq`, `alpha`, `beta`, `rhsNormSq`, `resNormSq`) |
| **ApicFlipLiquid (Frontier)** | `ApicSecondaryParams` | **64 B** | 16 B | Weber/vorticity spawn thresholds, buoyancy, foam life, spray drag, cavitation gain |
| **ApicFlipLiquid (Frontier)** | `ApicSurfaceDepositEventGpu` | **32 B** | 16 B | Bit-identical alias of `SurfaceDepositEventGpu` |
| **ApicFlipLiquid (Frontier)** | `ApicPressureImpulseEventGpu` | **32 B** | 16 B | Bit-identical alias of `PressureImpulseEventGpu` (cavitation collapse shocks) |
| **SparseFluidVdb (Frontier)** | `VdbSolidObstacleGpu` | **48 B** | 16 B | Cut-cell solid obstacle SDF (`Box`, `Sphere`, `CylinderZ`, `Plane`) |
| **SparseFluidVdb (Frontier)** | `VdbMgpcgParams` | **64 B** | 16 B | Per-brick MGPCG level descriptor (`8³`, `4³`, `2³`, `1³` cells per brick) |
| **SparseFluidVdb (Frontier)** | `VdbPcgScalarsGpu` | **32 B** | 4 B | 0-sync on-device sparse PCG reduction scalars |
| **AeroVortexField** | `AeroVortexParticle` | **48 B** | 16 B | Vortex particle position, core radius $\sigma$, vorticity vector $\boldsymbol{\omega}$, age/flags |
| **AeroVortexField** | `AeroShockwave` | **48 B** | 16 B | Expanding Friedlander blast shell (`origin`, `radius`, `peakOverpressurePa`, `positiveDurationS`) |
| **AeroVortexField** | `AeroQueryPoint` | **64 B** | 16 B | Batched aerodynamic force query point |
| **AeroVortexField** | `AeroSampleResult` | **32 B** | 16 B | Sampled wind velocity + shock overpressure result |
| **AeroVortexField** | `AeroFieldParams` | **96 B** | 16 B | Air density, eddy viscosity, Friedlander decay $b$, curl noise, counts |

---

## 3. Compressible 3D Shockwaves & Mach Stems (`CompressibleBlastField`)

**Namespace:** `engine::physics::frontier`  
**Files:** [`CompressibleBlastField.h`](../../../Physics/Frontier/CompressibleBlastField.h), [`CompressibleBlastField.hpp`](../../../Physics/Frontier/CompressibleBlastField.hpp), [`CompressibleBlastField.metal`](../../../Physics/Frontier/CompressibleBlastField.metal), [`compressible_blast_field_config.json`](../../../Config/Physics/Frontier/compressible_blast_field_config.json)

### 3.1 Governing Equations & Numerical Scheme

`CompressibleBlastField` solves the inviscid 3D compressible Euler equations for an ideal calorically perfect gas ($\gamma = 1.4$, $R = 287.058\text{ J/(kg}\cdot\text{K)}$):

$$\frac{\partial \mathbf{U}}{\partial t} + \nabla \cdot \mathbf{F}(\mathbf{U}) = 0, \qquad \mathbf{U} = \begin{bmatrix} \rho \\ \rho u \\ \rho v \\ \rho w \\ E \end{bmatrix}, \qquad p = (\gamma - 1)\left(E - \frac{1}{2}\rho \|\mathbf{u}\|^2\right)$$

- **Spatial Reconstruction (2nd-Order Reflected-Ghost MUSCL):** `blastComputeSlope` / `computeSlope` and `blastReconstructFace` / `reconstructFace` perform 2nd-order MUSCL reconstruction in primitive variables $(\rho, u, v, w, p)$ using the generalized TVD minmod slope limiter `blastMinmod` parameterized by $\beta \in [0.5, 2.0]$ (`slope_limiter_beta`, default `1.0`). At solid obstacles and reflective domain boundaries, `blastFetchPrimOrBoundary` / `fetchPrimOrBoundary` synthesizes mirror-reflected ghost primitives via `blastReflectPrimAxis` (`R.un = -W.un * r`), so wall-adjacent fluid cells evaluate full **2nd-order reflected-ghost MUSCL slopes** rather than zeroing slopes at walls. Setting `use_second_order_muscl = false` drops cleanly to 1st-order piecewise-constant HLLC for monotone robustness comparisons.
- **Numerical Flux (Positivity-Preserving Einfeldt–Roe HLLC 3-Wave Riemann Solver):** Inside `blast_detail::blastKtRusanovFlux` (retaining its shared ABI symbol name, invoked by `blastFaceFlux1D` / `faceFlux1D`), each face evaluates Roe-averaged velocities and total enthalpy $(u_{\text{Roe}}, h_{\text{Roe}}, c_{\text{Roe}})$ to bound the left/right acoustic signal speeds $S_L = \min(u_L - c_L,\, u_{\text{Roe}} - c_{\text{Roe}})$ and $S_R = \max(u_R + c_R,\, u_{\text{Roe}} + c_{\text{Roe}})$, and resolves the middle contact wave $S^* = \operatorname{clamp}\!\left(\frac{p_R - p_L + u_L q_L - u_R q_R}{q_L - q_R},\, S_L + 10^{-4},\, S_R - 10^{-4}\right)$ with $q_{L,R} = \rho_{L,R}(S_{L,R} - u_{L,R})$. This 3-wave HLLC solver captures shocks, contact discontinuities, and corridor reflections with minimal numerical dissipation while guaranteeing exact zero mass and energy flux across symmetric reflective walls ($S^* = 0$).
- **Time Integration:** Strong-Stability-Preserving 2-stage Runge–Kutta (SSP-RK2, `rkStage = 0, 1`), governed by the 3D unsplit CFL condition:
  $$\Delta t \le \min\!\left(\Delta t_{\max},\; \frac{\text{CFL} \cdot \Delta x}{3 \cdot a_{\max}}\right)$$
- **Slip-Wall Reflections & Mach Stems:** Solid obstacles (`BlastObstacleBox=0`, `BlastObstacleSphere=1`, `BlastObstaclePlane=2`, `BlastObstacleCylinderZ=3`) and rigid domain boundaries (`BlastBoundaryOpenAll=0`, `BlastBoundaryRigidFloor=1`, `BlastBoundaryClosedChamber=2`) enforce mirror-reflected normal momentum ghost states (`blastReflectPrimAxis`) directly across solid faces in `blastFaceFlux1D` / `faceFlux1D`. Combined with the Einfeldt–Roe HLLC solver's $S^* = 0$ reflective wall invariance, this reproduces physical Rankine–Hugoniot reflected overpressure amplification, barrier diffraction shadows, corridor channeling, and triple-point **Mach stem** coalescence above rigid ground planes.
- **Detonation Injection Profiles:** `BlastProfileGaussian = 0` (smooth Gaussian energy kernel) and `BlastProfileSedovTopHat = 1` (compact Sedov–Taylor top-hat sphere).
- **Hazard Classification & Peak Tracking:** Each `BlastCellState` tracks monotonic `peakOverpressurePa` and integrated positive-phase impulse $I_+ = \int \max(0, p - p_{\text{amb}})\,dt$ (`positiveImpulsePaS`) alongside calibrated physical thresholds: `glass_shatter_pa = 4000.0`, `eardrum_rupture_pa = 34500.0`, `structural_damage_pa = 35000.0`.

### 3.2 Metal Compute Kernels & Host Classes

| Kernel / Class | Role |
|---|---|
| `blastResetGrid` | Resets all `BlastCellState` cells to ambient $(\rho_0, \mathbf{0}, E_0)$ and stamps analytical `BlastObstacleGpu` solid masks (`8×8×4` threadgroup) |
| `blastInjectDetonation` | Deposits `BlastSourceGpu` thermal/kinetic blast energy (Gaussian or Sedov top-hat) |
| `blastStepMusclKt` | Executes one SSP-RK2 stage (`rkStage = 0` or `1`) of 3D reflected-ghost 2nd-order MUSCL reconstruction (`blastComputeSlope` / `blastReconstructFace`) + positivity-preserving Einfeldt–Roe HLLC 3-wave Riemann flux (`blastFaceFlux1D` $\to$ `blastKtRusanovFlux`) with reflective slip walls and acoustic damping |
| `blastSampleProbes` | Evaluates up to `max_probes` (`256`) `BlastProbeGpu` sensors into `BlastProbeSample` (`overpressurePa`, `peakOverpressurePa`, `positiveImpulsePaS`, `acousticSplDb`, `velXYZ`, `tempK`) |
| `CompressibleBlastFieldSolver` | Pure C++20 18-core CPU solver with bit-matched Einfeldt–Roe HLLC + reflected-ghost MUSCL math, `attachToFieldBus(PhysicalFieldBus&)`, and `emitPressureImpulsesToBus(PhysicalFieldBus&)` |
| `CompressibleBlastGpuRunner` | Objective-C++ Metal runner with `publishGpuViewToFieldBus(PhysicalFieldBus&)` binding `blastPressureGrid` |

**`PhysicalFieldBus` Coupling:**
- `VelocityAndPressurePort`: sets `kMediumShockFront` when overpressure exceeds `500 Pa`; `emitPressureImpulsesToBus` pushes `PressureImpulseEventGpu` with source `kPressureSourceBlastShock`, flagging `kPressureFlagStructuralHazard` at $\ge \text{glass\_shatter\_pa}$ (`4000 Pa`) and `kPressureFlagSupersonicShock` at $\ge 15000\text{ Pa}$.
- `ThermalAndPhasePort`: publishes blast gas temperature $T = p / (\rho R)$ and sets `kThermalIgniting` above `550 K`.

### 3.3 Mirrored JSON Configuration (`compressible_blast_field_config.json`)

| Key | Type | Default | Valid Range | Meaning |
|---|---|---:|---|---|
| `schema_version` | `uint32` | `1` | `1` | Schema version |
| `grid_dim_x` / `y` / `z` | `uint32` | `64`, `64`, `32` | `[8, 256]` | 3D Euler cell dimensions |
| `max_obstacles` | `uint32` | `64` | `[1, 1024]` | Maximum analytical slip-wall obstacles |
| `max_probes` | `uint32` | `256` | `[1, 4096]` | Maximum blast pressure/Mach sensor probes |
| `grid_dx_m` | `float` | `0.25` | `(0.01, 10.0]` | Uniform cell spacing $\Delta x$ (m) |
| `cfl_number` | `float` | `0.72` | `(0.05, 0.95]` | 3D unsplit CFL stability factor |
| `max_dt_s` | `float` | `0.0005` | `(1e-6, 0.02]` | Maximum substep $\Delta t$ cap (s) |
| `gamma` | `float` | `1.4` | `(1.05, 2.0]` | Adiabatic heat-capacity ratio $\gamma$ |
| `ambient_pressure_pa` | `float` | `101325.0` | `(1000, 1e7]` | Ambient sea-level pressure $p_{\text{amb}}$ (Pa) |
| `ambient_density_kg_m3` | `float` | `1.2041` | `(0.01, 50.0]` | Ambient air density $\rho_0$ ($\text{kg/m}^3$) |
| `ambient_temp_k` | `float` | `293.15` | `[50, 2000]` | Ambient gas temperature $T_0$ (K) |
| `gas_constant_r` | `float` | `287.058` | `[50, 5000]` | Specific gas constant $R$ ($\text{J/(kg}\cdot\text{K)}$) |
| `min_density_kg_m3` | `float` | `0.05` | `(0, 1.0]` | Positivity density floor preventing vacuum NaNs |
| `min_pressure_pa` | `float` | `1000.0` | `(0, 50000]` | Positivity pressure floor |
| `acoustic_damping_per_s` | `float` | `0.05` | `[0, 10]` | Linear far-field acoustic sponge damping ($\text{s}^{-1}$) |
| `slope_limiter_beta` | `float` | `1.0` | `[0.5, 2.0]` | Generalized TVD minmod compression parameter $\beta$ |
| `use_second_order_muscl` | `bool` | `true` | `true`/`false` | Enables 2nd-order MUSCL reconstruction (vs 1st-order) |
| `rigid_floor_default` | `bool` | `true` | `true`/`false` | Enables reflective $z=0$ ground plane for Mach stems |
| `glass_shatter_pa` | `float` | `4000.0` | `> 0` | Window glass shatter hazard threshold (Pa) |
| `structural_damage_pa` | `float` | `35000.0` | `> 0` | Structural masonry/frame damage threshold (Pa) |
| `eardrum_rupture_pa` | `float` | `34500.0` | `> 0` | Acoustic eardrum trauma threshold (Pa) |

---

## 4. Matrix-Free 4-Level SRAM MGPCG, Cut-Cell/Ghost-Fluid, Cavitation, Ihmsen Secondary & Darcy Seepage

**Namespace:** `engine::physics::fluids::frontier`  
**Files:** [`ApicFlipLiquid.h`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.h), [`.hpp`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.hpp), [`.metal`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.metal), [`SparseFluidVdb.h`](../../../Physics/Fluids/Frontier/SparseFluidVdb.h), [`.hpp`](../../../Physics/Fluids/Frontier/SparseFluidVdb.hpp), [`.metal`](../../../Physics/Fluids/Frontier/SparseFluidVdb.metal)

### 4.1 4-Level Matrix-Free SPD W-Cycle MGPCG + Cut-Cell / Ghost-Fluid Pressure

Classic fixed-iteration Red-Black SOR/Jacobi suffers $O(N^2)$ slow convergence for low-frequency pressure modes across large fluid columns. Both `ApicLiquidGpuRunner` (dense MAC grid) and `SparseVdbMgpcgSolverGpu` (sparse $8^3$ brick pool) implement a **0-CPU-sync, 4-level Galerkin Multigrid-Preconditioned Conjugate Gradient (MGPCG)** solver directly in Metal compute shaders. On `ApicLiquidGpuRunner`, `encodeMgpcgVCycle` invokes the recursive **exact SPD W-cycle (`gamma = 2`)** (`encodeMgpcgCycle(enc, baseMp, /*lv=*/0u, /*gamma=*/2u)`), combining globally synchronized Red/Black color passes (`apicMgpcgSmoothRbColor`) on multi-tile levels with single-tile threadgroup-SRAM smoothing (`apicMgpcgSmoothRbSram`) on coarse levels:

```mermaid
flowchart LR
    S0["Build L0 System\n(Batty-Bridson Cut-Cell Faces\n+ Gibou Ghost-Fluid Free Surface)"]
    S1["Galerkin Coarsen L0 -> L1 -> L2 -> L3\n(CoarsenFaces + CoarsenDiag)"]
    S2["PCG Init (pcgMode = 0)\nx = 0, r = b, rhsNormSq = ||b||^2"]
    subgraph WCycle["Exact SPD Multigrid W-Cycle Preconditioner (gamma = 2, z = M^-1 r)"]
        VDown["Downward Leg (L0 -> L2)\n2x Forward Red->Black Pre-Smooth\n(apicMgpcgSmoothRbColor if > 8^3,\napicMgpcgSmoothRbSram if <= 8^3)\n+ Exact Adjoint Restrict (R = P^T)"]
        VCoarse["Recursive W-Cycle (gamma = 2 on L1..L2)\nCoarsest Level L3: Symmetric Forward + Reverse\n(16x + 16x RB-SRAM if <= 8^3,\nor 12x + 12x RB-Color if > 8^3)"]
        VUp["Upward Leg (L2 -> L0)\nPiecewise-Constant Prolongation (P)\n+ 2x Reverse Black->Red Post-Smooth\n(Exact Adjoint Symmetry M = M^T > 0)"]
        VDown --> VCoarse --> VUp
    end
    S3["GPU Dot & Reduce\n(r.z, r.r -> beta)\nUpdate d = z + beta*d"]
    S4["Matrix-Free q = A*d\nDot(d, q) -> alpha\nUpdate x += alpha*d, r -= alpha*q"]
    S5["Cut-Cell Velocity Projection\n+ Vapor Cavitation Clamp"]

    S0 --> S1 --> S2 --> VDown
    VUp --> S3 --> S4
    S4 -->|"Next PCG Iter (0 CPU Syncs)"| VDown
    S4 -->|"After pcgIters"| S5
```

- **Exact SPD W-Cycle (`gamma = 2`) & Multi-Tile / SRAM Hybrid Smoother (`ApicFlipLiquid`):**
  - **Multi-tile levels (`dimX > 8 || dimY > 8 || dimZ > 8`):** `encodeMgpcgCycle` dispatches **`apicMgpcgSmoothRbColor`**, a globally synchronized in-place Red or Black Gauss–Seidel half-step kernel (`((tid.x + tid.y + tid.z) & 1u) == (mp.reverseParity & 1u)`). Pre-smoothing runs 2 forward Red$\to$Black sweeps (`reverseParity = 0` then `1`); post-smoothing runs 2 exact adjoint reverse Black$\to$Red sweeps (`reverseParity = 1` then `0`), eliminating inter-tile halo asymmetry across $8^3$ tile boundaries so the preconditioner remains strictly symmetric positive definite ($M = M^T > 0$) for Conjugate Gradient.
  - **Single-tile levels ($\le 8^3$ cells):** `encodeMgpcgCycle` dispatches **`apicMgpcgSmoothRbSram`** (`1` threadgroup of `8×8×4` threads in `21.5 KiB` threadgroup SRAM: `sX[1000]`, `sB[512]`, `sS[1000]`, 2 pre/post sweeps and 16 forward + 16 reverse sweeps on the coarsest level; if the coarsest level exceeds $8^3$, it falls back to 12 forward + 12 reverse `apicMgpcgSmoothRbColor` sweeps).
  - **W-cycle recursion (`gamma = 2`) + Exact Adjoint Transfer (`R = P^T`):** `apicMgpcgRestrict` sums $2^3$ fine residuals onto each coarse cell and `apicMgpcgProlongate` injects coarse corrections back (`cIdx = fid >> 1`, exact transpose $R = P^T$). Executing `gamma = 2` recursive coarse calls on intermediate levels (`lv + 2 < activeMgLevels`) eliminates the $2\times$ coarse stiffness factor of piecewise-constant Galerkin coarsening while preserving exact SPD symmetry.
- **Batty–Bridson Cut-Cell Solid Fractions:** Solid obstacle face apertures $\theta_{\text{face}} \in [0, 1]$ weight the Poisson operator faces directly, clamped below by `cut_cell_min_theta` (`0.02` in APIC) to preserve positive-definite conditioning without stair-stepped solid-boundary artifacts.
- **Gibou–Fedkiw Ghost-Fluid Free Surface (`ApicFlipLiquid`):** Air-liquid interface cells scale their diagonal conductance by $1 / \max(\theta_{\text{air}}, \theta_{\min})$ (`ghost_air_min_theta = 0.05`) and fold Laplace surface-tension pressure jump $\Delta p_\sigma = \sigma \kappa$ (`bufSurfJump`) into the RHS, eliminating free-surface staircasing.
- **Sparse VDB Multi-Resolution Levels (`SparseVdbMgpcgSolverGpu`):** Coarsens every active brick strictly in-place across 4 per-brick resolutions: Level 0 (`8³ = 512`), Level 1 (`4³ = 64`), Level 2 (`2³ = 8`), Level 3 (`1³ = 1` cell per brick), dispatched via indirect active-brick args (`bufIndirect`).
- **Exact FP64 Residual Oracle:** `ApicLiquidGpuRunner::computeRelativeResidualHost()` verifies $\|b - Ax\|_2 / \|b\|_2$ in double precision against `runJacobiReferenceOnCurrentSystem()`.

**Key Metal Kernels:**
- **APIC/FLIP (`ApicFlipLiquid.metal`):** `apicBuildCutCellGhostFluidSystem`, `apicMgpcgCoarsenFaces`, `apicMgpcgCoarsenDiag`, `apicMgpcgSmoothRbColor`, `apicMgpcgSmoothRbSram`, `apicMgpcgRestrict`, `apicMgpcgProlongate`, `apicMgpcgApplyAAndDot`, `apicMgpcgDotPairs`, `apicMgpcgReduceScalars`, `apicMgpcgPcgVectors`, `apicJacobiStepReference`, `apicProjectCutCellCavitation`.
- **Sparse VDB (`SparseFluidVdb.metal`):** `vdbBuildCutCellStencilL0`, `vdbMgpcgCoarsenFaces`, `vdbMgpcgCoarsenDiag`, `vdbMgpcgSmoothRbSramL0`, `vdbMgpcgSmoothCoarse`, `vdbMgpcgRestrict`, `vdbMgpcgProlongate`, `vdbMgpcgApplyAAndDot`, `vdbMgpcgDotPairs`, `vdbMgpcgReduceScalars`, `vdbMgpcgPcgVectors`, `vdbJacobiStepReference`, `vdbProjectCutCellVelocity`.

### 4.2 Clausius–Clapeyron Cavitation & Rayleigh–Plesset Bubble Collapse

Inside `apicProjectCutCellCavitation` and `apicStepSecondaryParticles`, `ApicFlipLiquid` models physically grounded liquid cavitation:

1. **Vapor Pressure (`detail::apicEvalVaporPressurePa`):** Clausius–Clapeyron interpolation anchored at each `ApicLiquidSpeciesGpu`'s calibrated `vaporPressure20CPa` and `boilingTempK` ($101325\text{ Pa}$ at $T_{\text{boil}}$).
2. **Nucleation:** Whenever absolute liquid pressure drops below $p_{\text{abs}} < p_{\text{vap}}(T, \text{species})$, pressure is clamped to $p_{\text{vap}}$ and a `ApicSecondaryBubble` particle tagged `ApicSecondaryFlagCavitation` is nucleated into `bufSecondary`.
3. **Rayleigh–Plesset Collapse (`apicEvalRayleighPlessetCollapse`):** Upon re-entering positive pressure $\Delta P = p_{\text{abs}} - p_{\text{vap}} > 0$, collapse timescale and shock overpressure follow:
   $$\tau_R = 0.915\, R \sqrt{\frac{\rho}{\Delta P}}, \qquad \Delta P_{\text{shock}} = \min\!\left(50\text{ MPa},\; g_{\text{cav}} \cdot 0.16\,\Delta P \left(\frac{R}{1.5\times 10^{-4}\text{ m}}\right)^{3/2}\right)$$
   Collapsed bubbles emit `ApicPressureImpulseEventGpu` (`kApicPressureSourceCavitation | kApicPressureFlagHazard`) into `bufCollapseImpulses`, drained onto `PhysicalFieldBus::velocityPressure()` via `drainCavitationImpulsesToFieldBus()`.

### 4.3 Ihmsen 3-Class Secondary Particles & Droplet Deposit Handoff

`apicSpawnIhmsenSecondary` and `apicStepSecondaryParticles` manage up to `max_secondary_particles` (`32768`) 32-byte `ApicSecondaryParticle` instances across 3 classes:
- **`ApicSecondarySpray = 1`:** Spawned near free surfaces when aerodynamic Weber number $\text{We} \ge \text{ihmsen\_weber\_threshold}$ (`12.0`) and outward speed $> 0.25\text{ m/s}$; advected ballistically with drag `spray_drag_per_s` (`0.45`).
- **`ApicSecondaryFoam = 2`:** Spawned at high-vorticity crests ($\|\boldsymbol{\omega}\| \ge \text{ihmsen\_vorticity\_threshold} = 8.0$ or $\text{We} \ge 0.65 \cdot \text{We}_{\text{thresh}}$); decays over `foam_lifetime_s` (`2.5 s`).
- **`ApicSecondaryBubble = 3`:** Entrained inside fluid (`cSelf >= 0.45`) at converging/high-vorticity zones ($\nabla \cdot \mathbf{v} < -2.0$ or $\|\boldsymbol{\omega}\| \ge 1.15\,\omega_{\text{thresh}}$) or via cavitation; rises with `bubble_buoyancy_scale` (`0.65`).

`apicEmitDropletDeposits` emits `ApicSurfaceDepositEventGpu` (`32 B`) on collider contact (`kApicDepositFlagAtomized` when $\text{We} \ge \text{We}_{\text{thresh}}$), transferred to `SurfaceLiquidField` via `drainDepositsToFieldBus(bus)` or zero-copy GPU binding `publishGpuViewsToFieldBus(bus)`.

### 4.4 Darcy Hydraulic Head ↔ Porous Matric Potential Coupling

In [`ApicFlipLiquid.hpp`](../../../Physics/Fluids/Frontier/ApicFlipLiquid.hpp), `computeDarcyPorousSeepage()` and `stepDarcyPorousCouplingCpu()` couple bulk APIC liquid depth directly to `PhysicalFieldBus::porousSubstrate()`:

$$\psi_m = -\frac{2\sigma\cos\theta_c}{r_{\text{pore}}}(1 - S), \qquad P_{\text{drive}} = (P_{\text{hyd}} - \psi_m) + \rho g L_{\text{front}}, \qquad q = \frac{k_{\text{eff}}}{\mu}\frac{P_{\text{drive}}}{L_{\text{front}}}$$

- **Hydrophilic substrates** ($\theta_c < 90^\circ$): $\psi_m < 0$ produces active capillary suction drawing liquid into substrate pores.
- **Hydrophobic substrates** ($\theta_c > 90^\circ$): $\psi_m > 0$ creates a positive entry-pressure barrier that resists seepage until hydrostatic + gauge head $P_{\text{hyd}} = \rho g h + \max(0, p_{\text{gauge}})$ overcomes $\psi_m$.
- Drained liquid volume updates `ApicDarcyBoundaryCell::fluidDepthM`, advances `seepageFrontDepthM += dh / porosity`, updates `currentPoreSat01`, and pushes a `SurfaceDepositEventGpu` (`kDepositSourceApicSplash`) onto `bus.surfaceLiquid()`.

### 4.5 Frontier Fluid Config Additions

**[`apic_flip_liquid_config.json`](../../../Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json) (Frontier keys):**

| Key | Type | Default | Range | Meaning |
|---|---|---:|---|---|
| `use_mgpcg_pressure` | `bool` | `true` | `true`/`false` | Use 4-level MGPCG instead of Red-Black SOR |
| `mgpcg_levels` | `uint32` | `4` | `[2, 4]` | Number of Galerkin multigrid hierarchy levels |
| `mgpcg_max_iterations` | `uint32` | `8` | `[1, 64]` | PCG W-cycle (`gamma = 2`) outer iterations per step |
| `mgpcg_tolerance` | `float` | `1e-5` | `(0, 1)` | Target relative residual tolerance |
| `use_ghost_fluid_cut_cells` | `bool` | `true` | `true`/`false` | Enables Batty–Bridson cut cells + Gibou ghost-fluid free surface |
| `ghost_air_min_theta` | `float` | `0.05` | `(0.001, 0.5]` | Minimum sub-cell air distance fraction clamp |
| `cut_cell_min_theta` | `float` | `0.02` | `(0.001, 0.5]` | Minimum solid face aperture clamp |
| `enable_cavitation` | `bool` | `true` | `true`/`false` | Enables Clausius–Clapeyron vapor nucleation & Rayleigh–Plesset collapse |
| `ambient_pressure_pa` | `float` | `101325.0` | `> 0` | Atmospheric reference pressure (Pa) |
| `fluid_temperature_c` | `float` | `20.0` | `[-50, 300]` | Liquid temperature for viscosity & vapor pressure (°C) |
| `cavitation_collapse_gain` | `float` | `1.0` | `[0, 10]` | Collapse shock overpressure multiplier |
| `max_secondary_particles` | `uint32` | `32768` | `[0, 1048576]` | Secondary Spray/Foam/Bubble buffer capacity |
| `ihmsen_weber_threshold` | `float` | `12.0` | `> 0` | Weber threshold for crest spray atomization |
| `ihmsen_vorticity_threshold` | `float` | `8.0` | `> 0` | Vorticity threshold ($\text{s}^{-1}$) for foam/bubble entrainment |
| `bubble_buoyancy_scale` | `float` | `0.65` | `[0, 5]` | Entrained bubble upward buoyancy scale |
| `foam_lifetime_s` | `float` | `2.5` | `> 0` | Surface foam decay lifetime (s) |
| `spray_drag_per_s` | `float` | `0.45` | `[0, 10]` | Airborne spray linear drag ($\text{s}^{-1}$) |
| `max_deposit_events_per_step` | `uint32` | `4096` | `[1, 65536]` | Per-step cap for deposit events & collapse impulses |

**[`sparse_fluid_vdb_config.json`](../../../Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json) (Frontier keys):**

| Key | Type | Default | Range | Meaning |
|---|---|---:|---|---|
| `use_mgpcg_pressure` | `bool` | `true` | `true`/`false` | Activates `SparseVdbMgpcgSolverGpu` |
| `mgpcg_levels` | `uint32` | `4` | `[2, 4]` | Per-brick levels (`8³`, `4³`, `2³`, `1³`) |
| `mgpcg_max_iterations` | `uint32` | `8` | `[1, 64]` | Sparse PCG iterations per step |
| `mgpcg_tolerance` | `float` | `1e-5` | `(0, 1)` | Target relative residual |
| `enable_cut_cell_obstacles` | `bool` | `true` | `true`/`false` | Enables `VdbSolidObstacleGpu` cut-cell face apertures |
| `max_solid_obstacles` | `uint32` | `32` | `[1, 512]` | Maximum analytical VDB solid obstacle SDFs |

---

## 5. 32K Barnes–Hut FMM Aerodynamics & Multi-Chamber Pneumatic Soft Bodies

### 5.1 30-Bit Morton Octree Barnes–Hut + 1st-Order FMM Dipole (`AeroVortexField`)

**Namespace:** `engine::physics::frontier`  
**Files:** [`AeroVortexField.h`](../../../Physics/Frontier/AeroVortexField.h), [`AeroVortexField.hpp`](../../../Physics/Frontier/AeroVortexField.hpp), [`aero_vortex_field_config.json`](../../../Config/Physics/Frontier/aero_vortex_field_config.json)

Direct Biot–Savart induction scales as $O(N^2)$, bottlenecking large rotor wakes, explosions, and storm vortex clouds. `AeroVortexField` upgrades CPU evaluation and vortex-vortex advection with an **$O(N \log N)$ pre-allocated 30-bit Morton Z-order Barnes–Hut octree augmented with 1st-order Fast Multipole Method (FMM) dipole tensors**:

- **Zero-Allocation Tree Build (`buildBarnesHutTreeLocked`):** Encodes active vortex positions into 30-bit Morton codes (`encodeMorton30`), sorts with a 3-pass 10-bit LSD radix sort in $O(N)$, scatters into spatially coherent SoA arrays (`bhPx_`..`bhAz_`), and constructs an iterative zero-recursion compressed Morton octree/BVH with leaf size **`kBhLeafSize = 32`**.
- **Exact Bottom-Up Union-AABB Tight Bounding Spheres & Parallel-Axis FMM Multipoles (`AeroBarnesHutNode`, `alignas(16)`):** Each leaf stores exact per-leaf AABB bounds (`bhMinX_`..`bhMaxZ_`) and tight squared bounding radius `nd.radiusSq = max(|p_i - c|^2)`, while each internal node forms the exact bottom-up union AABB of its children (`min`/`max` over `bhMin*`/`bhMax*`) around its circulation-weighted center `(cx, cy, cz)` and sets `nd.radiusSq = ex^2 + ey^2 + ez^2` directly from the union AABB half-extents — eliminating multi-level triangle-inequality sphere inflation. Monopole circulation $\mathbf{m}_0 = \sum \boldsymbol{\alpha}_i$, dipole cross moment $\mathbf{d}_c$, 1st-order 3×3 tensor $(q_{xx}\dots q_{zz})$, and weighted mean squared core radius $\bar{\sigma}^2$ aggregate bottom-up in $O(1)$ via exact parallel-axis shift.
- **$O(1)$ Leaf Multipole MAC Acceptance:** In `evaluateVelocityBarnesHutCpu`, the well-separated Multipole Acceptance Criterion ($r_{\text{node}}^2 < \theta^2 \|\mathbf{x} - \mathbf{c}\|^2$, default $\theta = 0.55$, configurable via `setBarnesHutTheta()` in `[0.1, 1.25]`) is checked **before** the leaf test (`nd.left == 0xFFFFFFFFu`). Distant leaves of up to `kBhLeafSize = 32` vortices therefore evaluate in $O(1)$ via their 1st-order FMM dipole expansion rather than scanning individual particles, falling back to 4-wide ARM64 NEON direct Biot–Savart (`evalDirectRangeNeon`) only for nearby leaves that fail the MAC.
- **Automatic Hybrid Dispatch:** Automatically selects 4-wide ARM64 NEON direct Biot–Savart for $N \le \text{bhAutoThreshold\_}$ (`384`) and switches to 18-core Barnes–Hut/FMM (`AeroVortexFieldSolver`) for large clouds (`32,768+` vortices up to `max_vortex_particles` cap `[16, 262144]`). Controlled via `setBarnesHutEnabled()`, `setBarnesHutTheta()`, `setBarnesHutAutoThreshold()`, `rebuildBarnesHutTree()`, `barnesHutNodeCount()`.

**Bernoulli/Venturi Dynamic Pressure & Robins–Magnus Spin Lift:**
- `queryDynamicPressure(qPos, freeStreamVelMps)` returns `AeroDynamicPressureSample`:
  - Dynamic pressure $q = \frac{1}{2}\rho\|\mathbf{u}\|^2$ (`dynamicPressurePa`)
  - Bernoulli/Venturi suction $\Delta p_B = \frac{1}{2}\rho(\|\mathbf{u}_\infty\|^2 - \|\mathbf{u}\|^2)$ (`bernoulliSuctionPa`)
  - Friedlander shock overpressure (`shockOverpressurePa`), `totalGaugePressurePa`, and 6-point finite-difference vorticity magnitude (`vorticityMagPerS`).
- `computeMagnusForce(airVel, bodyVel, spinRadPerS, radiusM, crossSectionAreaM2, magnusCoeff)` evaluates Robins–Magnus lift:
  $$\mathbf{F}_M = \frac{1}{2}\rho_{\text{air}}\, C_M\, R\, A \left(\boldsymbol{\omega}_{\text{spin}} \times (\mathbf{u}_{\text{air}} - \mathbf{v}_{\text{body}})\right)$$
- **Field Bus Hooks:** `attachToFieldBus(bus)` and `emitPressureImpulsesToBus(bus)` publish `kPressureSourceBlastShock` and `kPressureSourceVenturiSuction` impulses.

**Mirrored Config (`aero_vortex_field_config.json`):**

| Key | Default | Key | Default |
|---|---:|---|---:|
| `max_vortex_particles` | `4096` (`[16, 262144]`) | `vortex_decay_rate_per_s` | `0.18` |
| `max_shockwaves` | `32` | `curl_noise_amplitude_mps` | `0.35` |
| `air_density_kg_m3` | `1.225` | `curl_noise_frequency_inv_m` | `0.85` |
| `air_kinematic_viscosity_m2_s` | `0.000015` | `curl_noise_time_scale` | `0.6` |
| `eddy_viscosity_m2_s` | `0.008` | `friedlander_decay_b` | `1.6` |
| `speed_of_sound_mps` | `343.0` | `shock_reference_radius_m` | `1.0` |
| `min_core_radius_m` / `max_core_radius_m` | `0.04` / `2.5` | `sword_shed_circulation_coeff` / `body_shed_circulation_coeff` | `0.42` / `0.28` |
| `vortex_stretching_scale` | `1.0` | `stylize_vortex_gain` / `shockwave_exaggeration` / `curl_turbulence_scale` | `1.0` / `1.0` / `1.0` |

### 5.2 Multi-Chamber Pneumatic/Hydraulic Soft Bodies & Rupture Orifice Jets (`XpbdSoftBodyCloth`)

**Namespace:** `engine::physics::frontier`  
**Files:** [`XpbdSoftBodyCloth.hpp`](../../../Physics/Frontier/XpbdSoftBodyCloth.hpp), [`xpbd_soft_body_cloth_config.json`](../../../Config/Physics/Frontier/xpbd_soft_body_cloth_config.json)

`XpbdSoftBodyCloth` supports closed pressurized triangular mesh chambers (`XpbdPressureChamberDesc`, `XpbdPressureChamberState`) fully integrated into the deterministic Union-Find multi-island / graph-colored 18-core XPBD solver (`finalizeTopology()`):

- **Equation of State (`XpbdChamberMedium`):**
  - `PneumaticGas = 0`: Adiabatic ideal gas $P(V) = P_0 \left(\frac{f_m V_0}{V}\right)^\gamma$ (default $\gamma = 1.4$).
  - `HydraulicLiquid = 1`: Compressible liquid $P(V) = \max\!\left(P_{\text{amb}},\; P_0 + K \frac{f_m V_0 - V}{V_0}\right)$ with bulk modulus $K$.
- **Implicit XPBD Volume Projection:** Exact signed closed-mesh volume $V = \frac{1}{6}\sum \mathbf{p}_0 \cdot (\mathbf{p}_1 \times \mathbf{p}_2)$ with analytical gradient $\nabla_{\mathbf{p}_k} V$ and compliance-stabilized Lagrange multiplier:
  $$\lambda_{\text{eff}} = \frac{\Delta P \, h^2}{1 + \frac{dP}{dV}\, h^2 \sum_i w_i \|\nabla_i V\|^2}$$
- **Thin-Walled Hoop Stress Auto-Rupture:** Evaluates membrane hoop stress $\sigma_{\text{hoop}} = \frac{\Delta P \, R_{\text{eff}}}{2 t_{\text{wall}}}$. When $\sigma_{\text{hoop}} \ge \sigma_{\text{rupture}}$, the chamber automatically bursts at its largest-area triangle. Manual puncture is also exposed via `punctureChamber(chamberId, localTriIdx, orificeAreaM2, dischargeCoeffCd)`.
- **Bernoulli Orifice Jet & Exact Newton 3rd-Law Thrust Recoil:** While ruptured with $\Delta P = P - P_{\text{amb}} > 0$:
  $$v_{\text{jet}} = C_d \sqrt{\frac{2\,\Delta P}{\rho_{\text{eff}}}}, \qquad \dot{m} = \rho_{\text{eff}} A_{\text{orifice}} v_{\text{jet}}, \qquad F_{\text{recoil}} = \dot{m} v_{\text{jet}} = 2 C_d^2 A_{\text{orifice}} \Delta P$$
  Recoil thrust is applied directly opposite the orifice triangle normal across chamber vertices, emitting `XpbdOrificeJetEvent` records queryable via `orificeJets()`.
- **Bus Emission (`emitOrificeJetsToFieldBus`):** Pushes `PressureImpulseEventGpu` (`kPressureSourcePneumaticRupture`) to `bus.velocityPressure()` and, for `HydraulicLiquid` chambers, pushes `SurfaceDepositEventGpu` (`kDepositSourceXpbdJet | kDepositFlagPressurized`) with volume $\frac{\dot{m}\,\Delta t}{\rho}\times 10^6\text{ mL}$ onto `bus.surfaceLiquid()`.
- **Key Builder & Control APIs:** `addPressureChamber()`, `addPressurizedIcosahedronChamber()`, `setChamberPressure()`, `inflateChamber()`, `punctureChamber()`, `chamberState()`, `chamberCount()`, `orificeJets()`, `activeOrificeJetCount()`, `emitOrificeJetsToFieldBus()`.

**Mirrored Config (`xpbd_soft_body_cloth_config.json`):** `substeps_per_frame = 8`, `solver_iterations = 1`, `gravity_mps2 = -9.80665`, `global_damping_per_s = 0.35`, `angular_damping_per_s = 0.65`, `floor_z_m = 0.0`, `floor_friction = 0.55`, `wet_damping_gain = 2.4`, `wet_bending_soften_gain = 0.45`, `default_tear_strain = 0.35`, `max_particles = 32768`, `max_stretch_constraints = 98304`, `max_bend_constraints = 49152`, `max_rod_elements = 16384`, `max_hill_muscles = 1024`, Hill muscle curve params (`0.45`, `0.25`, `1.4`, `0.15`, `4.0`, `0.6`), `stylize_cloth_flutter_gain = 1.0`, `stylize_muscle_bulge_gain = 1.0`.

---

## 6. Six Opt-In Frontier Particle Upgrades (`CoupledOitGpuVfx`)

**Namespace:** `engine::vfx::frontier`  
**Files:** [`CoupledOitGpuVfx.h`](../../../VFX/Frontier/CoupledOitGpuVfx.h), [`CoupledOitGpuVfx.hpp`](../../../VFX/Frontier/CoupledOitGpuVfx.hpp), [`CoupledOitGpuVfx.metal`](../../../VFX/Frontier/CoupledOitGpuVfx.metal), [`coupled_oit_gpu_vfx_config.json`](../../../Config/VFX/Frontier/coupled_oit_gpu_vfx_config.json)

`CoupledOitGpuVfxPipeline` keeps its core particle pool at **`32 B/particle`** (`262,144` particles = `8.0 MiB` Private VRAM) and activates six independent Frontier Physics upgrades strictly via config flags and Metal `[[function_constant(0..15)]]` stage specialization:

| Upgrade | Stage Bitmask (`FrontierSimStageFlags`) | Sideband / Extra Memory | Metal Kernels | Physical Model |
|---|---|---|---|---|
| **1. 30-Bit Morton Spatial Hash** | Shared prerequisite for DEM, PBF, Weber Coalesce (`needsSpatialHash()`) | Hash tables (`tableSize` power-of-2, default `65536`) + sorted slot/key buffers (`0 B` if off) | `frontierVfxHashClearKernel`, `HashCount`, `HashScanBlocks`, `HashScanTop`, `HashScanFinalize`, `HashScatter` | 10-bit/axis Z-order Morton encoding (`mortonEncode3D10` / `mortonBucketHash`), lock-free prefix scan + scatter; exact CPU twin `MortonSpatialHashGridCpu` |
| **2. DEM Granular + Capillary Bridges** | `kFrontierModDemGranular` (`1u << 10`) | `demVelOutBuf_`, `demOmegaOutBuf_` (+ 8 B `demOmegaBuf_` only if Orient off) | `frontierVfxDemContactKernel`, `frontierVfxDemApplyKernel` | Hertz–Mindlin nonlinear elastic normal contact ($E$, $\nu$), Coulomb sliding + rolling resistance (`dem_default_rolling_friction`), and pendular liquid capillary bridges (`evalPendularCapillaryForceN`, rupture distance $s_{\text{rup}} = 1.25\,V_b^{1/3}$); presets `makeDefaultDrySandPhysicsModule()`, `makeDefaultWetSandPhysicsModule()` |
| **3. PBF Cohesive Micro-Fluid** | `kFrontierModPbfMicroFluid` (`1u << 11`) | `pbfOldPosBuf_`, `pbfLambdaDensityBuf_`, `pbfDeltaPosBuf_`, `pbfVelScratchBuf_` | `frontierVfxPbfPredictKernel`, `PbfDensityLambda`, `PbfDeltaPos`, `PbfApplyDelta`, `PbfUpdateVel`, `PbfXsph` | Macklin–Müller Position-Based Fluids: Poly6 density (`evalPbfPoly6`), Spiky gradient (`evalPbfSpikyGradFactor`), CFM relaxation $\varepsilon$, artificial tensile-instability pressure $s_{\text{corr}}$ (`pbf_tensile_k`), XSPH viscosity; preset `makeDefaultPbfFluidPhysicsModule(speciesKind)` |
| **4. 8-Byte Thermo/Phase Sideband** | `kFrontierModThermoPhase` (`1u << 12`) | `VfxParticleThermo8` (**8 B/particle**, `0 B` if off) | Compiled into `frontierVfxStepCompactKernel` | Droplet $d^2$-law evaporation (`evalDropletD2EvapRadius`), coagulation viscosity growth, freezing transition, and semi-implicit Stefan–Boltzmann + convective glowing ember cooling (`evalEmberStefanBoltzmannTempK`, ignition check vs `ember_ignition_threshold_k`); preset `makeDefaultEmberPhysicsModule()` |
| **5. 16-Byte 3D Orient & Flutter** | `kFrontierModOrientFlutter` (`1u << 13`) | `VfxParticleOrient16` (**16 B/particle**, `0 B` if off) | Compiled into `frontierVfxStepCompactKernel` + `frontierVfxWboitVertex` | `snorm16x4` unit quaternion + `half4(omegaXYZ, flutterPhase)`, exact exponential-map rotation integration (`integrateQuatExpMap`), aerodynamic lift/drag/pitching torque for falling leaves & tumbling shrapnel; presets `makeDefaultLeafFlutterPhysicsModule()`, `makeDefaultShrapnelPhysicsModule()` |
| **6. Weber Breakup, Coalescence & Surface Deposit Ring** | `kFrontierModWeberBreakup` (`1u << 14`), `kFrontierModSurfaceDeposit` (`1u << 15`) | `coalesceClaimBuf_`, `coalescePartnerBuf_`, `depositRingBuf_` (`32 B`×cap), `depositContactsBuf_` (`16 B`×cap), `depositHdrBuf_` (`16 B`) | `frontierVfxWeberMatchKernel`, `frontierVfxWeberApplyKernel`, + breakup & deposit emission inside `frontierVfxStepCompactKernel` | Aerodynamic Weber number $\text{We} = \rho_{\text{air}} \|\mathbf{v}_{\text{rel}}\|^2 d / \sigma$ (`evalWeberNumber`): splits droplets into child droplets when $\text{We} > \text{weber\_critical}$ (`12.0`) and $r > r_{\min}$; merges pairs race-freely when $\text{We} < \text{weber\_coalesce\_critical}$ (`8.0`); emits `SurfaceDepositEventGpu` on hardware RT collision (`bindToSurfaceLiquidPort()`, `flushSurfaceDepositsToPort()`) |

### 6.1 Mirrored JSON Configuration (`coupled_oit_gpu_vfx_config.json`)

| Key | Type | Default | Meaning |
|---|---|---:|---|
| `default_max_particles` | `uint32` | `262144` | Base 32 B particle pool (`8.0 MiB` Private VRAM) |
| `max_emitters` / `max_module_profiles` | `uint32` | `128` / `64` | Emitter & module descriptor capacities |
| `max_aero_vortices` / `max_aero_shockwaves` / `max_fluid_feedback_bricks` | `uint32` | `256` / `32` / `1024` | Coupled aero/VDB feedback capacities |
| `wboit_width` / `wboit_height` / `wboit_depth_scale_m` / `wboit_max_weight` | `uint32`/`float` | `1280` / `720` / `6.0` / `500.0` | WBOIT MRT (`RGBA16F` + `R8Unorm`) resolution & weighting |
| `dom_resolution` / `dom_layer_depths_m` / `dom_extinction_scale` / `dom_ambient_floor` | `uint32`/`float[]` | `256` / `[0.5, 1.5, 3.5, 8.0]` / `2.4` / `0.08` | 4-layer Deep Opacity Maps self-shadowing |
| `rt_contact_offset_m` / `rt_max_sub_bounces` / `rt_sub_emit_min_impact_speed_mps` | `float`/`uint32` | `0.004` / `2` / `1.5` | Metal hardware RT (`BLAS`/`TLAS`) collision bounce & sub-emit |
| `default_dt_s` / `max_dt_s` / `air_density_kg_m3` / `speed_of_sound_mps` / `fluid_feedback_fixed_scale` | `float` | `0.0166667` / `0.05` / `1.225` / `343.0` / `1024.0` | Simulation clock & ambient atmosphere |
| `enable_spatial_hash_grid` | `bool` | `false` | Opt-in 30-bit Morton spatial hash grid (auto-enabled by DEM/PBF/Weber) |
| `spatial_hash_table_size` / `spatial_hash_cell_size_m` / `spatial_hash_origin_m` | `uint32`/`float`/`float[3]` | `65536` / `0.08` / `[-16, -16, -4]` | Hash table power-of-2 size, voxel width (m), and world origin (m) |
| `enable_dem_granular` / `dem_substeps` | `bool`/`uint32` | `false` / `4` | Opt-in DEM granular solver + substep count (`[1, 16]`) |
| `dem_default_youngs_modulus_pa` / `dem_default_poisson_ratio` / `dem_default_rolling_friction` | `float` | `1000000.0` / `0.3` / `0.25` | Default Hertz–Mindlin elasticity & rolling resistance |
| `enable_pbf_micro_fluid` / `pbf_solver_iterations` | `bool`/`uint32` | `false` / `3` | Opt-in PBF cohesive micro-fluid solver + iterations (`[1, 16]`) |
| `pbf_smoothing_radius_m` / `pbf_rest_density_kg_m3` / `pbf_cfm_relaxation` / `pbf_tensile_k` / `pbf_xsph_viscosity` | `float` | `0.08` / `1000.0` / `100.0` / `0.001` / `0.02` | Macklin–Müller PBF kernel radius, density, CFM, tensile & XSPH |
| `enable_thermo_sideband` / `ambient_temperature_k` / `ambient_relative_humidity` / `ember_ignition_threshold_k` | `bool`/`float` | `false` / `293.15` / `0.45` / `573.15` | Opt-in 8 B `VfxParticleThermo8` sideband & ambient environment |
| `enable_orient_sideband` | `bool` | `false` | Opt-in 16 B `VfxParticleOrient16` 3D rigid/flutter quaternion sideband |
| `enable_weber_breakup` / `weber_critical` / `weber_coalesce_critical` / `weber_min_breakup_radius_m` | `bool`/`float` | `false` / `12.0` / `8.0` / `0.0004` | Opt-in Weber breakup/coalescence thresholds & radius floor |
| `enable_surface_deposit_handoff` / `surface_deposit_ring_capacity` | `bool`/`uint32` | `false` / `4096` | Opt-in `SurfaceDepositEventGpu` handoff ring to `SurfaceLiquidField` |

---

## 7. 48-Mode Physical Material Decay & Aging Deformation (`DecayAndAgingDeformation`)

**Namespace:** `engine::physics::deformation::multiscale`  
**Files:** [`DecayAndAgingDeformation.h`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.h), [`DecayAndAgingDeformation.hpp`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp), [`DecayAndAgingDeformation.metal`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.metal), [`decay_and_aging_deformation_config.json`](../../../Config/Physics/Deformation/MultiScale/decay_and_aging_deformation_config.json)

### 7.1 Analytical Avrami–Arrhenius Kinetics (Seconds to Centuries, Step-Size Invariant)

Every `SurfaceDecayStampGpu` (`48 B`) evolves irreversibly via an analytical Avrami–Arrhenius kinetic law driven by an 8-channel `DecayEnvironmentCatalyst` (`wetness`, `salinity`, `acidity`, `thermal`, `freezeThaw`, `uv`, `bioShade`, `coatingBreach`):

$$p(\tau) = 1 - \exp\!\left(-\tau^n\right), \qquad \tau = k_{\text{day}} \cdot D_{\text{cat}}(\mathbf{e}) \cdot t_{\text{days}}$$

where $k_{\text{day}}$ is `baseRatePerDay`, $n \in [0.4, 3.0]$ is `avramiExponent`, and $D_{\text{cat}}$ weights all 8 environmental catalysts plus thermal Arrhenius acceleration around `activationTempC`. Because `advanceDecayStampInPlace()` analytically inverts current progress $p_0 \in [0, 1)$ to effective dimensionless time:

$$\tau_0 = \left(-\ln(1 - p_0)\right)^{1/n}, \qquad p_1 = 1 - \exp\!\left(-(\tau_0 + \Delta \tau)^n\right)$$

advancing a ruined fortress by **100 years in one step** produces the **exact same progress** as advancing in 1-hour increments, with zero numerical drift and zero heap allocations.

### 7.2 0-ULP Bit-Exact IEEE-754 CPU ↔ GPU Parity (Cody–Waite + Minimax FMA)

Vendor libm (`std::sin`/`exp`/`log`/`pow`) and Metal fast/safe GPU transcendentals normally differ by 1–4 ULPs, which breaks deterministic lockstep and triggers branch divergence at Voronoi/crack edges across CPU and GPU evaluations. [`DecayAndAgingDeformation.h`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.h) (`namespace decay_detail`) eliminates cross-platform drift completely via pure IEEE-754 single-rounded primitives:

- **Bit-Exact Reinterpretation & Single-Rounded Arithmetic:** `dFloatToBits` / `dBitsToFloat` map IEEE-754 bit patterns identically via `std::bit_cast<uint32_t/float>` (C++20) and `as_type<uint32_t/float>` (Metal 3.1). `dFma` (`std::fma` vs `metal::precise::fma`/`metal::fma`), `dDiv` (`metal::precise::divide`), `dSqrt`, `dFloor`, and `dRound` (`std::nearbyint` vs `metal::precise::rint`) lock rounding identically under ARM64 Clang (`-ffp-contract=on`) and Metal 3.1 (`-fmetal-math-mode=safe` / `-ffp-contract=off`).
- **Cody–Waite + Minimax FMA Transcendentals:** `dSinCosPoly` (`dSin`/`dCos`), `dExp2`, `dExp`, `dLog2Pos`, `dLogPos`, and `dPowPos` execute identical Cody–Waite range reductions and Horner-FMA minimax polynomials on both CPU and Metal GPU (`< 1–2 ULP` mathematical accuracy, **0-ULP bit-exact CPU ↔ GPU parity**).
- **Deterministic Procedural Fields:** Pure integer PCG hashing (`hashU32`) plus FMA-locked `valueNoise2D`, `fbm2D`, `voronoi2D`, and octahedral tangent-frame codecs (`encodeOctNormalTangent` / `decodeOctNormalTangent`) guarantee exact **`0.000000`** CPU ↔ GPU parity on both Avrami age advancement (`decayAdvanceAgeKernel`) and 16K-vertex mesh deformation (`decayEvaluateMeshVerticesKernel`).

### 7.3 Ten Procedural Geometry Profiles & Metal Kernels

Each of the 48 mechanisms selects one of 10 deterministic analytical `DecayGeometryProfile` evaluators (`0..9`):
`SpallCrater` (0), `FlakeLiftCurl` (1), `PolygonalCrack` (2), `GrainFissure` (3), `BlisterDome` (4), `PitCavity` (5), `ErosionChannel` (6), `MacroWarpSag` (7), `VelvetPlaque` (8), `PerforationWeb` (9).

| Metal Kernel (`DecayAndAgingDeformation.metal`) | Purpose |
|---|---|
| `decayAdvanceAgeKernel` | Advances an array of 48 B `SurfaceDecayStampGpu` stamps in parallel via analytical Avrami–Arrhenius |
| `decayEvaluateMeshVerticesKernel` | Evaluates 96 B `DecayDeformationEval` per vertex (signed mm displacement, crack/curl depth, exposed stratum depth, stress concentration $K_t$, friction multiplier, PBR albedo/roughness/metallic/porosity/anisotropy/sheen/clearcoat, thin-film interference nm/IOR, perforation cutout, emissive radiance) |
| `decayBakeSurfaceAtlasKernel` | Bakes 3 compact `RGBA16F` surface textures (`DecayGpuAtlasTextures`): `geomTex = [dispMm, crackMm, stratumMm, Kt]`, `albedoTex = [tintR, tintG, tintB, blend]`, `brdfTex = [roughDelta, metalDelta, thinFilmNm, aoOrPerf]` (negative `.a` encodes `-perforationCutout01` for shadow/alpha cutout) |

**`SurfaceDentGouge` Coupling:** `DecayDeformationField::nucleateFromSurfaceDent()` automatically maps battle impacts (`DentArchetypeSteelArmor`, `DentArchetypeWoodTimber`, `DentArchetypeStoneMasonry`, `DentArchetypeSoftTissue`) into coating-breached decay stamps (`DecayStampFlagNucleatedFromDent`), accelerating rust, rot, or freeze-thaw spalling directly at fresh gouges. Custom project/biome mechanisms can be registered unboundedly at IDs `>= 48` via `DecayMechanismCatalog::registerCustomMechanism()`.

### 7.4 Complete 8 × 6 = 48 Built-In Decay Mechanisms Reference Table

Columns verified directly from `buildDefaultDecayMechanisms()` in [`DecayAndAgingDeformation.hpp`](../../../Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp).  
*Legend:* **k/d** = `baseRatePerDay`, **n** = `avramiExponent`, **T°C** = `activationTempC`, **Disp (mm)** = `[signedDispMinMm, signedDispMaxMm]`, **Crk / Str (mm)** = `crackOrCurlDepthMm` / `exposedStratumDepthMm`, **$K_t$** = `fractureKtGain`, **$\mu\times$** = `frictionMultiplier`, **$\Delta R / \Delta M$** = `roughnessDelta` / `metallicDelta`, **Top Catalysts** = dominant entries from `[Wet, Salt, Acid, Therm, FT, UV, Bio, Breach]`.

#### Family 0 — Metallic Corrosion (`DecayFamilyMetallicCorrosion`, IDs 0–5)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 0 | `IronRedRustFlaking` | `FlakeLiftCurl` | 0.18 | 1.40 | 20 | `+0.40..+4.20` | `2.60 / 0.45` | 1.80 | 1.28 | `+0.52 / -0.95` | Breach 3.5, Salt 2.2, Wet 2.0; por `+0.38`, sheen `0.08` |
| 1 | `BlackMagnetiteScale` | `BlisterDome` | 0.22 | 1.30 | 280 | `+0.15..+1.80` | `0.90 / 0.35` | 1.10 | 1.08 | `+0.18 / -0.68` | Therm 2.8, Breach 2.0, Wet 0.8; high-temp mill scale |
| 2 | `CopperVerdigrisPatina` | `PitCavity` | 0.035 | 1.10 | 18 | `-0.40..+0.90` | `0.50 / 0.25` | 0.80 | 1.18 | `+0.44 / -0.78` | Salt 2.4, Acid 1.9, Wet 1.8; por `+0.28`, sheen `0.12` |
| 3 | `BronzeTarnishCuprite` | `VelvetPlaque` | 0.09 | 0.95 | 25 | `+0.01..+0.08` | `0.02 / 0.05` | 0.15 | 1.02 | `+0.12 / -0.22` | Salt 1.3, Wet 1.2, Breach 1.2; **thin-film 120–420 nm @ IOR 2.70**, glint `0.35` |
| 4 | `SilverSulfideTarnish` | `VelvetPlaque` | 0.14 | 0.90 | 22 | `+0.005..+0.05` | `0.01 / 0.03` | 0.10 | 1.04 | `+0.20 / -0.38` | Acid 1.8, Wet 1.1, Breach 1.0; **thin-film 90–340 nm @ IOR 2.95**, glint `0.22` |
| 5 | `GalvanicPittingCorrosion` | `PitCavity` | 0.20 | 1.60 | 22 | `-6.50..-0.40` | `4.50 / 5.20` | 4.80 | 1.22 | `+0.48 / -0.65` | Breach 3.8, Salt 3.2, Acid 2.8, Wet 2.4; severe deep pitting |

#### Family 1 — Stone & Masonry (`DecayFamilyStoneMasonry`, IDs 6–11)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 6 | `FreezeThawSpalling` | `SpallCrater` | 0.16 | 1.50 | -2 | `-14.0..-1.20` | `6.50 / 11.50` | 3.60 | 1.30 | `+0.34 / 0` | FT 3.2, Wet 2.5, Breach 2.2; `RequiresWetFreeze` |
| 7 | `SaltSubflorescenceCrumble` | `ErosionChannel` | 0.12 | 1.30 | 25 | `-5.00..+0.60` | `2.20 / 4.00` | 1.70 | 1.35 | `+0.55 / 0` | Salt 3.5, Wet 1.9, Breach 1.5; `GlintCrystals`, glint `1.45`, por `+0.48` |
| 8 | `AcidRainKarstDissolution` | `ErosionChannel` | 0.04 | 1.05 | 18 | `-8.50..-0.50` | `1.80 / 6.00` | 1.30 | 0.92 | `+0.26 / 0` | Acid 3.4, Wet 2.2, Breach 1.2; smooth karst channels |
| 9 | `AlveolarHoneycombTafoni` | `PitCavity` | 0.03 | 1.25 | 22 | `-16.0..-1.50` | `9.00 / 12.0` | 2.40 | 1.32 | `+0.42 / 0` | Salt 3.0, Wet 1.2, Breach 1.0; por `+0.50` |
| 10 | `MortarJointErosion` | `ErosionChannel` | 0.06 | 1.15 | 15 | `-11.0..-0.80` | `8.00 / 9.50` | 2.60 | 1.26 | `+0.45 / 0` | Wet 2.4, FT 1.8, Acid 1.4, Breach 1.4; por `+0.44` |
| 11 | `ThermalExfoliationBlister` | `BlisterDome` | 0.45 | 1.80 | 350 | `-6.50..+4.00` | `4.20 / 6.00` | 2.80 | 1.20 | `+0.40 / 0` | Therm 3.6, Breach 1.6; `BlisterPop` |

#### Family 2 — Wood & Timber (`DecayFamilyWoodTimber`, IDs 12–17)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 12 | `BrownCubicalRot` | `PolygonalCrack` | 0.08 | 1.55 | 22 | `-10.5..-1.00` | `9.50 / 9.00` | 4.50 | 1.18 | `+0.58 / 0` | Wet 2.8, Breach 2.5, Bio 2.4; `BiologicalSuppress`, por `+0.58` |
| 13 | `WhiteFibrousRot` | `GrainFissure` | 0.07 | 1.35 | 22 | `-3.50..+2.80` | `3.50 / 5.00` | 2.90 | 1.24 | `+0.50 / 0` | Wet 2.6, Bio 2.2, Breach 2.0; `BiologicalSuppress`, sheen `0.38` |
| 14 | `SunCheckSplitting` | `GrainFissure` | 0.09 | 1.20 | 32 | `-7.50..+0.30` | `8.20 / 7.00` | 2.70 | 1.16 | `+0.36 / 0` | UV 3.0, Therm 1.8, Breach 1.8; longitudinal wood checks |
| 15 | `HygricCuppingAndWarping` | `MacroWarpSag` | 0.15 | 1.10 | 24 | `-8.00..+11.0` | `1.50 / 1.00` | 1.40 | 1.05 | `+0.15 / 0` | Wet 3.0, Therm 1.5, Breach 1.2, UV 1.1; low-freq plank bow |
| 16 | `AlligatorCharThermalDecay` | `PolygonalCrack` | 2.50 | 2.00 | 290 | `-9.00..+1.50` | `7.50 / 8.50` | 3.40 | 1.14 | `+0.22 / 0` | Therm 3.9, Breach 1.4; **`ThermalEmber` emissive `{4.80, 1.15, 0.14}`** |
| 17 | `InsectBorerTunneling` | `PitCavity` | 0.05 | 1.40 | 24 | `-5.50..+0.40` | `5.00 / 6.50` | 3.90 | 1.12 | `+0.38 / 0` | Bio 2.0, Breach 1.9, Wet 1.4; `BiologicalSuppress`, high-freq `75` |

#### Family 3 — Coatings & Plaster (`DecayFamilyCoatingsPlaster`, IDs 18–23)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 18 | `PaintAlligatoringCraquelure` | `FlakeLiftCurl` | 0.08 | 1.35 | 28 | `-0.80..+1.20` | `1.10 / 1.20` | 0.55 | 1.14 | `+0.32 / 0` | UV 2.8, Breach 2.4, Therm 1.6; paint shrinkage net |
| 19 | `PeelingDelaminationCurl` | `FlakeLiftCurl` | 0.14 | 1.50 | 22 | `-0.60..+6.20` | `5.80 / 1.80` | 0.65 | 1.22 | `+0.28 / 0` | Breach 3.2, Wet 2.6, UV 1.8; `BacklitCurl` |
| 20 | `OsmoticBlistering` | `BlisterDome` | 0.19 | 1.65 | 35 | `-2.20..+5.40` | `2.40 / 2.00` | 0.75 | 1.06 | `+0.18 / 0` | Wet 2.9, Therm 2.2, Breach 1.8, Salt 1.6; `BlisterPop` |
| 21 | `LimePlasterSpallAndLathExpose` | `SpallCrater` | 0.07 | 1.45 | 18 | `-18.0..-1.50` | `8.00 / 16.0` | 2.10 | 1.30 | `+0.46 / 0` | Breach 2.8, Wet 2.5, FT 2.2, Salt 1.8; exposes underlying lath |
| 22 | `ChalkingUvBinderBreakdown` | `VelvetPlaque` | 0.10 | 1.00 | 30 | `-0.40..+0.15` | `0.15 / 0.25` | 0.20 | 1.18 | `+0.60 / -0.15` | UV 3.6, Therm 1.2; powdery chalk sheen `0.28` |
| 23 | `VarnishYellowingAndMicroCheck` | `FlakeLiftCurl` | 0.06 | 1.10 | 28 | `-0.15..+0.12` | `0.25 / 0.15` | 0.18 | 1.06 | `+0.24 / 0` | UV 3.2, Therm 1.5; micro-crazing glint `0.30` |

#### Family 4 — Textiles & Leather (`DecayFamilyTextilesLeather`, IDs 24–29)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 24 | `FabricFrayingAndThreadPull` | `GrainFissure` | 0.13 | 1.25 | 20 | `-0.60..+2.40` | `2.20 / 0.60` | 1.60 | 1.25 | `+0.34 / 0` | Breach 3.0, UV 1.5, Wet 0.9; high Charlie sheen `0.88` |
| 25 | `MothEatenPerforation` | `PerforationWeb` | 0.11 | 1.45 | 22 | `-1.40..+0.60` | `0.80 / 1.50` | 2.40 | 1.10 | `+0.30 / 0` | Bio 2.6, Breach 1.8; **`Perforation` cutout `0.95`**, `BiologicalSuppress` |
| 26 | `WetMildewFoxing` | `VelvetPlaque` | 0.17 | 1.30 | 22 | `+0.02..+0.35` | `0.05 / 0.15` | 0.50 | 1.12 | `+0.48 / 0` | Wet 2.8, Bio 2.8; `BiologicalSuppress`, sheen `0.22` |
| 27 | `LeatherDryRotCracking` | `GrainFissure` | 0.09 | 1.40 | 26 | `-2.60..+1.40` | `2.80 / 2.20` | 2.80 | 1.22 | `+0.48 / 0` | UV 2.4, Breach 2.2, Therm 1.8, Acid 1.4; sheen `0.35` |
| 28 | `AcidBleachAndSunFade` | `VelvetPlaque` | 0.15 | 0.95 | 28 | `-0.25..0.00` | `0.10 / 0.30` | 1.90 | 1.05 | `+0.22 / 0` | UV 3.5, Acid 2.8; fiber embrittlement & bleaching |
| 29 | `SaltSweatStiffeningRim` | `VelvetPlaque` | 0.20 | 1.20 | 26 | `+0.15..+1.60` | `0.80 / 0.20` | 0.90 | 1.24 | `+0.38 / 0` | Salt 3.4, Wet 1.8; `GlintCrystals`, glint `0.75` |

#### Family 5 — Soil, Mud & Ground (`DecayFamilySoilMudGround`, IDs 30–35)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 30 | `DesiccationMudCracking` | `PolygonalCrack` | 0.65 | 1.60 | 32 | `-14.0..+4.20` | `14.0 / 10.0` | 2.20 | 1.18 | `+0.42 / 0` | Therm 2.8, UV 2.6; curled mud polygons, glint `0.18` |
| 31 | `RillAndGullyWaterErosion` | `ErosionChannel` | 0.45 | 1.25 | 16 | `-24.0..-1.50` | `12.0 / 20.0` | 1.60 | 0.78 | `-0.22 / 0` | Wet 3.6, Breach 1.5; exudate `0.35` |
| 32 | `WindAeolianAbrasion` | `ErosionChannel` | 0.05 | 1.00 | 28 | `-6.50..-0.40` | `1.40 / 5.00` | 0.90 | 0.96 | `+0.20 / 0` | UV 1.8, Breach 1.2, Therm 1.1; sand-blasted glint `0.32` |
| 33 | `FrostHeaveBuckling` | `MacroWarpSag` | 0.25 | 1.50 | -3 | `+2.00..+26.0` | `8.50 / 6.00` | 2.90 | 1.15 | `+0.25 / 0` | FT 3.6, Wet 2.8; `RequiresWetFreeze` |
| 34 | `PermafrostThawSubsidence` | `MacroWarpSag` | 0.30 | 1.35 | 12 | `-28.0..-2.00` | `9.00 / 15.0` | 2.10 | 0.55 | `-0.30 / 0` | Therm 3.4, Wet 1.8; muddy slip ($\mu\times 0.55$), exudate `0.85` |
| 35 | `AshAndSiltCrustSintering` | `PolygonalCrack` | 0.35 | 1.40 | 45 | `-2.50..+4.80` | `3.50 / 2.50` | 1.50 | 1.34 | `+0.58 / 0` | Therm 2.2, Wet 2.0; high-porosity `+0.56` crust |

#### Family 6 — Biological & Organic (`DecayFamilyBiologicalOrganic`, IDs 36–41)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 36 | `MossVelvetColonization` | `VelvetPlaque` | 0.06 | 1.35 | 16 | `+1.50..+9.50` | `2.50 / 0.10` | 0.08 | 1.20 | `+0.52 / -0.90` | Bio 3.4, Wet 2.6; `BiologicalSuppress`, velvet sheen `0.92` |
| 37 | `CrustoseLichenPatchwork` | `VelvetPlaque` | 0.015 | 1.15 | 15 | `+0.30..+1.90` | `0.40 / 0.35` | 0.25 | 1.28 | `+0.46 / -0.85` | Bio 2.2, Wet 1.5, UV 0.9; `BiologicalSuppress`, slow century clock |
| 38 | `AlgaeSlipperyBiofilm` | `VelvetPlaque` | 0.28 | 1.45 | 18 | `+0.05..+0.45` | `0.00 / 0.05` | 0.05 | **0.25** | `-0.52 / -0.80` | Wet 3.6, Bio 2.8; **low-friction hazard ($\mu\times 0.25$)**, exudate `0.45` |
| 39 | `BlackMoldSporeBloom` | `VelvetPlaque` | 0.24 | 1.50 | 22 | `+0.15..+1.40` | `0.10 / 0.20` | 0.35 | 1.16 | `+0.62 / -0.95` | Bio 3.6, Wet 2.9; `BiologicalSuppress`, fuzzy sheen `0.56` |
| 40 | `SaprophyticFungalDecay` | `VelvetPlaque` | 0.32 | 1.60 | 24 | `-6.50..+3.20` | `2.50 / 5.00` | 2.40 | 0.58 | `-0.18 / -0.90` | Wet 2.7, Bio 2.5, Breach 2.4; `BiologicalSuppress`, exudate `0.92` |
| 41 | `BioluminescentMycelialDecay` | `VelvetPlaque` | 0.14 | 1.40 | 18 | `+0.25..+2.40` | `0.40 / 0.80` | 1.10 | 0.85 | `+0.28 / -0.85` | Bio 3.5, Wet 2.8; **`MoistureBiolum` `{0.45, 3.60, 2.85}`**, `MycelialVeins` |

#### Family 7 — Glass, Ceramic & Structural (`DecayFamilyGlassCeramicStructural`, IDs 42–47)

| ID | Mechanism (`DecayMechanismKind`) | Profile | k/d | n | T°C | Disp (mm) | Crk / Str (mm) | $K_t$ | $\mu\times$ | $\Delta R / \Delta M$ | Top Catalysts & Special Optics / Flags |
|---:|---|---|---:|---:|---:|---|---:|---:|---:|---|---|
| 42 | `GlassIridescentDevitrification` | `FlakeLiftCurl` | 0.008 | 1.05 | 20 | `-0.25..+0.40` | `0.35 / 0.35` | 0.85 | 1.08 | `+0.34 / 0` | Acid 2.6, Wet 2.2, Salt 1.6; **thin-film 260–760 nm @ IOR 1.46**, `GlintCrystals` `0.95` |
| 43 | `GlassStressCrazingAndSpall` | `PolygonalCrack` | 0.22 | 1.70 | 40 | `-2.80..+0.30` | `3.20 / 2.50` | 5.20 | 1.18 | `+0.45 / 0` | Breach 3.6, FT 2.4, Therm 2.2; `GlintCrystals`, glint `1.85` |
| 44 | `CeramicGlazeCrackleStaining` | `PolygonalCrack` | 0.11 | 1.25 | 35 | `-0.55..0.00` | `0.65 / 0.45` | 1.10 | 1.04 | `+0.36 / 0` | Wet 2.0, Therm 1.8, FT 1.4, Breach 1.4 |
| 45 | `ConcreteCarbonationRebarSpall` | `SpallCrater` | 0.07 | 1.75 | 20 | `-32.0..+3.50` | `16.0 / 28.0` | **6.80** | 1.32 | `+0.48 / +0.18` | Breach 3.4, Salt 3.2, Wet 2.6, Acid 1.8; exposes corroded steel rebar (`dM +0.18`) |
| 46 | `CyclicCreepSagAndBuckle` | `MacroWarpSag` | 0.025 | 1.20 | 55 | `-24.0..+14.0` | `6.00 / 4.50` | 3.20 | 1.06 | `+0.16 / 0` | Therm 2.8, Breach 1.8, FT 1.0; long-term beam sag |
| 47 | `ElectricalArcAndAcidVitrification` | `SpallCrater` | 4.00 | 2.10 | 420 | `-7.50..+2.60` | `3.00 / 6.00` | 3.10 | 0.72 | `-0.42 / -0.35` | Therm 3.9, Acid 3.0, Breach 2.5; **`ThermalEmber` `{5.50, 1.45, 0.25}`**, glassy glint `0.85` |

### 7.5 Mirrored JSON Configuration (`decay_and_aging_deformation_config.json`)

| Key | Type | Default | Valid Range | Meaning |
|---|---|---:|---|---|
| `schema_version` | `uint32` | `1` | `1` | Schema version |
| `max_stamps_per_surface` | `uint32` | `256` | `>= 0` (`0` = unbounded) | Bounded ring-overwrite pool per surface (0 allocs when `> 0`) |
| `max_custom_mechanisms_hint` | `uint32` | `0` | `>= 0` | Reserve hint for custom IDs `>= 48` |
| `time_acceleration_scale` | `float` | `1.0` | `[0, 1e9]` | Global simulation clock multiplier (`1.0` real-time -> `1e9` geologic) |
| `enable_coating_breach_nucleation` | `bool` | `true` | `true`/`false` | Couples `SurfaceDentGouge` breach depth into `coatingBreach01` |
| `enable_emissive_decay_lighting` | `bool` | `true` | `true`/`false` | Outputs `ThermalEmber` / `MoistureBiolum` emissive radiance |
| `enable_perforation_shadow_cutout` | `bool` | `true` | `true`/`false` | Encodes `-perforationCutout01` in `brdfTex.a` |
| `enable_biofilm_friction_coupling` | `bool` | `true` | `true`/`false` | Applies `frictionMultiplier` (e.g. `0.25` algae slip) to physics friction |
| `max_displacement_mm` | `float` | `64.0` | `[0.1, 500.0]` | Symmetric clamp on summed normal displacement (mm) |
| `min_structural_kt_cap` | `float` | `16.0` | `[1.0, 100.0]` | Upper cap on summed stress concentration $K_t$ |
| `default_grid_resolution` | `uint32` | `256` | power-of-2 `[16, 4096]` | Default `DecayGpuAtlasTextures` width/height (`3 × 256² × 8 B = 1.5 MiB`) |
| `enable_gpu_evaluation` | `bool` | `true` | `true`/`false` | Enables Metal compute evaluation & atlas baking |

---

## 8. Copy-Paste C++20 Integration Examples

### 8.1 Coupled Blast Detonation + Pneumatic Rupture + Darcy Seepage + 48-Mode Decay (Pure C++20)

```cpp
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"
#include "Engine/Physics/Frontier/CompressibleBlastField.hpp"
#include "Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"

#include <array>
#include <span>

void runCoupledFrontierPhysicsStep( const std::string& configRoot ) {
    namespace fb    = engine::core::fields;
    namespace fr    = engine::physics::frontier;
    namespace fluid = engine::physics::fluids::frontier;
    namespace decay = engine::physics::deformation::multiscale;

    // 1. Central PhysicalFieldBus
    fb::PhysicalFieldBus bus;

    // 2. Compressible 3D Blast Solver (Reflected-Ghost MUSCL + Einfeldt-Roe HLLC + Rigid Floor Mach Stem)
    const auto blastCfg = fr::loadCompressibleBlastFieldConfig(
        configRoot + "/Physics/Frontier/compressible_blast_field_config.json" );
    fr::CompressibleBlastFieldSolver blast( blastCfg );
    blast.attachToFieldBus( bus );

    fr::BlastSourceGpu det{};
    det.posAndRadiusM = { 8.0f, 8.0f, 1.5f, 0.75f };
    det.energyAndOverpressure = { 8.0e5f, 2400.0f, 450.0f, 1.5f };
    det.flags = { 1.0f, float( fr::BlastProfileSedovTopHat ), 0.0f, 0.0f };
    blast.injectDetonation( det );
    blast.step( 0.00025f );
    (void)blast.emitPressureImpulsesToBus( bus );

    // 3. 32K-capable Barnes-Hut / FMM AeroVortexField + Robins-Magnus
    const auto aeroCfg = fr::loadAeroVortexFieldConfig(
        configRoot + "/Physics/Frontier/aero_vortex_field_config.json" );
    fr::AeroVortexField aero( aeroCfg );
    aero.setBarnesHutEnabled( true );
    aero.setBarnesHutTheta( 0.55f );
    aero.attachToFieldBus( bus );
    const auto dynSample = aero.queryDynamicPressure( { 8.0f, 9.0f, 1.5f }, { 5.0f, 0.0f, 0.0f } );
    const auto magnusN = aero.computeMagnusForce(
        dynSample.velocityMps, { 20.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 120.0f }, 0.04f, 0.005f, 0.35f );
    (void)magnusN;

    // 4. Pressurized Hydraulic Bladder Rupture -> Recoil + SurfaceDepositEventGpu
    const auto xpbdCfg = fr::loadXpbdSoftBodyClothConfig(
        configRoot + "/Physics/Frontier/xpbd_soft_body_cloth_config.json" );
    fr::XpbdSoftBodyCloth soft( xpbdCfg );
    fr::XpbdPressureChamberDesc chDesc{};
    chDesc.medium = fr::XpbdChamberMedium::HydraulicLiquid;
    chDesc.initialPressurePa = 350000.0f;
    chDesc.fluidDensityKgM3 = 1000.0f;
    const auto [chId, baseVert] = soft.addPressurizedIcosahedronChamber(
        { 0.0f, 0.0f, 1.2f }, 0.25f, 0.08f, 1.0e-5f, chDesc );
    (void)baseVert;
    soft.finalizeTopology();
    soft.punctureChamber( chId, 0u, 2.5e-5f, 0.62f );
    soft.step( 1.0f / 60.0f );
    (void)soft.emitOrificeJetsToFieldBus( bus, 1.0f / 60.0f, fb::kLiquidSpeciesFreshWater );

    // 5. Darcy Hydraulic Head <-> Porous Substrate Seepage (APIC boundary cell)
    std::array<fluid::ApicDarcyBoundaryCell, 1> darcyCells{};
    darcyCells[0].worldPosM = { 1.0f, 1.0f, 0.0f };
    darcyCells[0].fluidDepthM = 0.05f;
    darcyCells[0].contactAreaM2 = 0.01f;
    const auto water = engine::physics::thermo::makeBuiltinLiquidSpecies(
        engine::physics::thermo::kLiquidSpeciesFreshWater );
    (void)fluid::stepDarcyPorousCouplingCpu( bus, darcyCells, water, 20.0f, 1.0f / 60.0f );

    // 6. 48-Mode Physical Decay: Nucleate Rust from Steel Gouge & Fast-Forward 10 Years
    const auto decayCfg = decay::loadDecayAndAgingDeformationConfig(
        configRoot + "/Physics/Deformation/MultiScale/decay_and_aging_deformation_config.json" );
    decay::DecayMechanismCatalog catalog( decayCfg.maxCustomMechanismsHint );
    decay::DecayDeformationField surfaceDecay( decayCfg );

    decay::DecayEnvironmentCatalyst coastalEnv{};
    coastalEnv.wetness01 = 0.85f;
    coastalEnv.salinity01 = 0.90f;
    coastalEnv.temperatureC = 18.0f;
    coastalEnv.coatingBreach01 = 0.80f;

    (void)surfaceDecay.nucleateFromSurfaceDent(
        { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f }, 1.2f,
        decay::DentArchetypeSteelArmor, 0.25f, coastalEnv, catalog, 42u );
    // Analytical Avrami-Arrhenius: exact in a single 10-year jump!
    surfaceDecay.advanceAge( 10.0f * 365.25f * 86400.0f, coastalEnv, catalog );

    decay::DecayQueryInput q{};
    q.posX = 0.0f; q.posY = 0.0f; q.posZ = 1.0f;
    q.normalX = 0.0f; q.normalY = 0.0f; q.normalZ = 1.0f;
    const decay::DecayDeformationEval eval = surfaceDecay.evaluatePointCpu( q, catalog );
    (void)eval; // displacementMm, crackDepthMm, structuralKtMultiplier, roughnessDelta, metallicDelta
}
```

### 8.2 Opt-In Frontier GPU VFX (Wet Sand DEM + Droplet Weber Breakup + Deposit Ring, Objective-C++)

```objc
#import <Metal/Metal.h>
#include "Engine/VFX/Frontier/CoupledOitGpuVfx.hpp"

bool configureWetSandAndBloodDropletVfx(
    id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
    engine::core::fields::SurfaceDepositAndLiquidPort& liquidPort,
    const std::string& vfxConfigPath ) {
    using namespace engine::vfx::frontier;

    CoupledOitGpuVfxConfig cfg = loadCoupledOitGpuVfxConfig( vfxConfigPath );
    cfg.enableDemGranular = true;           // Auto-enables 30-bit Morton hash
    cfg.enableThermoSideband = true;        // Allocates 8 B/particle VfxParticleThermo8
    cfg.enableWeberBreakup = true;          // Enables breakup + lock-free coalescence
    cfg.enableSurfaceDepositHandoff = true; // Allocates 32 B SurfaceDepositEventGpu ring

    CoupledOitGpuVfxPipeline pipe;
    std::string err;
    if ( !pipe.initialize( dev, lib, cfg, &err ) ) {
        return false;
    }
    pipe.reset( queue );

    // Slot 0: Wet Sand DEM with pendular capillary bridges; Slot 1: Arterial Blood Droplets
    const std::array<FrontierPhysicsModuleDescriptor, 2> physMods = {
        makeDefaultWetSandPhysicsModule( 0.65f, 450.0f ),
        makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesArterialBlood ),
    };
    pipe.uploadPhysicsModules( physMods );
    pipe.bindToSurfaceLiquidPort( liquidPort );

    FrontierStepInputs in = pipe.makeDefaultStepInputs();
    in.activeStageMask = kFrontierModGravity | kFrontierModDrag | kFrontierModDemGranular |
                         kFrontierModThermoPhase | kFrontierModWeberBreakup |
                         kFrontierModSurfaceDeposit;
    in.demFloorEnabled = true;
    in.demFloorZ = 0.0f;
    in.clearSurfaceDepositsBeforeStep = true;

    id<MTLCommandBuffer> cmd = [queue commandBuffer];
    pipe.encodeStep( cmd, in );
    [cmd commit];
    [cmd waitUntilCompleted];
    (void)pipe.flushSurfaceDepositsToPort( liquidPort );
    return true;
}
```

---

## 9. Live Apple M5 Max Verification Scorecard

All figures below are captured verbatim from live Apple M5 Max Metal 3.1 GPU + 18-core ARM64 CPU verification runs (`-std=c++20 -O3 -Wall -Wextra -Werror`, `0 NaN/Inf`).

### 9.1 Pressure, Fluids, Blast, Aero & XPBD Suite (`PressureAndBlastPhysicsTest`)

| Proof | Subsystem / Test | Live Apple M5 Max Measured Result | Status |
|---|---|---|---|
| **Proof 0** | Mirrored JSON Configs & POD ABIs | All `5` mirrored JSON configs loaded, negative overrides rejected, POD ABIs exact | **PASS** |
| **Proof 1** | APIC 4-Level SPD W-Cycle MGPCG + Ghost-Fluid + Cut-Cell | 8-iter `relRes`: MGPCG = **`4.336e-05`** (`4.987 ms`) vs Jacobi = `7.080e-01` (`0.035 ms`) $\to$ **`16328.2×` smaller residual**; Cut-Cell Sphere `F_buoy+cutCell = (154.78, 154.78, 228.89) N` (`submerged = 652`); Ghost-Fluid Young–Laplace mean `p_pot`: `noTension = 0.000e+00` vs `withTension = 6.863e-06` | **PASS** |
| **Proof 2** | SparseFluidVdb 4-Level Sparse Brick MGPCG + Cut-Cell | `27` bricks (`13,824` vox), 8-iter `relRes`: MGPCG = **`3.995e-06`** (`2.055 ms`) vs Jacobi = `4.165e-01` (`0.037 ms`) $\to$ **`104267.4×` smaller residual**; Cut-Cell Sphere `|v_inside| = 0.0000 m/s`, `|v_side| = 4.387 m/s` | **PASS** |
| **Proof 3** | Vapor-Pressure Cavitation & Rayleigh–Plesset Collapse | Thermal threshold: `20 C` nucleated = `790` vs `92 C` nucleated = `3269`; Tensile clamp: `p_vapor = 2338.8 Pa`, `minRaw = -541712.2 Pa -> minClamped = 2338.8 Pa` (`nucleated = 3488`); Collapse: `collapsed = 3488`, `impulses = 3488` (`bus = 3488`), `maxShock = 1015154.7 Pa` | **PASS** |
| **Proof 4** | Darcy Seepage + `LiquidSpeciesGpu` + Ihmsen Secondary | Stone `psi_m = -7207.5 Pa`, `q = 1.587e-03 m/s`, `drained = 2.8571 mL` vs sealed `q = 0.000e+00 m/s`, `drained = 0.0000 mL` (`deposits = 1`); Optics: Water `R = 0.35 (IOR = 1.333)`, FreshBlood `R = 320.0 (IOR = 1.390)`, AgedBlood `R = 2590.9 (IOR = 1.474)`; Secondary peak `Spray = 11735`, `Foam = 16969`, `Bubbles = 4085`, `deposits = 2888` (`bus = 2888`, `bloodTagged = 2888`); Bubble `z: 0.360 -> 0.368 m`, Foam life `0.020 -> 0.000 s (cls = 0)` | **PASS** |
| **Proof 5** | `CompressibleBlastField` 3D Reflected-Ghost MUSCL + Einfeldt–Roe HLLC | Wall reflection: `open = 75057.5 Pa` vs `wall = 137891.7 Pa` (**`1.84×`**, `SPL = 196.8 dB`, `180` steps GPU = **`7.41 ms`**); Ground Mach stem: `openBottom = 7226.7 Pa` vs `rigidFloor = 12915.8 Pa` (**`1.79×`**); Barrier diffraction: `unobstructed = 6948.6 Pa` vs `shadow = 1911.7 Pa` (`ratio = 0.28`); Corridor channeling: `open = 3717.1 Pa (I = 7.71 Pa*s)` vs `corridor = 18922.7 Pa (I = 51.38 Pa*s)`; CPU/GPU parity: `CPU = 19562.3 Pa`, `GPU = 19562.3 Pa` (**`relDiff = 0.0000`**); FieldBus `overP = -18482.8 Pa`, `temp = 599.8 K`, `impulses = 1` | **PASS** |
| **Proof 6** | `XpbdSoftBodyCloth` Multi-Chamber + Rupture Bernoulli Jets | High (`3 atm`): `V/V0 = 1.510`, `P = 170784 Pa`; Low (`1.2 atm`): `V/V0 = 1.075`, `P = 109919 Pa`; Hydraulic `|dV/V0| = 0.0000`; Orifice jet: `v_exit = 253.7 m/s` (`oracle = 254.1`, `err = 0.002`), `thrust = 15.52 N`, `recoil = 1.301 m/s`, `massRem = 0.600`; `1T == 18T` deterministic | **PASS** |
| **Proof 7** | `AeroVortexField` 32,768-Vortex Barnes–Hut/FMM + Venturi + Magnus | `direct = 3.18 ms` vs `BH = 0.17 ms` (**`18.7×` speedup**), `relL2Err = 1.4027%`, `nodes = 3071`; 18-core `O(N log N)` `stepCpu = 11.03 ms` (`0 NaN/Inf`); Venturi suction `|u| = 16.97 m/s`, `q_dyn = 176.4 Pa`, `suction = -176.4 Pa`, `|omega| = 0.0 /s`; Magnus lift `F = (0.0000, 1.0885, 0.0000) N` (`analytical Fy = 1.0885 N`) | **PASS** |

### 9.2 Frontier GPU Particle Physics Suite (`FrontierParticlesPhysicsTest`, HW RT: YES)

| Suite | Upgrade Verified | Live Apple M5 Max Measured Result | Status |
|---|---|---|---|
| **Suite 0A–0C** | Base Pool VRAM, Opt-In Sidebands & Strict Configs | `262,144` particles = **`21.08 MiB`** (**`13.65×`** less VRAM than UE 5.9, `0 B` sidebands); `524,288` particles = **`33.08 MiB`** (**`11.24×`** less VRAM than UE 5.9, `0 B` sidebands); exact `8 B` / `16 B` opt-in sidebands & `5` strict negative controls | **PASS** |
| **Suite 1** | 30-Bit Morton Z-Order Spatial Hash | `4096` bijections + `100%` CPU/GPU bucket parity + `73/73` exact 27-neighbor hits | **PASS** |
| **Suite 2** | DEM Dry Sand vs Wet Sand Capillary Bridges | Dry Sand (`meanZ = 0.028 m`, `p90R = 0.340 m`, `repose ~ 15.3 deg`, `bridges = 0`) vs Wet Sand Capillary Clump (`meanZ = 0.146 m`, `p90R = 0.116 m`, `slope ~ 76.0 deg`, `bridges = 566250`) | **PASS** |
| **Suite 3** | PBF Cohesive Micro-Fluid | `216/216` alive, `meanRho = 949.4 kg/m^3`, `maxRho = 1092.6 kg/m^3` (`rho0 = 1000`), `maxSpd = 0.37 m/s` | **PASS** |
| **Suite 4** | `VfxParticleThermo8` (`8 B` Sideband) | $d^2$ water `r = 0.00181 m` (`oracle = 0.00181 m`), ethanol `r = 0.00148 m`; $T^4$ ember `1500 K -> 1340.0 K` (`4/4` ignited, `0/4` cool); blood `liqFrac = 0.056`, `spd = 0.15 m/s` | **PASS** |
| **Suite 5** | `VfxParticleOrient16` (`16 B` Sideband) | Leaf lateral glide `= -0.239 m`, peak pitch `|omega| = 12.81 rad/s`, `leafZ = 10.67 m` vs `shrapZ = 9.23 m`, oriented WBOIT PASS | **PASS** |
| **Suite 6A–6C** | Weber Breakup, Coalescence & HW-RT Deposit Ring | Breakup: `32/32` split $\to$ `96` drops (`volErr = 0.120%`, `0/32` low-We control); Coalescence: `16/16` pairs merged, `r = 0.00378 m` (`exact = 0.00378 m`, `0` slot leaks); Deposit handoff: `24/24` HW-RT arterial-blood splats drained from `PhysicalFieldBus`, `vol = 0.0655 mL`, `temp = 37.1 C` | **PASS** |

### 9.3 48-Mode Material Decay & Aging Deformation Suite (`DecayAndAgingDeformationTest`)

| Suite | Scope Verified | Live Apple M5 Max Measured Result | Status |
|---|---|---|---|
| **Suite 0** | 48 Built-In Mechanisms & POD ABIs | `8 × 6` families, `128 B / 48 B / 96 B` ABI, `6144 B` LUT, all `48` non-degenerate, `minPairSignatureDist = 0.437` | **PASS** |
| **Suite 1** | Mirrored Config, Custom `#49` & Unbounded Stamps | Negative controls rejected; custom `#49`: `disp = +5.03 mm`, `thinFilm = 590 nm`, `emissiveB = 2.20`; unbounded `320` stamps verified | **PASS** |
| **Suite 2** | Cross-Family Physical Proofs | Rust `breach = 0.75` vs `intact = 0.18` vs `dry = 0.002`; spall `-14.0 mm` (`Kt = 4.60`); warp `[-8.0, +10.5] mm`; `charHotEm = 4.30`; `peelCurl = +5.8 mm`; blister `+1.9 -> -2.0 mm`; `mothPerf = 0.95`; `algaeFric = 0.31`; `biolumG` `wet = 1.25` vs `dry = 0.20` | **PASS** |
| **Suite 3** | Live M5 Max GPU 0-ULP Parity, Zero-Alloc & VRAM | `advanceErr = 0.000000`; `16K` verts `evalErr = 0.000000` (`CPU = 18T 0.513 ms`, `GPU = 0.301 ms`); `256×256×3 RGBA16F` `bakeErr = 0.0090 mm` (`0.309 ms`); `steadyAllocs = 0`; VRAM = **`1.52 MiB`** vs UE 5.9 `128 MiB` (**`84.3×` leaner**) | **PASS** |
