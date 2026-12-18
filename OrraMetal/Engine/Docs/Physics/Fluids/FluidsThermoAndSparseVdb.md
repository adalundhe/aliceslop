# OrraMetal Physics Manual — Fluids, Thermodynamics, Sparse VDB Combustion, APIC/FLIP Liquid & FFT Ocean

> **Document Class:** AAA Studio Reference Manual & GPU/CPU ABI Specification  
> **Scope:** `FluidGasCompute`, `Thermo/*`, `SparseFluidVdb`, `ApicFlipLiquid`, `OceanSpectrumCoupler`, and Buoyancy/SWE Coupling  
> **Target Platform:** Apple Silicon M5 Max (40-Core Metal GPU, 18-Core ARM64 NEON CPU, Unified Memory)  
> **Source Root:** `OrraMetal/Engine/Physics/{Fluids,Thermo}/` & `OrraMetal/Engine/Config/Physics/{Fluids,Thermo}/`

---

## Table of Contents

1. [System Architecture, Domain Ownership & Selection Decision Tree](#1-system-architecture-domain-ownership--selection-decision-tree)
2. [`FluidGasCompute` — Unified GPU SWE, 3D Multigrid Air, Lagrangian Particles & Garment XPBD](#2-fluidgascompute--unified-gpu-swe-3d-multigrid-air-lagrangian-particles--garment-xpbd)
3. [`Thermo/*` — IAPWS Water Equations, Liquid Properties, Phase-Change Enthalpy, Condensation & Wave Modes](#3-thermo--iapws-water-equations-liquid-properties-phase-change-enthalpy-condensation--wave-modes)
4. [Frontier `SparseFluidVdb` — Sparse 8³ Brick 3D VDB Gas, BFECC & Reactive Combustion/Steam](#4-frontier-sparsefluidvdb--sparse-8-brick-3d-vdb-gas-bfecc--reactive-combustionsteam)
5. [Frontier `ApicFlipLiquid` — 32 B/Particle 3D APIC/FLIP Free-Surface Liquid & Curvature-Flow Optics](#5-frontier-apicflipliquid--32-bparticle-3d-apicflip-free-surface-liquid--curvature-flow-optics)
6. [Frontier `OceanSpectrumCoupler` — Multi-Cascade JONSWAP/TMA Stockham GPU FFT & Shoreline/Buoyancy Coupling](#6-frontier-oceanspectrumcoupler--multi-cascade-jonswaptma-stockham-gpu-fft--shorelinebuoyancy-coupling)
7. [Apple M5 Max Performance Budgets, Roofline & UE 5.9 VRAM Scorecard](#7-apple-m5-max-performance-budgets-roofline--ue-59-vram-scorecard)
8. [Production Troubleshooting Playbook & Live Disk Audit Log](#8-production-troubleshooting-playbook--live-disk-audit-log)
9. [Complete Host Metal Integration Cookbook, Full `Thermo/*` API Reference & CI Verification Matrix](#9-complete-host-metal-integration-cookbook-full-thermo-api-reference--ci-verification-matrix)

---

## 1. System Architecture, Domain Ownership & Selection Decision Tree

OrraMetal splits fluid mechanics and physical chemistry into **five specialized, composable GPU/CPU engines** rather than routing every wet, gaseous, or thermal phenomenon through a single monolithic grid. Every subsystem maintains a strict shared **C++20 ↔ Metal Shading Language (MSL)** binary ABI verified by `static_assert(sizeof(...))` and strict JSON configuration validation (`engine::core::ConfigReader::finishStrict()`).

### 1.1 Subsystem Ownership Matrix

| Subsystem | Live Disk Files | C++ Namespace | Core Physical Model | Primary Target Workload |
|---|---|---|---|---|
| **Core Multiphase GPU Suite (`FluidGasCompute`)** | `Engine/Physics/Fluids/FluidGasCompute.{hpp,metal}`<br>`Engine/Config/Physics/Fluids/fluid_gas_compute_config.json` | `engine::physics::fluids` | 2D Well-Balanced Kurganov–Tadmor SWE + Darcy pore film; 3D `64×64×16` MAC Navier–Stokes with 3-level Geometric Multigrid; 131K SoA Lagrangian particles; ≤1024-node SRAM XPBD cloth | Street rain films, puddles, gutters, splash events, broad courtyard smoke/wind wakes, moving-body drafts, raindrop/spray particles, wet garment hems |
| **Physical Chemistry & Thermo (`Thermo/*`)** | `Engine/Physics/Thermo/{WaterEquation,LiquidProperties,LiquidCondition,Enthalpy,Condensation,WaveModes}.hpp`, `Engine/Physics/Thermo/CloudSample.h`<br>`Engine/Config/Physics/Thermo/{condensation,liquid_properties}_config.json` | `engine::physics::thermo`<br>`::ordinary`, `::moist`, `::modes`, `::enthalpy`, `::catalog`, `::fills` | IAPWS SR6-08 & SR1-86 water EOS; 6-liquid catalog + UNESCO 44 freezing; extensive `Charge` conservation (ice/brine/boil/evaporate); pole-free WMO+IAPWS condensation; Ghahraman & Bene (2023) viscous wave modes; dual C++/Metal `CloudSample` temperature-history quadrature | Exact thermodynamic ground truth for density, viscosity, surface tension, latent heat, dew-point condensation plumes, freezing/boiling vessels, ripple dispersion, and continuous-release cloud temperature history |
| **Sparse 3D VDB Gas & Combustion (`SparseFluidVdb`)** | `Engine/Physics/Fluids/Frontier/SparseFluidVdb.{h,hpp,metal}`<br>`Engine/Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json` | `engine::physics::fluids::frontier` | Sparse `8×8×8` brick pool (`8 KiB/brick` canonical, `0 B` empty); fused dual-field 2nd-order BFECC; Arrhenius fire + water-to-steam flash quenching; 6 KiB SRAM tiled Red-Black SOR; radiant heat probes | Open-world bonfires, burning wagons, steam vents, water-quenched explosions, `ThermomechanicalPhase` radiant/convective heating across `256×256×128+` virtual worlds |
| **3D APIC/FLIP Liquid (`ApicFlipLiquid`)** | `Engine/Physics/Fluids/Frontier/ApicFlipLiquid.{h,hpp,metal}`<br>`Engine/Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json` | `engine::physics::fluids::frontier` | 32 B/particle dynamic-scaled affine APIC/FLIP (`99.75%`+ angular momentum conservation); multi-phase (Water/Oil/Honey/Mud); Brackbill CSF curvature + wetting; two-way SDF rigid buoyancy/drag; screen-space narrow-band bilateral curvature-flow smoother + Beer–Lambert optics | Pouring waterfalls over 3D ledges, splashing basins, viscous honey/mud/oil mixing, small-scale droplets & refractive optical fluid rendering |
| **Multi-Cascade GPU FFT Ocean (`OceanSpectrumCoupler`)** | `Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.{h,hpp,metal}`<br>`Engine/Config/Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json` | `engine::physics::fluids::frontier` | Multi-cascade JONSWAP + TMA directional spectra; dynamic-SRAM Radix-2 Stockham 2D IFFT (4 Hermitian channels → 8 real fields); exact analytical normals & crest Jacobian $J$; McCowan shoreline breaking & bathymetry refraction; CPU/GPU bit-consistent `sampleOceanSurface` | Infinite deep-water swell & near chop, breaking surf whitecaps, SWE coastal momentum handoff, ship/hull buoyancy queries via `MeshSdfBuoyancyCollider` |

---

### 1.2 Engineering Decision Tree: Selecting the Right Fluid/Continuum Subsystem

```mermaid
flowchart TD
    Start["Start: Identify Fluid or Thermal Phenomenon"] --> Q1{"Is this a thermodynamic state query,\nphase change, or ripple dispersion?"}
    Q1 -->|Yes| Thermo["Use Thermo/* (CPU / ARM64 NEON)\nWaterEquation, LiquidProperties, Enthalpy,\nCondensation, WaveModes"]
    Q1 -->|No| Q2{"Is the medium an open sea,\nlarge harbor, or breaking coastline?"}
    Q2 -->|Yes| Ocean["Use OceanSpectrumCoupler\n(JONSWAP/TMA GPU Stockham FFT)"]
    Ocean --> Q2b{"Need ship buoyancy or\nbeach run-up?"}
    Q2b -->|Ship / Hull| Buoy["Query sampleOceanSurface on CPU\n-> MeshSdfBuoyancyCollider"]
    Q2b -->|Shoreline Run-up| SweCouple["Bind oceanCoupleToSweBoundary\n-> FluidGasCompute SWE Strip"]
    Q2 -->|No| Q3{"Is the fluid a thin surface film,\npuddle, gutter, or shallow flood?"}
    Q3 -->|Yes| Swe["Use FluidGasCompute Part A\n(Tiled 8x8 Kurganov-Tadmor SWE + Darcy Film)"]
    Q3 -->|No| Q4{"Is it a 3D free-surface liquid\n(pouring, splashing, droplets, multi-phase)?"}
    Q4 -->|Yes| Apic["Use ApicFlipLiquid\n(32 B/p APIC/FLIP + CSF + Curvature-Flow Optics)"]
    Q4 -->|No| Q5{"Is it reactive 3D fire, dense steam,\nor sparse open-world smoke (> 64^3)?"}
    Q5 -->|Yes| Vdb["Use SparseFluidVdb\n(8^3 Sparse Bricks + BFECC + Arrhenius + Quench)"]
    Q5 -->|No| Q6{"Is it coarse courtyard wind wake\n(64x64x16) driving particles/garments?"}
    Q6 -->|Yes| Air["Use FluidGasCompute Part B + C\n(3-Level MG Air NS + 131K Particles + SRAM XPBD)"]
    Q6 -->|No| Alt["Check Physics/Frontier/ContinuumSoftBodyAndAero.md\n(MpmContinuum for snow/sand/mud/clay,\nAeroVortexField for Mach-343 blasts/sword wakes)"]
```

---

### 1.3 Cross-Subsystem Coupling Architecture

```mermaid
flowchart LR
    subgraph ThermoCPU["Thermo/* (CPU / NEON64 / NEON32)"]
        WE["WaterEquation\nIAPWS SR6-08 / SR1-86"]
        LP["LiquidProperties\n6-Fluid Catalog & UNESCO 44"]
        EN["Enthalpy\nCharge / Brine / Boil / Evap"]
        CO["Condensation\nWMO+IAPWS Pole-Free Newton"]
        WM["WaveModes\nGhahraman & Bene Dispersion"]
        WE --> LP --> EN
    end

    subgraph CoreGPU["FluidGasCompute (Metal GPU)"]
        SWE["Part A: Tiled 8x8 SWE\nKT Flux + Darcy + FoamSplashEvent"]
        AIR["Part B: 64x64x16 Air NS\n3-Level MG + WakeForceFeedback"]
        PAR["Part C: 131K SoA Particles\nSIMD Compaction -> Indirect Draw"]
        GAR["Part C: SRAM XPBD Garment\n<=1024 Nodes + Wet Hem 4x Drag"]
        SWE -->|sweHeightTex| PAR
        SWE -->|sweHeightTex| GAR
        SWE -->|FoamSplashEvent| PAR
        AIR -->|airVelocityTex| PAR
        AIR -->|airVelocityTex| GAR
    end

    subgraph FrontierFluids["Frontier Fluids (Metal GPU + Shared CPU ABI)"]
        VDB["SparseFluidVdb\n8^3 Bricks + BFECC + Arrhenius"]
        APIC["ApicFlipLiquid\n32 B/p APIC/FLIP + CSF + Optics"]
        OCN["OceanSpectrumCoupler\n2x256^2 Stockham FFT + Jacobian"]
    end

    subgraph ExternalCouplers["Downstream Engine Consumers"]
        TM["ThermomechanicalPhase\nThermoEnvForcing (W/m^2)"]
        RIG["Rigid Physics & Buoyancy\nMeshSdfBuoyancyCollider"]
        REN["Optics & Rendering\nSpectralCaustics / HybridReflections"]
    end

    LP -.->|Physical rho, nu, sigma| SWE
    LP -.->|Physical rho, nu, sigma| APIC
    CO -.->|Condensed Vent Fraction| AIR
    VDB -->|VdbRadiantHeatSample| TM
    APIC -->|ApicRigidFeedbackGpu| RIG
    APIC -->|NormalThickness + TransDepth| REN
    OCN -->|OceanSweBoundaryCell| SWE
    OCN -->|sampleOceanSurface CPU| RIG
    OCN -->|RGBA16F Cascades| REN
```

---

### 1.4 Coordinate System & Unit Discipline (Critical Pitfall Prevention)

All OrraMetal physics subsystems use a **right-handed Z-up coordinate system** (`+Z` is vertical upward; gravity accelerates in `-Z`), **EXCEPT** for unit-length conventions between legacy/rendering-adjacent fields in `FluidGasCompute` and pure SI meters in `Frontier` and `Thermo`:

| Subsystem | Position / Origin Units | Velocity Units | Depth / Height Units | Pressure / Stress Units | Temperature Units |
|---|---|---|---|---|---|
| `FluidGasCompute` — **SWE** (`SweParams`) | `dxM`, `wakeDepthTolM` in **meters (m)**; `originWorldCmX/Y`, `FoamSplashEvent.posWorldCmAndRadius`, `FluidReachBounds`, `FluidSpatialGridParams` in **centimeters (cm)** | `qx, qy` in **m²/s** (discharge); `FoamSplashEvent.velMpsAndIntensity` in **m/s** | `heightM`, `bedAndPorosity.x`, `poreAndSediment.x` in **meters (m)** | N/A (hydrostatic $\frac{1}{2}gh^2$) | N/A |
| `FluidGasCompute` — **Air NS** (`AirParams`) | `dxM`, `AirSource.posAndRadiusM`, `WakeBody.posAndRadiusM` in **meters (m)**; `originWorldCmX/Y/Z` in **cm** | `velIn/Out`, `ambientWind`, `WakeBody.vel` in **m/s** | Grid voxels `(64, 64, 16)` | Kinematic pressure proxy in `R32Float`; `WakeForceFeedback` in **milli-Newtons (mN)** (`1e-3 N`) | `dens.y` = excess $\Delta T$ in **Kelvin (K)** |
| `FluidGasCompute` — **Particles** (`ParticleParams`) | `posLife.xyz`, `floorZCm`, `airOrigin*Cm`, `sweOrigin*Cm` in **cm** (`pl.xyz += vel * 100 * dt`) | `velRadius.xyz` in **m/s** | `sweHeightTex.read().x` in **m** (multiplied by `100.f` in kernel!) | N/A | N/A |
| `FluidGasCompute` — **XPBD Garment** (`XpbdParams`) | `posInvMass.xyz`, `floorZM`, `airOrigin*M`, `sweOrigin*M`, `XpbdColliderSphere` in **meters (m)** | `velDrag.xyz` in **m/s** | `sweHeightTex.read().x` in **m** | Compliance $\alpha = 1/k$ (`m/N`) | N/A |
| `Thermo/*` | **SI meters (m)** (except `Dispersion::settle` uses **cm** and **cm/s**) | **m/s** | **m** | **Absolute Pascals (Pa)** (`101325.0 Pa` = 1 atm) | **Kelvin (K)** (except `Condensation.hpp` `moist` functions take **°C**) |
| `SparseFluidVdb` | **SI meters (m)** | **m/s** | Voxel `voxelDxM` (**m**) | Kinematic pressure in `scratch.x` (`float2`) | **Kelvin (K)** (`chem.y` = excess $\Delta T$ above `ambientTempK`) |
| `ApicFlipLiquid` | **SI meters (m)** | **m/s** | Cell `dxM` (**m**); screen depth `zView` (**m**) | Kinematic pressure in `gridPressureDiv.x`; `ApicRigidFeedbackGpu` in **mN** & **µN·s** | N/A (isothermal per-phase traits) |
| `OceanSpectrumCoupler` | **SI meters (m)** | `orbitalVelMps` (**m/s**), `sweFluxM2S` (**m²/s**) | `bathymetryDepthM` (**m**) | N/A | N/A |

> **Rule of Thumb:** Watch the **cm ↔ m** boundary inside `FluidGasCompute`! `SweParams::originWorldCmX/Y`, `ParticleParams` origins, and `FoamSplashEvent` positions are in **centimeters**, while `SweParams::dxM`, `XpbdParams`, `AirSource`, `WakeBody`, and all three Frontier fluid solvers operate strictly in **SI meters**.

---

## 2. `FluidGasCompute` — Unified GPU SWE, 3D Multigrid Air, Lagrangian Particles & Garment XPBD

**Files:**
- Shared CPU/GPU Header: `OrraMetal/Engine/Physics/Fluids/FluidGasCompute.hpp` (352 lines)
- Metal Compute Shaders: `OrraMetal/Engine/Physics/Fluids/FluidGasCompute.metal` (1,439 lines)
- Config Mirror: `OrraMetal/Engine/Config/Physics/Fluids/fluid_gas_compute_config.json` (24 lines)
- Verification Harness: `OrraMetal/tests/MaterialsFluidGasTest.mm`

Compile-time architectural constants defined in `engine::physics::fluids`:
- `SweTileSize = 8u` (`8×8` cells = 64 threads/threadgroup)
- `AirGridX = 64u`, `AirGridY = 64u`, `AirGridZ = 16u` (`65,536` voxels)
- `MaxParticles = 131072u`
- `MaxSpatialReaches = 32u`

---

### 2.1 Part A: Tiled SoA Shallow-Water + Pavement Film Solver & Spatial Reach Grid

#### 2.1.1 Mathematical Formulation

The 2D shallow-water system evolves conservative cell-averaged water depth $h$ (m) and volumetric discharge per unit width $\mathbf{q} = (q_x, q_y) = (h u, h v)$ (m²/s) over arbitrary static bed elevation $z_b(x,y)$ (m), with free-surface elevation $\eta = h + z_b$:

$$\frac{\partial h}{\partial t} + \nabla \cdot \mathbf{q} = R_{\text{rain}} - I_{\text{Darcy}}$$

$$\frac{\partial \mathbf{q}}{\partial t} + \nabla \cdot \left(\frac{\mathbf{q}\otimes\mathbf{q}}{h} + \frac{1}{2}gh^2 \mathbf{I}\right) = -gh\nabla z_b + \boldsymbol{\tau}_{\text{wind}} - \mathbf{S}_{\text{drag}}(\mathbf{q}, h) + h\mathbf{f}_{\text{vort}} - \frac{I_{\text{Darcy}}}{h_{\text{sup}}}\mathbf{q}$$

**1. Well-balanced Kurganov–Tadmor reconstruction** ($\texttt{computeKtFaceFlux}$)

Rotate the discharge into the local normal and tangent. The same solver handles both axes. Let $z$ denote bed elevation, $h$ mobile depth and $\eta=h+z$ free-surface elevation. Reconstruct both slopes. At a dry front, set both slopes to zero when any depth in the three-cell stencil is at or below the same $10^{-6}\,\text{m}$ threshold that clears momentum. On a wet stencil use

$$s_i(f)=\operatorname{minmod}(f_i-f_{i-1},f_{i+1}-f_i),\quad b_i=s_i(z),\quad \delta_i=\operatorname{clamp}\left(\tfrac12(s_i(\eta)-b_i),-h_i,h_i\right).$$

The two sides of a face have depths $d_L=h_L+\delta_L$ and $d_R=h_R-\delta_R$. A continuous linear bed has no step at the shared face, even if adjacent centres differ in elevation by several times the film depth. A ledge retains its discontinuity. Apply the hydrostatic cut to the remaining jump $J$.

$$J=z_R-z_L-\tfrac12(b_L+b_R),\qquad h_L^*=\max(0,d_L-\max(0,J)),\qquad h_R^*=\max(0,d_R-\max(0,-J)).$$

The velocity uses a regularized inverse depth near a dry boundary.

$$h^{-1}_{\text{reg}} = \begin{cases} 1/h & h > \varepsilon_h \\ h / (h^2 + \varepsilon_h^2) & h \le \varepsilon_h \end{cases},\qquad \varepsilon_h=10^{-6}\,\text{m}.$$

The central-upwind flux uses speeds $a^+ = \max(0, u_L + \sqrt{g h_L^*}, u_R + \sqrt{g h_R^*})$ and $a^- = \min(0, u_L - \sqrt{g h_L^*}, u_R - \sqrt{g h_R^*})$. Both cells apply the same limited mass flux.

$$|F_h| \le 0.24\,\frac{\Delta x}{\Delta t}\,h_{\text{donor}}$$

The pressure correction restores the depth on each side of the cut and splits the integrated bed force between the two faces of each cell.

$$F_{n,L}=F_n+\tfrac12g\left(d_L^2-(h_L^*)^2+h_L b_L\right),\quad F_{n,R}=F_n+\tfrac12g\left(d_R^2-(h_R^*)^2-h_R b_R\right).$$

At rest under a level surface, the two fluxes acting on a cell balance. For a resolved uniform film on a plane the pressure impulse before drag is $-g h\,s_i(\eta)\Delta t/\Delta x$. The common mass flux can move the film even where the centre-to-centre drop exceeds twice its depth.

The native Metal tests in `MaterialsFluidGasTest.mm` check signed pressure in eight directions, a 16 m closed lane over eight seconds, and actual cross-section transfer for 1 mm and 0.25 mm layers. They also fill one half of a dry lane with and without a raised sill at an internal tile boundary over four grid spacings. These are controlled solver experiments. The city’s pavement model resolves surveyed cross sections separately.

**2. Unified Isotropic Laminar-to-Manning Bed Resistance (`sweResist` & `sectionResist`):**  
The CPU and Metal implementations share `sweResist` in `FluidGasCompute.hpp`. The test compares discharge with a scalar residual solve over eight headings and eight depth and speed pairs for each bed treatment.

- **Laminar Poiseuille film factor:**
  $$\alpha_{\text{visc}} = \frac{h^2}{h^2 + 3\nu\Delta t}$$
- **Regime switch criterion:** Let $x = \frac{g n^2 (|\mathbf{q}|\,\alpha_{\text{visc}})}{3\nu}$. If $x^3 \le h$ (or $g n^2 \le 0$), laminar viscous drag dominates and $\mathbf{q}_{\text{new}} = \mathbf{q}\,\alpha_{\text{visc}}$.
- **Turbulent Manning quadratic closure:** Otherwise, solving $\mathbf{q}_{\text{new}}\left(1 + \frac{\Delta t\, g n^2 |\mathbf{q}_{\text{new}}|}{h^{7/3}}\right) = \mathbf{q}$ via the stable conjugate quadratic root gives:
  $$\mathbf{q}_{\text{new}} = \frac{2\mathbf{q}}{1 + \sqrt{1 + \frac{4\Delta t\, g n^2 |\mathbf{q}|}{h^{7/3}}}}$$
The supplied Manning coefficient $n=\max(0,\text{bedAndPorosity.y})$ is dimensioned in $\mathrm{s/m}^{1/3}$. A smooth bed with $n=0$ retains viscous drag. The Metal test covers coefficients 0, 0.005, 0.008 and a varied group from 0.009 to 0.06.
- **Cut Porous Section Resistance (`sectionResist`):** For narrow porous apertures with distinct hydraulic depth $h$ and flow area $A_m$ (`areaM`), linear viscous and quadratic Manning losses combine additively:
  $$\lambda = 1 + \frac{3\nu\Delta t}{h^2}, \qquad a_n = \frac{\Delta t\,g n^2}{A_m h^{4/3}}, \qquad q_{\text{new}} = \frac{2q}{\lambda + \sqrt{\lambda^2 + 4 a_n q_{\text{total}}}}$$

**3. Darcy Pavement Infiltration, Momentum Sink & 2D Vorticity Confinement:**  
Each cell stores `bedAndPorosity` = `(bedElevationM, manningN, porosity, infilRateMps)` and `poreAndSediment` = `(poreWaterM, sedimentReserve, foam01, splashWetness01)`:
- Maximum pore storage depth: $h_{\text{pore,max}} = 0.015 \cdot \max(0, \text{porosity})$ (15 mm equivalent full column per unit porosity).
- Absorbed volume: $I = \min\big(h_{\text{sup}},\, \max(0, h_{\text{pore,max}} - h_{\text{pore}}),\, \max(0, k_{\text{infil}})\Delta t\big)$.
- **Exact momentum sink:** Absorbed water removes its own post-flux momentum so dry absorption never creates phantom kinetic energy: $\mathbf{q} \leftarrow \mathbf{q}\cdot (h_{\text{new}} / h_{\text{sup}})$.
- **2D Vorticity Confinement:** Computed directly from threadgroup SRAM `sTile[12][12]` with zero extra global reads:
  $$\omega_z = \frac{1}{2\Delta x}\left[(v_R - v_L) - (u_U - u_D)\right], \qquad \mathbf{n} = \frac{\nabla |\mathbf{v}|}{|\nabla |\mathbf{v}||}, \qquad \mathbf{f}_{\text{vort}} = \varepsilon_{\text{vort}}\,\Delta x\,(n_y \omega_z,\, -n_x \omega_z)$$
- **Foam, Sediment & SIMD-Compacted Splash Emission:**
  $$E_{\text{splash}} = (u^2 + v^2)(0.4 + \max(0, -\nabla\cdot\mathbf{F}_h / \max(10^{-3}, h))) + 180\,R_{\text{rain}}\Delta t$$
  When $E_{\text{splash}} > \text{splashEmitThreshold}$, threads compact across each 32-lane SIMD group using `simd_sum` + `simd_prefix_exclusive_sum` + single-lane `atomic_fetch_add_explicit` (32× fewer global atomics) to emit `FoamSplashEvent` records.

#### 2.1.2 Sparse Active-Tile Pipeline & Sleep-Sync Protocol

```mermaid
stateDiagram-v2
    [*] --> Sleeping: Initial zero water & discharge
    Sleeping --> Active: 10x10 halo has h > wakeDepthTolM\nOR |q| > h*wakeSpeedTolMps\nOR foam > 1e-4 OR rainRateMps > 0
    Active --> Active: Remains wet/moving in sweActiveTileReduce\nBit set in curActiveMask + appended to activeTileList
    Active --> SleepSync: Transition to quiet (isActive == false\nAND prevActiveMask bit was 1)
    SleepSync --> Sleeping: Appended ONCE to activeTileList without curActiveMask bit;\nsweFusedStepKernel copies In -> Out only (zero infiltration/flux)
```

> **Conservative Flux Pairing Guarantee:** In `sweFusedStepKernel`, interior tile faces are paired across neighboring cells. If an adjacent `8×8` tile is inactive (`!west`, `!east`, `!south`, `!north`), that tile border is treated as a closed reflective hydrostatic face ($\mathbf{F}_h = 0, F_{q_n} = \frac{1}{2}gh^2$) until the 1-cell halo in `sweActiveTileReduce` (`10×10` scan) wakes both sides simultaneously—guaranteeing exact global water mass conservation across active/sleeping frontiers.

#### 2.1.3 Fused SRAM Threadgroup Architecture & Exact 2D $\nabla|\omega_z|$ Vorticity Confinement (`sweFusedStepKernel`)

`sweFusedStepKernel` (`FluidGasCompute.metal:278-450`) eliminates global `fluxX` and `fluxY` scratch buffers entirely using **5,008 B (`4.89 KiB`) of threadgroup SRAM** per `8×8` tile:
- `sTile[12][12]` (`float4`, `2,304 B`): `8×8` interior + 2-cell halo (`[-2..+9]`) for 4-point minmod KT stencils.
- `sFluxX[8][9]` (`float4`, `1,152 B`): all 72 vertical faces (`fH, fqxLeft, fqxRight, fQy`).
- `sFluxY[9][8]` (`float4`, `1,152 B`): all 72 horizontal faces (`fH, fqyBottom, fqyTop, fQx`).
- `sCurl[10][10]` (`float`, `400 B`): precomputes 2D scalar vorticity $\omega_z = \partial_x v - \partial_y u$ across the `10×10` halo before the single threadgroup barrier, enabling exact Fedkiw et al. **$\nabla|\omega_z|$ vorticity confinement** ($\mathbf{N} = \nabla|\omega_z| / \|\nabla|\omega_z|\|$, $\mathbf{f}_{\text{vort}} = \varepsilon \Delta x (N_y \omega_z,\; -N_x \omega_z)$) with zero extra DRAM traffic.
- **M5 Max Measured Result:** 93.8% empty-tile skip → **`0.0467 ms/step`** on `128×128` tiled street grids.

---

### 2.2 Part B: 3D Coarse Eulerian Navier–Stokes Air / Gas / Steam / Smoke Solver (`64×64×16`)

The 3D Air solver runs on a `64×64×16` Marker-and-Cell (MAC) staggered velocity grid stored in `RGBA16Float` 3D textures (velocity `velA/B` and density/scalars `densA/B`: `x = smoke/vapor`, `y = tempExcessK`, `z = soot`, `w = |ω|`) paired with a **3-level `R32Float` Geometric Multigrid** pressure hierarchy (`64×64×16` → `32×32×8` → `16×16×4`) and `R8Uint` pre-baked obstacle face bitmasks.

#### 2.2.1 Pre-Baked Obstacle Bitmask Encoding (`airBakeObstacleMaskKernel`)

Each voxel in `obsMask0/1/2` (`R8Uint`) packs **7 neighbor-accessibility bits** into 1 byte so advection, vorticity, divergence, restriction, smoothing, and projection require only **1 obstacle texture read per voxel** instead of 7:

```text
obsMaskTex.read(gid).x  [uint8_t bit layout]
┌───────┬───────┬───────┬───────┬───────┬───────┬───────┬───────┐
│ bit 7 │ bit 6 │ bit 5 │ bit 4 │ bit 3 │ bit 2 │ bit 1 │ bit 0 │
├───────┼───────┼───────┼───────┼───────┼───────┼───────┼───────┤
│  pad  │ 0x40  │ 0x20  │ 0x10  │ 0x08  │ 0x04  │ 0x02  │ 0x01  │
│  (0)  │ -Z ok │ +Z ok │ -Y ok │ +Y ok │ -X ok │ +X ok │ SOLID │
└───────┴───────┴───────┴───────┴───────┴───────┴───────┴───────┘
  bit 0 == 1 -> voxel is solid obstacle (all other bits 0)
  bit k == 1 -> neighbor face in that direction is in-bounds AND fluid
```

Coarse levels (`airCoarsenObstacleKernel`, `FluidGasCompute.metal:568-586`) use **conservative thin-wall multigrid coarsening**: a `2×2×2` coarse cell is marked solid **if any of its 8 fine children is solid** (`anySolid |= obsMaskFine & 1u`), ensuring 1-cell-thick architectural walls never vanish at MG Level 1/2 and leak pressure across solid partitions.

#### 2.2.2 Multi-Pass 3D Air Pipeline & 3-Level FMG + V-Cycle Multigrid Schedule

```mermaid
flowchart LR
    Bake["1-Time Setup:\nairBakeObstacleMask +\nairCoarsenObstacle\n(L0->L1->L2)"] --> Adv["1. airAdvectKernel\nRK2+MacCormack Scalars\nHW Trilinear MAC Vel\nBuoyancy + WakeBody"]
    Adv --> VD["2. airVorticityAndDivergenceKernel\n21.8 KiB SRAM Cache\nExact 3D grad(|omega|) + Baroclinic\n+ Exact Post-Vort Div"]
    VD --> FMG["3. Phase 1 FMG Cold-Start\nR(0->1,mode=0) -> R(1->2,mode=0)\n-> Coarse 24x RB-SOR (4 KiB SRAM)\n-> P(2->1,3sw) -> P(1->0,4sw)"]
    FMG --> VCYC["4. Phase 2 V-Cycle Polish\nR(0->1,res) -> Smooth L1 (3sw)\n-> R(1->2,res) -> Coarse 24x RB-SOR\n-> AddP(2->1,3sw) -> AddP(1->0,4sw)"]
    VCYC --> Proj["5. airProjectKernel\nv_face -= dp\nZero solid faces"]
    Proj -.->|Optional Diag| DivCheck["airDivergenceKernel\nVerify >100x Div Reduction"]
```

**Exact 11-Dispatch Multigrid Configuration (verified in `MaterialsFluidGasTest.mm` lines 1813–1939):**

| Pass | Kernel | Level | `AirMgParams.mode` | Sweeps | `omega` | Threadgroups / Threads | Role |
|---|---|---|---|---|---|---|---|
| M1 | `airMgRestrictKernel` | `L0 → L1` (`32×32×8`) | `0` (zero-$p$) | — | — | `dispatchThreads (32,32,8)`, TG `(8,8,4)` | Flux-conserving $0.5\sum_{2^3} \text{div}_0$ |
| M2 | `airMgRestrictKernel` | `L1 → L2` (`16×16×4`) | `0` (zero-$p$) | — | — | `dispatchThreads (16,16,4)`, TG `(8,8,4)` | Flux-conserving $0.5\sum_{2^3} \text{div}_1$ |
| M3 | `airMgCoarseSolveKernel` | `L2` (`16×16×4`) | `0` | `24` | `1.55` | **1 TG `(1,1,1)`**, TG `(16,16,1)` | Exact solve of all 1,024 coarse voxels inside **4 KiB SRAM** `sP[4][16][16]` |
| M4 | `airMgProlongSmoothKernel` | `L2 → L1` (`32×32×8`) | `1` (prolong) | `3` | `1.25` | TGs `(4,4,1)`, TG `(8,8,4)` | Obstacle-aware trilinear prolong + 2-voxel Schwarz overlap RB-SOR in SRAM |
| M5 | `airMgProlongSmoothKernel` | `L1 → L0` (`64×64×16`) | `1` (prolong) | `4` | `1.20` | TGs `(8,8,1)`, TG `(8,8,4)` | Full-Z column (`16×12×12`) prolong + 4 RB-SOR sweeps in **17.2 KiB SRAM** |
| M6 | `airMgRestrictKernel` | `L0 → L1` (`32×32×8`) | `1` (residual) | — | — | `dispatchThreads (32,32,8)`, TG `(8,8,4)` | Restrict true Poisson residual $r = \text{div} - L p$ |
| M7 | `airMgProlongSmoothKernel` | `L1` (`32×32×8`) | `0` (zero init) | `3` | `1.25` | TGs `(4,4,1)`, TG `(8,8,4)` | L1 pre-smooth on residual equation |
| M8 | `airMgRestrictKernel` | `L1 → L2` (`16×16×4`) | `1` (residual) | — | — | `dispatchThreads (16,16,4)`, TG `(8,8,4)` | Restrict L1 residual to coarsest grid |
| M9 | `airMgCoarseSolveKernel` | `L2` (`16×16×4`) | `0` | `24` | `1.55` | **1 TG `(1,1,1)`**, TG `(16,16,1)` | Exact coarse error correction in 4 KiB SRAM |
| M10 | `airMgProlongSmoothKernel` | `L2 → L1` (`32×32×8`) | `2` (addProlong) | `3` | `1.25` | TGs `(4,4,1)`, TG `(8,8,4)` | Add coarse error correction + post-smooth L1 |
| M11 | `airMgProlongSmoothKernel` | `L1 → L0` (`64×64×16`) | `2` (addProlong) | `4` | `1.20` | TGs `(8,8,1)`, TG `(8,8,4)` | Add L1 error correction + post-smooth L0 |

**Measured Performance & Convergence (M5 Max):** **`0.579 ms/tick`** steady-state with **`132.3×` max-divergence reduction** (strict test gate: `> 20×`).

#### 2.2.3 Physics Terms Inside `airAdvectKernel` & `airVorticityAndDivergenceKernel`

1. **RK2 + Monotonic MacCormack Scalar Advection:** Backtraces cell-center velocity via hardware trilinear MAC sampling (`sampleMacVelocityHW` at shifted face centers `(0, 0.5, 0.5)`, `(0.5, 0, 0.5)`, `(0.5, 0.5, 0)`), performs forward rewind, and clamps $\rho^{\text{new}} = \mathrm{clamp}(\rho^* + \frac{1}{2}(\rho_n - \rho_{\text{rewind}}), \min(\rho_n, \rho^*), \max(\rho_n, \rho^*))$.
2. **Buoyancy & Ambient Wind Damping:**
   $$v_z \leftarrow v_z + \Delta t\big(\beta_{\text{buoy}}\,\Delta T - w_{\text{smoke}}\,\rho_{\text{smoke}}\big), \qquad \mathbf{v} \leftarrow \mathrm{mix}(\mathbf{v}_{\text{wind}},\, \mathbf{v},\, e^{-\Delta t \cdot \text{velocityDamping}})$$
   > **Rate Semantics:** `airAdvectKernel` computes `exp(-dt * max(0.f, params.velocityDamping))` and `exp(-dt * max(0.f, params.scalarDamping))`, treating `air_velocity_damping` (`0.05` $\text{s}^{-1}$) and `air_scalar_damping` (`0.03` $\text{s}^{-1}$) as **continuous exponential decay rates ($\text{s}^{-1}$)** in `[0.0, 20.0]`, not per-step retention multipliers. Populate GPU uniform structs directly from a loaded config with `cfg.makeAirParams()` / `cfg.makeSweParams()` / `cfg.makeParticleParams()` / `cfg.makeXpbdParams()` (or `cfg.applyTo(...)`).
3. **SIMD-Reduced Two-Way `WakeBody` Force Coupling:** Every voxel inside `dist < r` of body $b$ blends air velocity toward body velocity by $w = (1 - d/r)\cdot\text{drag}$ and accumulates Newton's 3rd-law reaction force in **milli-Newtons**:
   $$\mathbf{F}_{\text{mN}} = \mathrm{round}\!\left(-1000 \cdot \frac{1.225\,\Delta x^3}{\max(10^{-4}, \Delta t)}\,\Delta\mathbf{v}\right)$$
   summed per 32-lane SIMD group via `simd_sum` before 4 `atomic_fetch_add_explicit` updates into `WakeForceFeedback`.
4. **Baroclinic Torque + Exact 3D $\nabla|\boldsymbol{\omega}|$ Vorticity Confinement (`airVorticityAndDivergenceKernel`, `FluidGasCompute.metal:770-874`):**  
   Caches `sVelIn[1960]` (`14×14×10` `half4`, `15,680 B`), `sOmegaMag[7][11][11]` (`11×11×7` `float`, `3,388 B`), and `sVelOut[5][9][9]` (`half4`, `3,240 B`) = **`21.8 KiB` TG SRAM** to evaluate $\boldsymbol{\omega} = \nabla \times \mathbf{v}$, **true $\nabla|\boldsymbol{\omega}|$ vorticity confinement** $\varepsilon \Delta x (\hat{\mathbf{N}} \times \boldsymbol{\omega})$ (never a velocity-speed proxy), and baroclinic torque $\text{baroclinicScale}\cdot(\nabla\rho_{\text{eff}} \times \nabla p)$ where $\rho_{\text{eff}} = \rho_{\text{smoke}} - 0.02\,\Delta T$, then computes exact post-vorticity MAC divergence across the tile seam in one dispatch.

---

### 2.3 Part C: 131K SoA Lagrangian Particles & Single-Dispatch SRAM XPBD Garments

1. **Lagrangian Particles (`particleResetIndirectKernel` + `particleStepAndCompactKernel`):**
   - Stores up to `MaxParticles = 131,072` in three `float4` SoA ping-pong streams (`posLife`, `velRadius`, `colorMat` = `48 B/particle` per buffer).
   - Dead particles (`life - dt <= 0`) short-circuit without touching `velRadius`, `colorMat`, or 3D/2D textures.
   - Live particles sample 3D `airVelocityTex` (1 hardware trilinear sample), integrate drag + gravity (`pl.xyz += vel * (100.f * dt)` in **cm**), and collide with `floorZCm + sweHeightTex * 100.f` (water surface depth `> 0.2 cm` reduces vertical restitution by `0.35×` and damps horizontal speed by `0.55×` vs dry `0.82×`).
   - **2-Level SIMD Stream Compaction** (2 threadgroup barriers total via `simd_prefix_exclusive_sum` + `sgTotals[8]`) writes compact alive particles and atomically increments `DrawPrimitivesIndirectArgs::instanceCount` directly for zero-CPU-readback GPU instanced drawing.

2. **Threadgroup-Resident Single-Dispatch Unpacked XPBD Cloth/Hair (`xpbdSolveGarmentKernel`, `FluidGasCompute.metal:1371-1516`):**
   - Simulates an entire garment/hair patch (`≤ 1024` nodes, 256 threads/TG, 4 nodes/thread) in **1 single dispatch** instead of 50+ per-color dispatches.
   - Keeps all 1,024 unpacked `float4` node positions+invMass in **`16 KiB` threadgroup SRAM** (`sPos[1024]`), with `prevP[4]`, `vdReg[4]`, and **64 contiguous Lagrange-multiplier stripes** `float lam[64]` (`kMaxLamStripes = 64u`, supporting up to **16,384 constraints** across up to 8 colors with zero per-color truncation, zero global `prevBuf`/`lamBuf`, and zero CPU `memset`).
   - **Coupled Staggered MAC Air & Smooth Bilinear Wet-Hem Drag:** Samples `airVelocityTex` via staggered `sampleMacVelocityHW` for wind billowing AND `sweHeightTex` via manual FP32 bilinear `sampleSweHeightBilinear` — when a cloth node submerges below `floorZM + waterH`, `wetDragBoost` smoothly ramps `1.0 → 4.0×` via `smoothstep(0, clamp(waterH, 5 mm, 30 mm), submergeM)`.
   - Resolves `XpbdColliderSphere` collisions and `floorZM` floor plane before writing finalized positions and velocities `(pm.xyz - prevP[k]) * invDt * damping`.

---

### 2.4 `FluidGasCompute` Binary ABI & Byte-Offset Layouts

```text
SweParams (80 bytes — 5 x 16B)                    AirParams (80 bytes — 5 x 16B)
+0x00: width(u32) height(u32) tilesX(u32) tilesY  +0x00: dimX(u32) dimY(u32) dimZ(u32) parity(u32)
+0x10: dxM        dtS         gravityMps2 rainRate+0x10: dxM       dtS       buoyancyBeta smokeWeight
+0x20: windShearX windShearY  viscosity   vortEps +0x20: vortEps   baroclinic sorOmega    velDamping
+0x30: wakeDepth  wakeSpeed   foamDecay   splashTh+0x30: scalDamp  ambWindX  ambWindY    ambWindZ
+0x40: originCmX  originCmY   useSparse   maxSplsh+0x40: origCmX   origCmY   origCmZ     wakeBodyCnt

FluidSpatialCell (16 bytes)                       AirMgParams (48 bytes — Metal-local struct)
+0x00: reachMask(u32) firstReach(u16) reachCnt(u16)+0x00: dimX(u32) dimY(u32) dimZ(u32) mode(u32)
+0x08: minSurfaceZCm(f32) maxSurfaceZCm(f32)      +0x10: sweeps(u32) coarseX  coarseY    coarseZ
                                                  +0x20: omega(f32) pad0     pad1       pad2

XpbdGarmentParams (160 bytes — Metal-local struct)
+0x00..0x3F: XpbdParams base (64 bytes: counts, dt, gravity, drag, damping, floorZM, air/swe origins)
+0x40..0x5F: sweInvExtentXYM, invDt, invDt2, colorCount, iterations, pad0, pad1, pad2 (32 bytes)
+0x60..0x7F: uint32_t batchOffsets[8] (32 bytes)
+0x80..0x9F: uint32_t batchCounts[8]  (32 bytes)
```

| Struct (`engine::physics::fluids`) | Exact `sizeof` | Alignment | Purpose |
|---|---|---|---|
| `SweParams` | `80 B` | 4 B | SWE solver uniforms |
| `SweActiveIndirect` | `16 B` | 4 B | Indirect TG args (`x,y,z`) + `activeTileCount` |
| `FoamSplashEvent` | `32 B` | 16 B | Emitted splash world cm/radius + velocity/intensity |
| `FluidReachBounds` | `32 B` | 16 B | Reach XY AABB cm + Z range + ID/active flag |
| `FluidSpatialCell` | `16 B` | 4 B | 32-bit reach bitmask + first/count + Z envelope |
| `FluidSpatialGridParams` | `32 B` | 4 B | Spatial grid origin cm, invCellSize, W/H, reachCount |
| `AirParams` | `80 B` | 4 B | 3D MAC Air NS uniforms |
| `AirSource` | `48 B` | 16 B | Local-meter emitter pos/radius, vel/dT, vapor/soot/active |
| `WakeBody` | `48 B` | 16 B | Moving collider pos/radius, vel/drag, halfExtents/mass |
| `WakeForceFeedback` | `16 B` | 4 B | Atomic `int32` reaction force (mN) + `sampleCount` |
| `ParticleParams` | `64 B` | 4 B | Lagrangian particle step & compaction uniforms |
| `DrawPrimitivesIndirectArgs` | `16 B` | 4 B | Matches `MTLDrawPrimitivesIndirectArguments` |
| `XpbdParams` | `64 B` | 4 B | Base cloth/hair uniforms |
| `XpbdConstraint` | `16 B` | 4 B | `(i0, i1, restLengthM, compliance)` |
| `XpbdColliderSphere` | `16 B` | 16 B | `float4(centerM.xyz, radiusM)` |
| `AirMgParams` (in `.metal`) | `48 B` | 4 B | Multigrid level dims, mode, sweeps, omega |
| `XpbdGarmentParams` (in `.metal`) | `160 B` | 4 B | Single-dispatch garment params + 8 color batch tables |

---

### 2.5 `FluidGasCompute.metal` Complete Kernel Binding Reference

| Kernel Name | Dispatch Grid & TG Size | Buffer Bindings `[[buffer(N)]]` | Texture Bindings `[[texture(N)]]` |
|---|---|---|---|
| `sweResetIndirectKernel` | 1D `max(32, maskWords)`, TG `(32,1,1)` | `0`: `SweParams`, `1`: `curActiveMask`, `2`: `SweActiveIndirect` | — |
| `sweActiveTileReduce` | TGs `(tilesX, tilesY, 1)`, TG `(8,8,1)` | `0`: `SweParams`, `1`: `heightM`, `2`: `qx`, `3`: `qy`, `4`: `poreAndSediment`, `5`: `prevActiveMask`, `6`: `curActiveMask (atomic)`, `7`: `activeTileList`, `8`: `indirectWords (atomic)` | — |
| `sweFusedStepKernel` | Indirect (`SweActiveIndirect`) or `(tilesX,tilesY,1)`, TG `(8,8,1)` | `0`: `SweParams`, `1..3`: `heightIn/qxIn/qyIn`, `4`: `bedAndPorosity`, `5..7`: `heightOut/qxOut/qyOut`, `8`: `poreAndSediment`, `9`: `activeTileMask`, `10`: `activeTileList`, `11`: `splashEvents`, `12`: `splashCount (atomic)` | — |
| `fluidBuildSpatialGridKernel` | 2D `(gridW, gridH)`, TG `(8,8,1)` | `0`: `FluidSpatialGridParams`, `1`: `FluidReachBounds*`, `2`: `FluidSpatialCell*` | — |
| `airBakeObstacleMaskKernel` | 3D `(dimX,dimY,dimZ)`, TG `(8,8,4)` | `0`: `AirMgParams` | `0`: `obsRawTex (R8Uint,R)`, `1`: `obsMaskTex (R8Uint,W)` |
| `airCoarsenObstacleKernel` | 3D `(coarseX,coarseY,coarseZ)`, TG `(8,8,4)` | `0`: `AirMgParams` | `0`: `obsMaskFine (R8Uint,R)`, `1`: `obsRawCoarse (R8Uint,W)` |
| `airAdvectKernel` | 3D `(64,64,16)`, TG `(8,8,4)` | `0`: `AirParams`, `1`: `AirSource`, `2`: `WakeBody*`, `3`: `wakeFeedback (atomic_int)` | `0`: `velIn (S)`, `1`: `densIn (S)`, `2`: `obsMaskTex (R)`, `3`: `velOut (W)`, `4`: `densOut (W)` |
| `airVorticityAndDivergenceKernel` | 3D `(64,64,16)`, TG `(8,8,4)` | `0`: `AirParams` | `0`: `velIn (R)`, `1`: `densIn (R)`, `2`: `pressureIn (R)`, `3`: `obsMaskTex (R)`, `4`: `velOut (W)`, `5`: `densOut (W)`, `6`: `divOut (W)` |
| `airDivergenceKernel` | 3D `(64,64,16)`, TG `(8,8,4)` | `0`: `AirParams` | `0`: `velTex (R)`, `1`: `obsMaskTex (R)`, `2`: `divTex (W)` |
| `airMgRestrictKernel` | 3D `(coarseDims)`, TG `(8,8,4)` | `0`: `AirMgParams` | `0`: `pFine (R)`, `1`: `divFine (R)`, `2`: `obsMaskFine (R)`, `3`: `divCoarse (W)` |
| `airMgCoarseSolveKernel` | TGs `(1,1,1)`, TG `(16,16,1)` | `0`: `AirMgParams` | `0`: `divTex (R)`, `1`: `obsMaskTex (R)`, `2`: `pOut (W)` |
| `airMgProlongSmoothKernel` | TGs `(nx/8, ny/8, 1)`, TG `(8,8,4)` | `0`: `AirMgParams` | `0`: `pFineIn (R)`, `1`: `pCoarse (R)`, `2`: `divFine (R)`, `3`: `obsMaskFine (R)`, `4`: `obsMaskCoarse (R)`, `5`: `pFineOut (W)` |
| `airProjectKernel` | 3D `(64,64,16)`, TG `(8,8,4)` | `0`: `AirParams` | `0`: `velIn (R)`, `1`: `pTex (R)`, `2`: `obsMaskTex (R)`, `3`: `velOut (W)` |
| `particleResetIndirectKernel` | 1D `(1)`, TG `(1,1,1)` | `0`: `ParticleParams`, `1`: `DrawPrimitivesIndirectArgs*` | — |
| `particleStepAndCompactKernel` | 1D `(count)`, TG `(256,1,1)` | `0`: `ParticleParams`, `1..3`: `posLife/velRadius/colorMat In`, `4..6`: `Out`, `7`: `indirectDrawArgs (atomic_uint)` | `0`: `airVelocityTex (S)`, `1`: `sweHeightTex (R)` |
| `xpbdSolveGarmentKernel` | TGs `(1,1,1)` per garment, TG `(256,1,1)` | `0`: `XpbdGarmentParams`, `1`: `posInvMass`, `2`: `velDrag`, `3`: `XpbdConstraint*`, `4`: `XpbdColliderSphere*` | `0`: `airVelocityTex (S)`, `1`: `sweHeightTex (R)` |

---

### 2.6 Configuration Reference: `fluid_gas_compute_config.json`

File: `OrraMetal/Engine/Config/Physics/Fluids/fluid_gas_compute_config.json` (`schema_version: 1`)

| JSON Key | C++ Field (`FluidGasComputeConfig`) | Type | Default | Valid Range | Physical Meaning & Usage |
|---|---|---|---|---|---|
| `swe_dx_m` | `sweDxM` | `float` | `0.25` | `[0.01, 50.0]` | Horizontal cell spacing $\Delta x$ for SWE grid (m) |
| `swe_dt_s` | `sweDtS` | `float` | `0.016666668` (`1/60`) | `[1e-4, 0.25]` | SWE substep time $\Delta t$ (s); donor-cap scales as $0.24\Delta x/\Delta t$ |
| `swe_viscosity_m2_s` | `sweViscosityM2S` | `float` | `1e-6` | `[0.0, 1.0]` | Kinematic viscosity $\nu$ for thin-film laminar drag (`sweResist`) |
| `swe_vorticity_eps` | `sweVorticityEps` | `float` | `0.15` | `[0.0, 10.0]` | 2D SWE vorticity confinement strength $\varepsilon_{\text{vort}}$ |
| `swe_wake_depth_tol_m` | `sweWakeDepthTolM` | `float` | `0.0005` | `[0.0, 1.0]` | Minimum water depth (0.5 mm) to wake an `8×8` sparse SWE tile |
| `swe_wake_speed_tol_mps` | `sweWakeSpeedTolMps` | `float` | `0.01` | `[0.0, 10.0]` | Minimum flow speed (`|q| > h * wakeSpeed`) to wake a sparse tile |
| `swe_foam_decay_per_s` | `sweFoamDecayPerS` | `float` | `0.45` | `[0.0, 50.0]` | Exponential foam decay rate ($\text{s}^{-1}$); dry cells decay at `2×` rate |
| `swe_splash_emit_threshold` | `sweSplashEmitThreshold` | `float` | `1.2` | `[0.0, 100.0]` | Splash energy threshold triggering `FoamSplashEvent` emission |
| `air_dx_m` | `airDxM` | `float` | `0.5` | `[0.02, 50.0]` | 3D MAC Air voxel spacing (m); `64×64×16` spans `32 × 32 × 8 m` |
| `air_dt_s` | `airDtS` | `float` | `0.033333335` (`1/30`) | `[1e-4, 0.25]` | 3D Air simulation timestep (s) |
| `air_buoyancy_beta` | `airBuoyancyBeta` | `float` | `0.035` | `[0.0, 10.0]` | Thermal buoyancy coefficient ($\text{m s}^{-2}\text{ K}^{-1}$) |
| `air_smoke_weight` | `airSmokeWeight` | `float` | `0.02` | `[0.0, 10.0]` | Downward smoke mass loading acceleration per unit smoke density |
| `air_vorticity_eps` | `airVorticityEps` | `float` | `0.25` | `[0.0, 10.0]` | 3D Air vorticity confinement gain $\varepsilon$ |
| `air_baroclinic_scale` | `airBaroclinicScale` | `float` | `0.12` | `[0.0, 10.0]` | Baroclinic torque gain $\propto \nabla\rho_{\text{eff}} \times \nabla p$ |
| `air_sor_omega` | `airSorOmega` | `float` | `1.65` | `[0.5, 1.99]` | Over-relaxation factor $\omega$ for pressure RB-SOR |
| `air_velocity_damping` | `airVelocityDamping` | `float` | `0.05` | `[0.0, 20.0]` | Continuous exponential velocity decay rate ($\text{s}^{-1}$): `exp(-dt * velocityDamping)` in `airAdvectKernel` |
| `air_scalar_damping` | `airScalarDamping` | `float` | `0.03` | `[0.0, 20.0]` | Continuous exponential scalar/smoke decay rate ($\text{s}^{-1}$): `exp(-dt * scalarDamping)` in `airAdvectKernel` |
| `particle_drag_coeff` | `particleDragCoeff` | `float` | `0.45` | `[0.0, 20.0]` | Linear aerodynamic drag rate ($\text{s}^{-1}$) coupling particles to 3D Air |
| `particle_restitution` | `particleRestitution` | `float` | `0.25` | `[0.0, 1.0]` | Dry floor bounce restitution (scaled by `0.35×` when water depth `> 0.2 cm`) |
| `xpbd_air_drag_coeff` | `xpbdAirDragCoeff` | `float` | `0.35` | `[0.0, 20.0]` | Base aerodynamic drag multiplier for cloth/hair nodes |
| `xpbd_damping` | `xpbdDamping` | `float` | `0.985` | `[0.0, 1.0]` | Direct per-step velocity retention factor in `xpbdSolveGarmentKernel` |

> **Wiring `FluidGasComputeConfig` to GPU Kernels:** Call `cfg.makeSweParams(w, h)`, `cfg.makeAirParams(dx, dy, dz)`, `cfg.makeParticleParams(count)`, or `cfg.makeXpbdParams(nodeCount)` (or `cfg.applyTo(params)` on an existing struct) to propagate all configured `swe_*`, `air_*`, `particle_*`, and `xpbd_*` fields directly into the Metal kernel parameter blocks.

---

## 3. `Thermo/*` — IAPWS Water Equations, Liquid Properties, Phase-Change Enthalpy, Condensation & Wave Modes

The `Engine/Physics/Thermo/` suite provides laboratory-grade physical chemistry and multiphase thermodynamics accelerated by precomputed **quintic-Hermite lookup tables** and **ARM64 NEON SIMD** batch paths, eliminating runtime `std::pow`, `std::exp`, and `std::cbrt` overhead while preserving up to `< 1e-12` IAPWS accuracy.

### 3.1 `WaterEquation.hpp` — IAPWS SR6-08 (2011) & IAPWS SR1-86 Ordinary Water EOS

**File:** `OrraMetal/Engine/Physics/Thermo/WaterEquation.hpp` (920 lines)  
**Namespace:** `engine::physics::thermo::ordinary`

#### 3.1.1 Analytical Equations of State

1. **Reference Liquid Water at `0.1 MPa` (`referenceAnalytic(double k)` for $k \in [253.15, 383.15]\text{ K}$):**  
   Implements IAPWS SR6-08 (2011) Tables 1–6 using the two shifted pole coordinates:
   $$a = \frac{10}{593 - T}, \qquad b = \frac{10}{T - 232}, \qquad x = \frac{300}{T}, \qquad \tau = 1 - \frac{T}{647.096}, \qquad R = 461.51805\text{ J/(kg·K)}$$
   The helper `Power::sum` (and `Power4::sum` for 4th-order Hermite jet construction) accumulates exact analytical value + 1st/2nd/3rd/4th temperature derivatives simultaneously via:
   $$\frac{d}{dT}\!\left(c_n a^n\right) = c_n a^n \cdot n \cdot (+1)\cdot(0.1 a), \qquad \frac{d}{dT}\!\left(c_n b^n\right) = c_n b^n \cdot n \cdot (-1)\cdot(0.1 b)$$
   Outputs in `struct Law`:
   - `specificM3Kg` ($v$, m³/kg), `dVdP` ($\partial v/\partial p$, m³/(kg·Pa)), `dVdT` ($\partial v/\partial T$), `d2VdT2` ($\partial^2 v/\partial T^2$)
   - `cpJkgK` ($c_p = R[8.983025854 - 10 T(h'' + l'')]$)
   - `viscosityPaS` ($\mu = 10^{-6}[280.68 x^{1.9} + 511.45 x^{7.7} + 61.131 x^{19.6} + 0.45903 x^{40}]$)
   - `conductivityWmK` ($k_{\text{th}} = 1.663 x^{1.15} - 1.7781 x^{3.4} + 1.1567 x^6 - 0.432115 x^{7.6}$)
   - `tensionNm` ($\sigma = 0.2358 \tau^{1.256}(1 - 0.625\tau)$)
   - `primitiveJkg` ($h_0(T)$ exact enthalpy antiderivative of $c_p$)
   - Derived methods: `isothermalPa()` $= -v / (\partial v/\partial p)$, and adiabatic speed of sound `soundMps(T)` $= v / \sqrt{-(\partial v/\partial p + T(\partial v/\partial T)^2 / c_p)}$.

2. **Liquid–Vapor Saturation Curve (`saturationAnalytic(double k)` for $k \in [273.16, 647.096)\text{ K}$):**  
   Implements IAPWS SR1-86 Wagner–Pruss saturation equation ($T_c = 647.096\text{ K}$, $p_c = 22.064\text{ MPa}$, $\vartheta = 1 - T/T_c$):
   $$\ln\!\left(\frac{p_{\text{sat}}}{p_c}\right) = \frac{T_c}{T}\left(a_1\vartheta + a_2\vartheta^{1.5} + a_3\vartheta^3 + a_4\vartheta^{3.5} + a_5\vartheta^4 + a_6\vartheta^{7.5}\right)$$
   with exact derivative $\frac{dp_{\text{sat}}}{dT} = -\frac{p_{\text{sat}}}{T}\left(\ln\frac{p_{\text{sat}}}{p_c} + \frac{dP}{d\vartheta}\right)$.

3. **Latent Heat of Vaporization (`latentJkgAnalytic(double k)`):**  
   Evaluates the exact Clausius–Clapeyron relation using IAPWS saturated liquid/vapor density ratios ($\rho_c = 322\text{ kg/m}^3$, $x = \vartheta^{1/3}$):
   $$L(T) = \frac{T}{322}\,\frac{dp_{\text{sat}}}{dT}\left(e^{-v_{\text{vap}}(x,\vartheta)} - \frac{1}{l_{\text{liq}}(x)}\right)$$

#### 3.1.2 Quintic-Hermite LUTs & 16-Wide ARM64 NEON Pole-Warped Remez Evaluators

| Function | Backing Implementation | Temperature / Pressure Range | Verified Max Error (`MaterialsFluidGasTest.mm`) | Best Use Case |
|---|---|---|---|---|
| `reference(double k)` | 512-segment quintic-Hermite `ReferenceTables::full` (9 channels) | `[253.15, 383.15] K` | Rel `< 1e-11`; `dVdT/d2VdT2` abs `< 1e-15` | Full transport & thermodynamic state update |
| `referenceThermal(double k)` | Compact 3-channel `ReferenceTables::thermal` (`v, dVdT, primitiveJkg`) | `[253.15, 383.15] K` | Rel `< 1e-12` | Fast scalar sensible enthalpy query |
| `referenceThermalWithDerivs(k)` | Analytical quintic derivative `primitiveJkg.deriv` ($c_p$) & `dVdT.deriv` | `[253.15, 383.15] K` | Rel `< 1e-11` | Exact Newton–Raphson enthalpy inversion |
| `referenceThermal4(k[4], out[4])` | 2× `float64x2_t` NEON `evalQuintic2` over `ReferenceTables::thermal` | `[253.15, 383.15] K` | Rel `< 1e-12` | High-precision 4-lane CPU thermal solvers |
| `referenceThermal4f(k[4], out[4])` | **Register-only** NEON32 degree-6 Remez Estrin polynomial in pole-warped coordinate $x = \sqrt{k - 232} - 8.44661045$ | Clamped `[253.15, 383.15] K` | Rel `< 1e-5` (verified `7.87e-7` spec, `8.66e-7` prim) | Zero-LUT, zero-div hot loops |
| `referenceThermalBatchF(k, spec, dvdt, prim, n)` | **16-wide (4× `float32x4_t`)** 12-chain interleaved Horner6 (`23/32` NEON registers, zero spills) | Clamped `[253.15, 383.15] K` | Rel `< 1e-6`, `dVdT` abs `< 1e-9` | Million-cell contiguous SoA water sweeps |
| `saturation(k)` / `saturation4` | 2-band `PhaseTables` (`satLow` 256 segs in $k$ on `[273.16, 450] K`; `satHigh` 256 segs in $s=\sqrt{1-k/T_c}$ on `(450, 647.096) K`) | `[273.16, 647.096) K` | Rel `< 1e-11` | Vapor pressure & $dp/dT$ |
| `latentJkg(k)` / `latentJkg4` | 3-band `PhaseTables` (256 segs `[273.16,450]`, 512 segs `(450,640]`, 128 segs in $z=\vartheta^{1/6}$ near critical point) | `[273.16, 647.096) K` | Rel `< 1e-10` | Boiling & evaporative heat export |
| `boilingK(absolutePa)` | Fast-path `101325.0 Pa` cached `atmBoilingK`; else 256-seg log-$p$ cubic Hermite seed + safeguarded Newton (≤16 iters, tol `1e-13 * pa`) | `[triplePa, 22.064 MPa)` | `< 1e-9 K` | Pressure-dependent bubble-point |

---

### 3.2 `LiquidProperties.hpp` & `LiquidCondition.hpp` — Six-Liquid Physical Catalog & Hydrostatic Head

**Files:**
- `OrraMetal/Engine/Physics/Thermo/LiquidProperties.hpp` (445 lines)
- `OrraMetal/Engine/Physics/Thermo/LiquidCondition.hpp` (104 lines)
- `OrraMetal/Engine/Config/Physics/Thermo/liquid_properties_config.json` (178 lines)

#### 3.2.1 Constitutive Enumerations (`engine::physics::thermo`)

- `enum class Family : uint32_t { Aqueous = 1, Expansion = 2 };`
  - `Aqueous`: Uses IAPWS `ordinary::reference(k)` + saline regressions (`saltDensity`, `salineCp`, Sharqawy viscosity/tension/conductivity adjustments, UNESCO 44 freezing depression, water activity $a_w(s) = \exp(-4.58180\times 10^{-4}s - 2.04430\times 10^{-6}s^2)$).
  - `Expansion`: Linear thermal expansion + bulk compressibility $\rho(T,p) = \rho_0 / [(1 + \alpha_0\Delta T)(1 - \Delta p/K_0)]$, linear slopes for $\sigma, k_{\text{th}}, c_p$, and selectable viscosity/vapor laws.
- `enum class VaporLaw : uint32_t { Nonvolatile = 0, Water = 1, Ethanol = 2, Integrated = 3 };`
  - `Nonvolatile`: $p_v = 0$, $T_{\text{boil}} = 0$ (zero denotes absent phase transition, never `0 K`!).
  - `Water`: Above `tripleK`, $a_w(s)\,p_{\text{sat,IAPWS}}(T)$; supercooled below `273.16 K`, Buck liquid-over-water extension $a_w(s)\cdot 611.21\exp((18.678 - t/234.5)t/(257.14+t))$.
  - `Ethanol`: Continuous Pokki et al. DIPPR 101 curve $\ln p_v = 73.304 - 7122.3/T - 7.1424\ln T + 2.8853\times 10^{-6}T^2$ inverted by safeguarded Newton on `[159, 513.9] K`; latent heat $L(T) = 50430\,e^{0.4475 t}(1-t)^{0.4989}/M$ with $t = \max(298,T)/513.9$.
  - `Integrated`: Constant-enthalpy Clausius–Clapeyron $p_v = p_{\text{atm}}\exp\!\big(\frac{L M}{R_g}(T_{\text{boil,ref}}^{-1} - T^{-1})\big)$.
- `enum class ViscosityLaw : uint32_t { Water = 0, Andrade = 1, Glycerol = 2, Kinematic = 3 };`
  - `Andrade`: $\mu(T) = \mu_0 \exp\!\big(E_a(T^{-1} - T_0^{-1})\big)$.
  - `Kinematic`: Andrade scaled by $\rho(T,p)/\rho_0$ (silicone PDMS baths).
  - `Glycerol`: Cheng (2008) exact correlation $\mu(t) = 12.1\exp\!\big(\frac{(t - 1233)t}{9900 + 70 t}\big)$ for $t = T - 273.15$.

#### 3.2.2 Registered Six-Liquid Catalog (`catalog::all` & `liquid_properties_config.json`)

| Name / Symbol | UUID | `law` / `vaporLaw` / `viscLaw` | `salinity` (g/kg) | `[minK, maxK]` (ref K) | $\rho_0$ (kg/m³) | $K_0$ (GPa) | $\mu_0$ (Pa·s) | $\sigma_0$ (N/m) | $c_p$ (J/kg·K) | $T_{\text{freeze}}$ / $T_{\text{boil}}$ (K) | IOR $n$ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `fresh_water` (`FreshWater`) | `39c62f93-26bd-4ba6-b149-d83f7612a537` | `1 / 1 / 0` | `0.0` | `[253.15, 383.15]` (`293.15`) | `998.21` | `2.18` | `0.001001567` | `0.07274` | `4184.0` | `273.1525` / `373.1243` | `1.333` |
| `seawater` (`Seawater`) | `ae280e2d-78ef-418b-83c4-378f88f978d0` | `1 / 1 / 0` | `35.0` | `[271.15, 383.15]` (`293.15`) | `1024.8` | `2.30` | `0.001076` | `0.0737` | `3994.0` | `271.24` / `373.64` | `1.339` |
| `ethanol` (`Ethanol`) | `86bdad40-f890-4def-9265-ab58f726decb` | `2 / 2 / 1` | `0.0` | `[273.15, 366.63]` (`293.15`) | `790.37` | `0.87` | `0.001186` | `0.0223` | `2400.0` | `159.0` / `351.5` | `1.361` |
| `glycerol` (`Glycerol`) | `fccd98d5-b503-4ee4-a84c-f60425e86bbb` | `2 / 3 / 2` | `0.0` | `[273.15, 373.15]` (`293.15`) | `1261.3` | `4.54` | `1.41383` | `0.0634` | `2401.7` | `291.8` / `563.0` | `1.473` |
| `silicone20` (`Silicone20`) | `63a6c5b9-2e33-42d2-b5f2-302ffd1a7654` | `2 / 0 / 3` | `0.0` | `[273.15, 373.15]` (`298.15`) | `950.0` | `1.00` | `0.019` | `0.0206` | `1600.0` | `0` / `0` (none) | `1.4009` |
| `silicone100` (`Silicone100`) | `6df3f189-af48-468c-bea1-22c73bc87470` | `2 / 0 / 3` | `0.0` | `[273.15, 373.15]` (`298.15`) | `966.0` | `1.00` | `0.0966` | `0.0209` | `1500.0` | `0` / `0` (none) | `1.4025` |

**Isothermal Hydrostatic Compression (`head(surface, depthM, downMps2)`):**  
Integrates $dp/dz = \rho(p)g$ assuming constant isothermal compressibility $\kappa = 1/K_0$ up to low-compression ratio $r = \rho_0 g z / K_0 < 0.02$ (`depthM <= 20000`, `downMps2 <= 1e4`). Using the cancellation-free conjugate root $v = \sqrt{1 - 2r}$ and $f = 2 / (1 + v)$ preserves exact sub-millimeter hydrostatic head:
$$p_{\text{gauge}} = (\rho_0 g z)\,f, \qquad p_{\text{abs}} = p_{\text{surf}} + p_{\text{gauge}}, \qquad \rho(z) = \frac{\rho_0}{v}, \qquad m_{\text{col}} = (\rho_0 z)\,f$$

**Registered Vessel Fills (`LiquidCondition.hpp`):**  
`fills::all` defines 6 immutable `Fill` (`engine::core::Resource<FillData>`) presets (`Temperate`, `Coastal`, `Distillate`, `Humectant`, `LightBath`, `HeavyBath`). `class Placement` holds a single 8-byte pointer (`const Fill*`) validated against `fills::find()`, designed to fit in an existing dry boundary struct's tail padding with zero extra cache lines; default-constructed `Placement` falls back via `fromWater()` to `fills::Temperate`.

**`liquid_properties_config.json` Top-Level Schema (`LiquidPropertiesConfig`):**

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `atmosphere_pa` | `atmospherePa` | `101325.0` | `[1000.0, 1e7]` | Reference standard atmospheric pressure (Pa) |
| `min_pressure_pa` | `minPressurePa` | `1000.0` | `[1.0, 1e6]` | Lower absolute pressure bound for valid state |
| `max_pressure_pa` | `maxPressurePa` | `10000000.0` | `[1e5, 1e9]` | Upper absolute pressure bound (`10 MPa`) |
| `max_depth_m` | `maxDepthM` | `20000.0` | `[1.0, 100000.0]` | Maximum hydrostatic column depth (m) |
| `max_low_compression_ratio` | `maxLowCompressionRatio` | `0.02` | `[1e-4, 0.25]` | Validity ceiling for linear-bulk isothermal column |
| `liquids[]` | `profiles` | 6 entries | `[1, 64]` objects | Per-liquid `LiquidProfileEntry` (`name`, canonical 36-char `uuid`, and all 24 `Data` fields) |

---

### 3.3 `Enthalpy.hpp` — Extensive Multiphase Conservation (Liquid ↔ Ice/Brine ↔ Boiling ↔ Evaporation)

**File:** `OrraMetal/Engine/Physics/Thermo/Enthalpy.hpp` (696 lines)

Instead of averaging temperatures across mixing parcels (which violates energy conservation when $c_p(T, S)$ or latent heats vary), OrraMetal transports an **extensive thermal inventory `Charge{ massKg, saltKg, enthalpyJ }`** referenced to liquid at `referenceK = 273.15 K` and `atmospherePa = 101325 Pa` (`pureDatumOffset()`). Disjoint transfers simply execute `chargeA += chargeB`.

#### 3.3.1 Phase-Change State Machine (`advance` & `evaporate`)

```mermaid
stateDiagram-v2
    [*] --> SinglePhaseLiquid: charge(profile, T, p, kg)
    SinglePhaseLiquid --> SinglePhaseLiquid: first*kg <= target <= last*kg\ninvert() via InverseWaterTable\n+ safeguarded Newton (<=32 iters)
    SinglePhaseLiquid --> PureIceSlush: target < first*kg AND saltKg == 0\nLinear fusion split m_liq = clamp((target - H_ice)/L_f, 0, kg)
    SinglePhaseLiquid --> BrineLiquidus: target < first*kg AND saltKg > 0\nPure solvent freezes -> concentrates brine up to maxSalt (42 g/kg)\nSecant/bisection (<=64 iters) along UNESCO 44 freezing curve
    PureIceSlush --> RejectedCooling: target < kg * h_ice\nUnspent cooling returned in Exchange.rejectedJ (< 0)
    BrineLiquidus --> SolubilityFloor: mass <= saltFloor(salt)\nStopped at 42 g/kg or minK; unspent heat in rejectedJ
    SinglePhaseLiquid --> PureBoiling: target > last*kg AND canBoil AND saltKg == 0\nExport vaporKg = min(kg, excess/(h_v - h_l)) at T_boil
    SinglePhaseLiquid --> BrineBoiling: target > last*kg AND canBoil AND saltKg > 0\nNonvolatile salt concentrates -> 2-pt Gauss-Legendre\nquadrature along rising T_boil(S) (<=56 iters)
    SinglePhaseLiquid --> CappedHotLiquid: target > last*kg AND !canBoil\nClamped at maxK; excess returned in rejectedJ (> 0)
    PureBoiling --> DryOut: left == 0; excess heat in rejectedJ (> 0)
    SinglePhaseLiquid --> EvaporativeCool: evaporate(requestedKg, heatJ)\nSolvent exports h_v = h_l(T) + L(T);\ncools/freezes remainder until energy bound
    EvaporativeCool --> PureIceSlush: Remainder hits freezing floor
    EvaporativeCool --> BrineLiquidus: Brine remainder concentrates & cools
```

#### 3.3.2 Key Algorithms & Exact Numerical Guarantees

- **Factored Saline Enthalpy Antiderivative (`SalineEnthalpyPoly`):** Integrates the cubic salinity correction $c_p(T, S) - c_p(T, 0)$ analytically from `273.15 K` in $u = 1.00025(T - 273.15)$, eliminating cancellation and running `4×` faster, with 4-wide NEON batch evaluation in `sensible4()`.
- **Precomputed Inverse-Enthalpy LUT (`InverseWaterTable`):** 512-segment cubic Hermite LUT $h \mapsto T$ at `101325 Pa` seeds `invert()` and `invert4()` within `< 1e-8 K` of the exact root (with linear pressure-shift precompensation `hAdj = h - (pa - atmospherePa) * 9.5e-4`), collapsing inversion to 1–2 Newton steps (`maxInvErr < 1e-10`). For `Family::Expansion`, `invert()` solves the quadratic in closed form via the stable conjugate root.
- **Brine Concentration During Boiling (`enthalpy::boil`):** As pure water vapor escapes a saline solution (`saltKg > 0`), salinity rises from $S_0$ toward `maxSalt = 0.042` (`42 g/kg`), raising $T_{\text{boil}}(S)$. `boil()` integrates exported vapor enthalpy along the path using exact **2-point Gauss–Legendre quadrature** at abscissae $u_1 = \frac{1}{2}(1 - 1/\sqrt{3}) = 0.21132486540518712$ and $u_2 = 0.7886751345948129$.
- **Energy-Conserving Evaporation (`evaporate`):** Ensures recipients only see solvent mass actually supported by available enthalpy (`maxEvapMassErr < 1e-14`, `maxEvapHeatErr < 1e-7`), using an exact closed-form energy-bound seed that collapses the 58-iteration outer bisection to 1–4 safeguarded secant/bisection iterations.

---

### 3.4 `Condensation.hpp` — Moist Air Exhaust Mixing & Pole-Free Condensation Solver

**Files:**
- `OrraMetal/Engine/Physics/Thermo/Condensation.hpp` (554 lines)
- `OrraMetal/Engine/Config/Physics/Thermo/condensation_config.json` (15 lines)
- Namespace: `engine::physics::thermo` & `engine::physics::thermo::moist`

#### 3.4.1 Hybrid WMO + IAPWS Quintic Saturation Table

Meteorological Magnus formulas overstate vapor pressure near `100 °C`. `moist::detail::SaturationTable` partitions saturation vapor pressure $e_{\text{sat}}(T_C)$ across two smooth quintic-Hermite bands:
1. **Low Band (`[-60 °C, 60 °C]`, 256 segments):** WMO meteorological curve $e(c) = 611.2\exp\!\big(\frac{17.62 c}{243.12 + c}\big)$ (`wmoJet`).
2. **High Band (`(60 °C, boilC]`, 128 segments):** Full IAPWS Wagner–Pruss steam curve (`steamJet`) up to exact atmospheric boiling temperature `boilC` where $e_{\text{sat}}(\text{boilC}) = 101325\text{ Pa}$ (solved to 60 bisection bits at static init).

#### 3.4.2 Pole-Free Safeguarded Newton–Raphson Condensation Equilibrium

When a hot moist vent parcel (humidity ratio `sourceQ` kg water / kg dry air) mixes at mass fraction `fraction` with ambient humid air (`Environment(tempC, relativeHumidity)`), latent heat released by condensing mass $m$ warms the mixture: $T(m) = T_u + r\cdot m$ where $r = L / (c_{p,d} + c_{p,v} q_t)$.  
Rather than solving $q_t - m = \frac{R_d}{R_v}\frac{e(T(m))}{P - e(T(m))}$ directly (which has a pole at $e \to P$ near `100 °C`), `Environment::condensed()` and 4-wide NEON `Environment::condensed4()` multiply through by $(P - e)$ to obtain the **strictly monotonic, pole-free residual**:

$$G(m) = (q_t - m)P - \left(q_t - m + \frac{R_d}{R_v}\right)e_{\text{sat}}(T_u + r\,m) = 0$$

$$G'(m) = -P + e_{\text{sat}}(T) - \left(q_t - m + \frac{R_d}{R_v}\right)r\,\frac{de_{\text{sat}}}{dT} < 0$$

Because $G'(m)$ is strictly negative on $[0, \min(q_t - q_s,\, \text{supplied},\, (100 - T_u)/r)]$, safeguarded Newton converges to machine tolerance (`1e-11 * P * (qt + Rd/Rv)`) in **2–4 iterations** (verified `maxCond4Diff < 1e-12` between scalar and NEON `condensed4`).

#### 3.4.3 Configuration Reference: `condensation_config.json`

| JSON Key | C++ Field (`CondensationConfig`) | Type | Default | Valid Range | Notes |
|---|---|---|---|---|---|
| `reference_pressure_pa` | `referencePressurePa` | `double` | `101325.0` | `[10000, 500000]` | Mirrors `moist::pressurePa` (note §8.2 compile-time const) |
| `latent_heat_j_kg` | `latentHeatJkg` | `double` | `2480000.0` | `[1e6, 4e6]` | Mirrors `moist::latentJkg` |
| `dry_air_cp_j_kg_k` | `dryAirCpJkgK` | `double` | `1005.0` | `[500, 2000]` | Mirrors `moist::dryCp` |
| `vapour_cp_j_kg_k` | `vapourCpJkgK` | `double` | `1850.0` | `[1000, 3000]` | Mirrors `moist::vapourCp` |
| `wmo_split_temp_c` | `wmoSplitTempC` | `double` | `60.0` | `[20, 90]` | Mirrors `SaturationTable::splitC` |
| `default_temp_c` | `defaultTempC` | `float` | `10.0` | `[-60, 80]` | Wired via `defaultAtmosphere()` |
| `default_relative_humidity` | `defaultRelativeHumidity` | `float` | `0.7` | `[0, 1]` | Wired via `defaultAtmosphere()` |
| `default_wind_mps` | `defaultWindMps` | `float` | `0.0` | `[0, 150]` | Wired via `defaultAtmosphere()` |
| `default_rain_rate_mm_hr` | `defaultRainRateMmHr` | `float` | `0.0` | `[0, 500]` | Wired via `defaultAtmosphere()` |
| `max_newton_iterations` | `maxNewtonIterations` | `uint32_t` | `16` | `[4, 128]` | Mirrors `condensed()` loop cap |
| `residual_tolerance_scale` | `residualToleranceScale` | `double` | `1e-11` | `[1e-15, 1e-4]` | Mirrors `gTol` multiplier |
| `bracket_tolerance_scale` | `bracketToleranceScale` | `double` | `1e-13` | `[1e-15, 1e-6]` | Mirrors `mTol` multiplier |

---

### 3.5 `WaveModes.hpp` — Viscous Capillary–Gravity Dispersion Modes on a No-Slip Rigid Bed

**File:** `OrraMetal/Engine/Physics/Thermo/WaveModes.hpp` (250 lines)  
**Reference:** Ghahraman & Bene (2023), eqs. 27, 34, and 42.

Given wavenumber $k$ (rad/m), liquid depth $h$ (m), gravity $g$, density $\rho$, surface tension $\sigma$, and dynamic viscosity $\mu$, `modes::surface(k, h, g, rho, sigma, mu)` computes the exact linear complex decay/oscillation eigenmode $s = -\gamma + i\omega$ across **four asymptotic and exact regimes**:

1. **Inviscid Restoring Frequency (`modes::Inputs`):**
   $$\omega_0 = \sqrt{k\left(g + \frac{\sigma k^2}{\rho}\right)\tanh(kh)}, \qquad \chi = \frac{\nu / h^2}{\omega_0}, \qquad y = \chi(1 + (kh)^2)$$
2. **Deep-Water Viscous Limit (`kh > 10`, `modes::deep`):** Solves $(q'^2 + 1)^2 - 4q' + P = 0$ where $P = (\omega_0 / (\nu k^2))^2$. Below the critical overdamping bifurcation $P_{\text{crit}} = 4r - r^{-2}$ ($r = 0.6823278038\ldots$, real root of $r^3 + r = 1$), the wave is non-oscillatory ($\omega = 0$) and relaxes purely exponentially at rate $\nu k^2 y(2 - y)$. Above $P_{\text{crit}}$, 5 Newton steps on $4X^2 + 4X - 1/X = P$ yield exact $\omega$, viscous decay rate $\nu k^2(2 - 1/\sqrt{X})$, and exact group velocity $d\omega/dk$.
3. **Weakly Damped Finite Depth (`y < 1e-5`):** Evaluates the analytical boundary-layer + bulk dissipation expansion (eq. 42) including the bottom Stokes boundary-layer damping $b = \sqrt{2\nu\omega_0}\,k / (2\sinh(2kh))$.
4. **General Finite-Depth Viscous Determinant (`modes::finite` & `modes::Bed`):** Solves the exact complex dispersion determinant in dimensionless frequency $z = s h^2 / \nu$ using a Taylor series around $|u| < 10^{-4}$ (`u = x + z`) to remove the removable singularity at $Q = 0$, seeding Newton from `calm`, `wave`, or `near` depending on resistance $y \gtrless \{0.45, 1.5, 48\}$.
5. **Packet Coalescence Guard & Two-Pole Dimple Settlement (`Dispersion::settle`):** Near oscillatory-to-overdamped root coalescence, monochromatic $d\omega/dk$ diverges; `surface()` automatically detects `groupMps > 2 * omega_0 / k` and replaces it with a finite-support wave-packet difference $\pm 18\%\ k$. `Dispersion::settle(cm, residualCmS, capCm, seconds)` integrates the two-pole surface dimple response with slow pole $\gamma_{\text{slow}} = \text{decayPerS}$ and compensating fast pole $\gamma_{\text{fast}} = \max(\gamma_{\text{slow}}, \omega_0^2 / \gamma_{\text{slow}})$.

#### C++20 Recipe: Evaluating Coupled Water Properties, Condensation & Ripple Settling

```cpp
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Engine/Physics/Thermo/WaveModes.hpp"

using namespace engine::physics::thermo;

void demoThermoPipeline() {
	// 1. Evaluate coastal seawater at 15 C, 1 atm + hydrostatic head at 12 m depth
	const Properties sea = evaluate( catalog::Seawater, 288.15, atmospherePa );
	const AtDepth deep12m = head( sea, /*depthM=*/12.0, /*downMps2=*/9.80665 );

	// 2. Mix 10 kg seawater at 15 C with 5 MJ heating -> check partial boiling + brine concentration
	const Charge parcel = charge( catalog::Seawater, 288.15, atmospherePa, 10.0 );
	const Exchange boiled = advance( catalog::Seawater, atmospherePa, parcel, /*heatJ=*/5.0e6 );

	// 3. Evaluate hot steam vent condensation in cold 6 C, 85% RH harbor air
	const moist::Environment harborAir( /*tempC=*/6.f, /*relativeHumidity=*/0.85f );
	const moist::Exhaust vent = moist::Exhaust::source( /*waterKg=*/0.35, /*volumeM3=*/1.0, /*K=*/365.0 );
	const double condensedFrac = harborAir.condensed( vent.ratio, /*fraction=*/0.25, /*excessK=*/18.0 );

	// 4. Compute exact viscous capillary-gravity ripple mode (lambda = 4 cm, depth = 3 mm pavement puddle)
	const double kRadM = 2.0 * std::numbers::pi / 0.04;
	const Dispersion ripple =
		modes::surface( kRadM, /*h=*/0.003, 9.80665, sea.densityKgM3, sea.tensionNm, sea.viscosityPaS );
	float dimpleCm = 0.25f, launchCmS = -1.8f;
	ripple.settle( dimpleCm, launchCmS, /*capCm=*/0.4f, /*seconds=*/1.f / 60.f );
	(void)deep12m; (void)boiled; (void)condensedFrac; (void)dimpleCm;
}
```

---

### 3.6 `CloudSample.h` — Dual C++20 / Metal Temperature-History Quadrature

**File:** `OrraMetal/Engine/Physics/Thermo/CloudSample.h` (28 lines)  
**Namespace:** `engine::physics::thermo`  
**Callers:** Engine-side air-history page integration (CPU) and continuous-release volumetric plume shading (Metal GPU)

- **Why It Exists:** A continuous vapor or thermal release records one solved temperature sample per equal-duration tick, with the newest temperature in the active packet (`kelvin`) and older ages stored contiguously newest-first inside the same page (`earlier[offset + lag - 1]`). When a SIMD group or render sweep evaluates `lanes` sample lanes across `ticks` recorded ages (`0 <= lane < lanes`, `0 <= ticks <= lanes`), `ticks` generally does **not** evenly divide `lanes` — assigning a flat weight of `1.0` per lane would over-weight ages that happen to receive an extra lane. `CloudSample.h` provides one bit-identical C++20 and Metal Shading Language (`#ifdef __METAL_VERSION__`) quadrature function so CPU history analysis and GPU plume shading agree exactly.
- **Types & Address-Space ABI:**
  - `struct CloudSample { float kelvin, weight; };`
  - `using PriorTemperatures = const device float*;` under `__METAL_VERSION__`, and `const float*` on host C++.
- **Exact Quadrature Formula (`cloudSample(lane, lanes, ticks, kelvin, earlier, offset)`):**
  - If `ticks <= 1u`, immediately returns `{ kelvin, 1.f }` without indexing `earlier`.
  - Otherwise maps `lane` to its contiguous age bin `lag = lane * ticks / lanes` (`lag == 0` selects the current packet `kelvin`; `lag > 0` selects `earlier[offset + lag - 1u]`), computes the exact half-open lane interval owned by that age:
    $$\text{first} = \left\lfloor\frac{\text{lag}\cdot\text{lanes} + \text{ticks} - 1}{\text{ticks}}\right\rfloor, \qquad \text{last} = \left\lfloor\frac{(\text{lag}+1)\cdot\text{lanes} + \text{ticks} - 1}{\text{ticks}}\right\rfloor$$
    and returns normalized quadrature weight $w = \frac{\text{lanes}}{\text{ticks}\cdot(\text{last} - \text{first})}$. Every equal-duration age sums to exact weight $\text{lanes}/\text{ticks}$ across its assigned lanes (`sum` over all `lanes` equals `lanes`), eliminating remainder aliasing for arbitrary non-dividing `(lanes, ticks)` pairs.

---
## 4. Frontier `SparseFluidVdb` — Sparse 8³ Brick 3D VDB Gas, BFECC & Reactive Combustion/Steam

**Files:**
- Shared CPU/GPU ABI: `OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.h` (271 lines)
- Host Controller, Config & VRAM Accounting: `OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp` (279 lines)
- Metal Compute Shaders: `OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.metal` (875 lines)
- Config Mirror: `OrraMetal/Engine/Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json` (41 lines)
- Verification Harness: `OrraMetal/tests/FrontierFluidsTest.mm` (Proof 1)
- Namespace: `engine::physics::fluids::frontier`

---

### 4.1 Sparse 8×8×8 Brick Topology & Zero-Empty-Space Memory Architecture

A dense `256×256×128` (`8,388,608` voxels) FP32 3D fluid grid (UE 5.9 Niagara Grid3D Gas baseline, `≥ 64 B/voxel` across velocity ping-pong, pressure ping-pong, divergence, and 4 scalar fields) requires **`512.0 MiB`** of GPU VRAM regardless of whether smoke occupies 1% or 100% of the world. `SparseFluidVdb` replaces dense voxel allocations with a **two-level sparse brick page table**:

1. **Coarse Page Table (`brickTable`, `uint32_t[]`):** Default `32×32×16 = 16,384` brick entries = **`64 KiB`** covering `64 × 64 × 32 m` at `voxel_dx_m = 0.25 m` (each brick spans `2.0 × 2.0 × 2.0 m`). Unallocated space holds `kVdbEmptyBrick = 0xFFFFFFFFu` (`0 B` in pool!).
2. **On-Demand `8×8×8` Brick Pool (`kVdbBrickVoxelCount = 512`):**
   - `velDivA/B` (`half4[512]` = `4,096 B/brick`): `xyz = velocity (m/s)`, `w = |ω|` vorticity magnitude (or residual div).
   - `chemA/B` (`half4[512]` = `4,096 B/brick`): `x = fuel`, `y = tempExcessK` (above `ambientTempK`), `z = soot`, `w = steam`.
   - **Canonical Active State:** Exactly **`kVdbBrickStateBytes = 8,192 B` (`8 KiB/brick`)**.
   - **Transient Scratch Buffers:** `scratchA` (`float2[512]` = `4,096 B/brick`, aliased between BFECC forward velocity `half4` and FP32 Red-Black SOR `float2(pressure, divergence)`) + `scratchB` (`half4[512]` = `4,096 B/brick`, BFECC forward chemistry) → **`24 KiB/brick`** total working set (`A` 8 KiB + `B` 8 KiB + `scratchA/B` 8 KiB).
   - **Default 512-Brick Pool VRAM:** `64 KiB` page table + `512 × 24 KiB = 12.0 MiB` working pool + `14.5 KiB` metadata ≈ **`12.08 MiB` total** (**`42.4×` less VRAM** than UE 5.9's `512 MiB`, while canonical active state during a typical campfire/wagon blaze is `< 5%` of even a dense half-precision grid!).

#### Voxel Addressing & Exact Byte-Offset ABI Diagrams

```text
Virtual Voxel (vx, vy, vz) -> Pool Offset Bit Mapping (SparseFluidVdb.h:257-267)
  Coarse Brick Coord:  (bx, by, bz) = (vx >> 3, vy >> 3, vz >> 3)
  Local Voxel Coord:   (lx, ly, lz) = (vx & 7,  vy & 7,  vz & 7)
  Coarse Table Index:  cIdx = (bz * brickDimY + by) * brickDimX + bx
  Brick Slot:          slot = brickTable[cIdx]   (0xFFFFFFFFu = EMPTY, 0xFFFFFFFEu = PENDING CAS)
  Pool Voxel Offset:   off  = (slot << 9) | (lz << 6) | (ly << 3) | lx

  off [31..0] bit layout:
  ┌──────────────────────────────────┬───────────┬───────────┬───────────┐
  │         brickSlot [31..9]        │ lz [8..6] │ ly [5..3] │ lx [2..0] │
  └──────────────────────────────────┴───────────┴───────────┴───────────┘

VdbActiveBrickInfo (16 bytes)               VdbIndirectDispatch (32 bytes — MTL indirect header)
+0x00: bx(u16)  by(u16)  bz(u16) flags(u16) +0x00: tgPerGridX(u32) tgPerGridY(u32) tgPerGridZ(u32) activeBrickCount(u32)
+0x08: brickSlot(u32)   idleFrames(u32)     +0x10: peakBrickCount  overflowCount   activeHotBricks pad0

VdbEmitterGpu (64 bytes — 4 x 16B)          VdbRadiantProbeGpu / VdbRadiantHeatSample (32 bytes each)
+0x00: posAndRadiusM   (x,y,z m; w=rad m)   Probe +0x00: posAndRadiusM (xyz m, w=radius m)
+0x10: velAndWaterRate (xyz m/s; w=H2O kg/m3/s)   +0x10: normalAndEmissivity (xyz normal, w=eps [0..1])
+0x20: chemRates       (fuel/s, dT_K, soot, stm) Sample +0x00: (radFluxWm2, convFluxWm2, tGasK, steam)
+0x30: typeAndFlags    (type, act, ovrVel, 0)           +0x10: (soot, fuel, gasSpeedMps, activeMask)

VdbSimParams (176 bytes — 11 x 16B, static_assert == 176)
+0x00: brickDimX    brickDimY    brickDimZ     maxActiveBricks
+0x10: emitterCount probeCount   useBfecc      parity (repurposed as innerSweeps in RB-SOR!)
+0x20: pressureIter stepIndex    enableCombust enableVorticity
+0x30: originX      originY      originZ       voxelDxM
+0x40: invVoxelDxM  dtS          velocityDamp  scalarDamping
+0x50: vorticityEps bfeccClamp   ignitionTempK ignitionSoftBandK
+0x60: arrhPreExp   arrhActivK   heatReleaseK  sootYieldPerFuel
+0x70: combExpScale maxTempExK   quenchLatentK quenchDirectK
+0x80: quenchFuelSu steamYield   steamExpScale sootO2Depletion
+0x90: steamO2Depl  thermBuoy    steamBuoy     sootGravity
+0xA0: radCoolRate  ambientTempK sorOmega      haloActivationEps
```

**Enums (`SparseFluidVdb.h`):**
- `VdbEmitterType`: `VdbEmitterFuelFire = 0`, `VdbEmitterSmokeSteam = 1`, `VdbEmitterWaterQuench = 2`, `VdbEmitterScalarPulse = 3`.
- `VdbBrickFlags`: `VdbBrickActive = 1 << 0`, `VdbBrickHasHotFlame = 1 << 1`, `VdbBrickHaloAllocated = 1 << 2`.

---

### 4.2 Lock-Free GPU Brick Allocation & Lifecycle State Machine

```mermaid
stateDiagram-v2
    [*] --> Empty: vdbResetPageTable writes\nkVdbEmptyBrick (0xFFFFFFFFu)\n& vdbZeroBrickPools zeroes pool
    Empty --> PendingCAS: Thread claims coarse entry via\natomic_compare_exchange_weak\n0xFFFFFFFFu -> 0xFFFFFFFEu
    PendingCAS --> OverflowRejected: atomic_fetch_add(activeBrickCount)\n>= maxActiveBricks\nRollback count, ++overflowCount,\nrestore 0xFFFFFFFFu
    OverflowRejected --> Empty: Non-silent overflow counter\nreadable on CPU via VdbIndirectDispatch
    PendingCAS --> ActiveEmitter: Slot claimed by vdbAllocateEmitterBricks\n(1-brick safety margin around emitter AABB)\nFlags = VdbBrickActive | Optional HasHotFlame
    PendingCAS --> ActiveHalo: Slot claimed by vdbProjectAndExpandHalo\n(neighbor boundary energy > haloActivationEps)\nFlags = VdbBrickActive | VdbBrickHaloAllocated
    ActiveEmitter --> ActiveSimulating: Indirect dispatch executes 1 TG (8x8x4)\nper activeBrickCount entry
    ActiveHalo --> ActiveSimulating: Immediately zero-initialized from reset pool;\nparticipates in next frame BFECC + SOR
    ActiveSimulating --> ActiveSimulating: Steady simulation\n(Note: idleFrames initialized to 0;\nGPU reclamation requires reset() or host compaction)
    ActiveSimulating --> Empty: Full domain reset()\n(vdbResetPageTable + vdbZeroBrickPools)
```

> **Lifecycle Transparency Note:** `VdbActiveBrickInfo::idleFrames` is present in the 16-byte ABI and initialized to `0u` on allocation (`SparseFluidVdb.metal:145`), and `VdbIndirectDispatch::activeHotBrickCount` is reserved in the 32-byte header (`SparseFluidVdb.h:95`), but **the current shader suite in `SparseFluidVdb.metal` does not yet include a GPU brick-reclamation/compaction pass**. For long-running open-world fires that migrate across dozens of meters, monitor `VdbIndirectDispatch::activeBrickCount` and `overflowCount` on the host and either size `max_active_bricks` via JSON config (supported up to `8,388,607`!) or invoke `reset()` when all emitters extinguish.

---

### 4.3 Multi-Pass GPU Simulation Pipeline & Physics Equations

```mermaid
flowchart LR
    P1["Pass 1: vdbAllocateEmitterBricks\nCoarse 3D Dispatch (4x4x4 TG)\n1-brick margin around emitters"] --> P2["Pass 2: vdbInjectEmitters\nIndirect Dispatch (8x8x4 TG)\nSmoothstep / Gaussian pulse into A"]
    P2 --> P3A["Pass 3A: vdbAdvectDualForward\nIndirect Dispatch (8x8x4 TG)\nSemi-Lagrangian A -> scratchA/B\n(or A -> B if !useBfecc)"]
    P3A --> P3B["Pass 3B: vdbAdvectDualBfeccCorrect\nIndirect Dispatch (8x8x4 TG)\nRewind + 8-corner Min/Max Clamp\n(A, scratch) -> B"]
    P3B --> P4["Pass 4: vdbCombustionBuoyancyVorticity\nArrhenius Fire + Water Flash Quench\nStefan-Boltzmann + Buoyancy + Fedkiw Vort\nB -> A + scratchA.y (expansionDiv)"]
    P4 --> P5["Pass 5: vdbComputeDivergence\nCentral-diff div - expansionDiv\n-> scratchA = float2(0, rhs*dx^2)"]
    P5 --> P6["Pass 6: vdbRedBlackPressureTiled (x3)\n6 KiB SRAM sP[1000]+sRhs[512]\n4 inner RB-SOR sweeps/pass = 12 sweeps"]
    P6 --> P7["Pass 7: vdbProjectAndExpandHalo\nv -= grad(p) + floor z=0 clamp\n+ 6-face atomic halo brick growth"]
    P7 --> P9["Pass 9: vdbSampleRadiantHeat\nPer-probe trilinear sample\nStefan-Boltzmann + Convective W/m^2"]
```

```mermaid
sequenceDiagram
    participant Host as CPU Command Encoder
    participant GPU as M5 Max 40-Core Compute
    participant Pool as Brick Pool (A/B + Scratch)
    participant Probe as ThermomechanicalPhase Probes

    Host->>GPU: [Optional step 0 / moved emitter] vdbAllocateEmitterBricks
    GPU->>Pool: Lock-free CAS into brickTable & VdbIndirectDispatch.tgPerGridX
    Host->>GPU: Indirect: vdbInjectEmitters (velDivA, chemA)
    Host->>GPU: Indirect: vdbAdvectDualForward (A -> scratchA/B)
    Host->>GPU: Indirect: vdbAdvectDualBfeccCorrect (A + scratch -> velDivB, chemB)
    Host->>GPU: Indirect: vdbCombustionBuoyancyVorticity (B -> A, expansionDiv -> scratchA.y)
    Host->>GPU: Indirect: vdbComputeDivergence (velDivA + expansionDiv -> scratchA.y)
    loop 3 Outer Sync Passes (rbParams.parity = 4 inner sweeps)
        Host->>GPU: Indirect: vdbRedBlackPressureTiled (6 KiB SRAM RB-SOR on scratchA.x)
    end
    Host->>GPU: Indirect: vdbProjectAndExpandHalo (velDivA -= grad(p), allocate neighbor bricks)
    Host->>GPU: vdbSampleRadiantHeat (N probes)
    GPU-->>Probe: Write VdbRadiantHeatSample (radFlux, convFlux, T_gas, steam, soot, fuel, speed)
```

#### Exact Governing Physics Equations in `SparseFluidVdb.metal`

1. **Fused Dual-Field 2nd-Order BFECC (`vdbAdvectDualForward` + `vdbAdvectDualBfeccCorrect`):**  
   Both `velDiv` and `chem` share one departure coordinate $\mathbf{x}_b = \mathbf{x} - \mathbf{v}_n \frac{\Delta t}{\Delta x}$ and one 8-corner sparse page-table lookup (`vdbSampleDualTrilinearWithBounds`), cutting advection passes from 4 to 2:
   $$\hat{\phi} = \mathrm{Trilin}(\phi_n,\, \mathbf{x} - \mathbf{s}), \qquad \tilde{\phi} = \mathrm{Trilin}(\hat{\phi},\, \mathbf{x} + \mathbf{s})$$
   $$\phi_{\text{corr}} = \mathrm{clamp}\!\left(\hat{\phi} + \frac{1}{2}(\phi_n - \tilde{\phi}),\; \phi_{\min}^{(8)},\; \phi_{\max}^{(8)}\right), \qquad \phi_{n+1} = \mathrm{mix}(\hat{\phi},\, \phi_{\text{corr}},\, \text{bfeccClampStrength})$$
   **Verified Result (`FrontierFluidsTest.mm` Proof 1A):** Over 20 diagonal advection steps, BFECC preserves `≥ 1.5×` sharper peak scalar gradient $|\nabla c|$ and `> 1.25×` higher peak amplitude than 1st-order semi-Lagrangian advection without overshoot.

2. **Coupled Arrhenius Exothermic Combustion (`vdbCombustionBuoyancyVorticity`, lines 490–505):**  
   With absolute temperature $T = T_{\text{amb}} + \Delta T$ and local oxygen fraction depleted by soot and steam:
   $$Y_{\text{O}_2} = \mathrm{clamp}\!\left(1 - k_{\text{soot}}\,\text{soot} - k_{\text{steam}}\,\text{steam},\; 0.05,\; 1.0\right)$$
   $$g_{\text{ign}} = \mathrm{smoothstep}\!\left(T_{\text{ign}} - \Delta T_{\text{band}},\; T_{\text{ign}} + \Delta T_{\text{band}},\; T\right)$$
   $$k_{\text{Arrh}} = A_{\text{pre}}\,\exp\!\left(-\frac{E_a / R}{\max(250,\, T)}\right) g_{\text{ign}}, \qquad \Delta F = \min\!\big(F,\, F \cdot Y_{\text{O}_2} \cdot k_{\text{Arrh}} \cdot \Delta t\big)$$
   $$F \leftarrow F - \Delta F, \quad \Delta T \leftarrow \min(\Delta T_{\max},\, \Delta T + Q_{\text{comb}}\,\Delta F), \quad \text{soot} \leftarrow \min(10,\, \text{soot} + Y_{\text{soot}}\,\Delta F)$$
   Exothermic thermal expansion injects a positive divergence source into the pressure Poisson RHS:
   $$(\nabla\cdot\mathbf{v})_{\text{exp}} \mathrel{+}= s_{\text{comb}}\,\frac{\Delta F}{\max(10^{-5}, \Delta t)}$$

3. **Endothermic Water-to-Steam Flash Quenching (lines 508–540):**  
   For every active `VdbEmitterWaterQuench` overlapping the voxel (`waterIn = flux * smoothW * dt`):
   $$w_{\text{vap}} = \min\!\left(w_{\text{in}},\; \frac{\max(0,\, T - 373.15)}{\max(1,\, L_{\text{quench}})}\right), \qquad w_{\text{rem}} = \max(0,\, w_{\text{in}} - w_{\text{vap}})$$
   $$\Delta T \leftarrow \max(0,\, \Delta T - w_{\text{vap}} L_{\text{quench}} - w_{\text{rem}} C_{\text{direct}}), \qquad F \leftarrow F \cdot \exp(-k_{\text{supp}}\,w_{\text{in}})$$
   $$\text{steam} \leftarrow \min(10,\, \text{steam} + Y_{\text{steam}}\,w_{\text{vap}}), \qquad (\nabla\cdot\mathbf{v})_{\text{exp}} \mathrel{+}= s_{\text{steam}}\,\frac{w_{\text{vap}}}{\max(10^{-5}, \Delta t)}$$

4. **Radiative Cooling, Buoyancy & Fedkiw (2001) Vorticity Confinement (lines 543–575):**
   - Stefan–Boltzmann cooling normalized to `1000 K`: $\Delta T \leftarrow \max\!\big(0,\, \Delta T - 1000\,r_{\text{rad}}[(T/1000)^4 - (T_{\text{amb}}/1000)^4]\Delta t\big)$.
   - Vertical buoyancy acceleration (Z-up): $a_z = \beta_T \Delta T + \beta_{\text{steam}}\,\text{steam} - g_{\text{soot}}\,\text{soot}$.
   - Fedkiw 3D vorticity confinement: $\mathbf{v} \leftarrow \mathbf{v} + (\hat{\boldsymbol{\eta}} \times \boldsymbol{\omega})\,\varepsilon_{\text{vort}}\,\Delta x\,\Delta t$ where $\boldsymbol{\eta} = \nabla|\boldsymbol{\omega}|$.
   - Direct per-step damping: `velDiv.xyz *= p.velocityDamping`, `{fuel, soot, steam} *= p.scalarDamping` (note: unlike `FluidGasCompute.metal` Air, `SparseFluidVdb` multiplies directly by `0.996` / `0.995` per step!).

5. **6 KiB Threadgroup-SRAM Tiled Red-Black SOR (`vdbRedBlackPressureTiled`, lines 636–717):**  
   Each `(8, 8, 4)` threadgroup (256 threads = 8 SIMD groups) loads one `8×8×8` brick + 6× `(8×8)` neighbor halo faces into `sP[1000]` (4,000 B) and `sRhs[512]` (2,048 B) = **`6,048 B` SRAM**. Each inner Red or Black half-sweep maps 1 thread to 1 exact-parity voxel via `lz = (lTid.z << 1) | ((lx + ly + col) & 1)` for **100% SIMD lane occupancy with zero branch divergence**, executing `innerSweeps = max(1, p.parity)` (default `4`) full sweeps before writing back (`3 outer passes × 4 inner sweeps = 12 sweeps` with `8×` fewer global barriers). Open empty neighbor bricks enforce atmospheric Dirichlet $p = 0$; solid floor `z == 0` enforces Neumann $\partial p/\partial z = 0$ (`denom = 5.f` instead of `6.f`).

6. **Dynamic 6-Face Halo Expansion (`vdbProjectAndExpandHalo`, lines 744–838):**  
   Fuses velocity projection (`v -= grad(p)`, Neumann `pZm = pSelf` at `z == 0`) with border-voxel activity scanning:
   $$E_{\text{halo}} = \text{fuel} + 0.005\,\Delta T + \text{soot} + \text{steam} + 0.05\,|\mathbf{v}| > \text{haloActivationEps}$$
   If any voxel on any of the 6 brick faces (`lx ∈ {0,7}`, `ly ∈ {0,7}`, `lz ∈ {0,7}`) exceeds `haloActivationEps`, thread `(0,0,0)` calls `vdbTryAllocateBrick` for the corresponding neighbor bricks with `VdbBrickHaloAllocated`.

7. **Radiant & Convective Heat Export (`vdbSampleRadiantHeat`, lines 844–875):**  
   Bridges directly into `ThermomechanicalPhase` (`ThermoEnvForcing::tempHeatRainQuench.y`) at arbitrary world probe positions:
   $$\varepsilon_{\text{flame}} = \mathrm{clamp}\!\big(\varepsilon_{\text{recv}}\cdot(0.25 + 0.75\min(1,\, \text{soot} + \text{fuel})),\; 0.05,\; 0.98\big)$$
   $$q''_{\text{rad}} = \varepsilon_{\text{flame}}\,\sigma_{\text{SB}}\,\max(0,\, T_{\text{gas}}^4 - T_{\text{amb}}^4), \qquad q''_{\text{conv}} = \left(12 + 8\sqrt{|\mathbf{v}|}\right)\Delta T$$

---

### 4.4 `SparseFluidVdb.metal` Kernel Binding Table

| Kernel | Dispatch Mode & TG | Buffer Bindings `[[buffer(N)]]` |
|---|---|---|
| `vdbResetPageTable` | 1D `brickDimX*Y*Z`, TG `(256,1,1)` | `0`: `brickTable`, `1`: `VdbIndirectDispatch`, `2`: `VdbSimParams` |
| `vdbZeroBrickPools` | 1D `maxActiveBricks*512`, TG `(256,1,1)` | `0`: `velDivA`, `1`: `chemA`, `2`: `velDivB`, `3`: `chemB`, `4`: `scratchA`, `5`: `scratchB`, `6`: `VdbSimParams` |
| `vdbAllocateEmitterBricks` | 3D `(brickDimX,Y,Z)`, TG `(4,4,4)` | `0`: `brickTable (atomic)`, `1`: `activeBricks`, `2`: `indirect (atomic)`, `3`: `emitters`, `4`: `VdbSimParams` |
| `vdbInjectEmitters` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `activeBricks`, `1`: `indirect`, `2`: `emitters`, `3`: `velDivA`, `4`: `chemA`, `5`: `VdbSimParams` |
| `vdbAdvectDualForward` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `brickTable`, `1`: `activeBricks`, `2`: `indirect`, `3`: `velSrc`, `4`: `chemSrc`, `5`: `velDst (scratchA or velDivB)`, `6`: `chemDst (scratchB or chemB)`, `7`: `VdbSimParams` |
| `vdbAdvectDualBfeccCorrect` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `brickTable`, `1`: `activeBricks`, `2`: `indirect`, `3`: `velSrc`, `4`: `chemSrc`, `5`: `velHatField (scratchA)`, `6`: `chemHatField (scratchB)`, `7`: `velDst (velDivB)`, `8`: `chemDst (chemB)`, `9`: `VdbSimParams` |
| `vdbCombustionBuoyancyVorticity` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `brickTable`, `1`: `activeBricks`, `2`: `indirect`, `3`: `emitters`, `4`: `velDivB`, `5`: `chemB`, `6`: `velDivA`, `7`: `chemA`, `8`: `scratchA`, `9`: `VdbSimParams` |
| `vdbComputeDivergence` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `brickTable`, `1`: `activeBricks`, `2`: `indirect`, `3`: `velDivA`, `4`: `scratchA`, `5`: `VdbSimParams` |
| `vdbRedBlackPressureTiled` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `brickTable`, `1`: `activeBricks`, `2`: `indirect`, `3`: `scratchA`, `4`: `VdbSimParams (parity=innerSweeps)` |
| `vdbProjectAndExpandHalo` | Indirect `VdbIndirectDispatch`, TG `(8,8,4)` | `0`: `brickTable (atomic)`, `1`: `activeBricks`, `2`: `indirect (atomic)`, `3`: `scratchA`, `4`: `velDivA`, `5`: `chemA`, `6`: `VdbSimParams` |
| `vdbSampleRadiantHeat` | 1D `probeCount`, TG `(min(64,N),1,1)` | `0`: `brickTable`, `1`: `velDivA`, `2`: `chemA`, `3`: `probes`, `4`: `outSamples`, `5`: `VdbSimParams` |

---

### 4.5 Configuration Reference: `sparse_fluid_vdb_config.json`

File: `OrraMetal/Engine/Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json` (`schema_version: 1`)

| JSON Key | C++ Field (`SparseFluidVdbConfig`) | Type | Default | Valid Range | Purpose |
|---|---|---|---|---|---|
| `brick_dim_x` / `y` / `z` | `brickDimX` / `Y` / `Z` | `uint32_t` | `32` / `32` / `16` | `[1, 65535]` | Coarse page-table brick dimensions (`256×256×128` virtual voxels) |
| `max_active_bricks` | `maxActiveBricks` | `uint32_t` | `512` | `[1, 8388607]` | GPU pool capacity (`512 × 24 KiB = 12.0 MiB` working set) |
| `max_emitters` | `maxEmitters` | `uint32_t` | `32` | `[1, 1048576]` | Max active `VdbEmitterGpu` descriptors |
| `max_radiant_probes` | `maxRadiantProbes` | `uint32_t` | `64` | `[1, 16777216]` | Max `VdbRadiantProbeGpu` heat flux probes |
| `pressure_iterations` | `pressureIterations` | `uint32_t` | `12` | `[0, 4096]` | Total RB-SOR sweeps (`ceil(iters/4)` outer dispatches × 4 SRAM sweeps) |
| `use_bfecc` | `useBfecc` | `bool` | `true` | `bool` | Enable 2nd-order dual-field BFECC vs 1st-order semi-Lagrangian |
| `enable_combustion` | `enableCombustion` | `bool` | `true` | `bool` | Enable Arrhenius reaction, water quenching, cooling & buoyancy |
| `enable_vorticity` | `enableVorticity` | `bool` | `true` | `bool` | Enable Fedkiw 3D vorticity confinement |
| `voxel_dx_m` | `voxelDxM` | `float` | `0.25` | `[0.02, 4.0]` | Voxel spacing $\Delta x$ (m); brick span = `8 * voxelDxM = 2.0 m` |
| `dt_s` | `dtS` | `float` | `0.0166667` | `[1e-4, 0.1]` | Simulation step $\Delta t$ (s) |
| `velocity_damping` | `velocityDamping` | `float` | `0.996` | `[0.8, 1.0]` | Per-step velocity retention multiplier |
| `scalar_damping` | `scalarDamping` | `float` | `0.995` | `[0.8, 1.0]` | Per-step fuel/soot/steam retention multiplier |
| `vorticity_eps` | `vorticityEps` | `float` | `0.35` | `[0.0, 5.0]` | Fedkiw vorticity confinement strength $\varepsilon$ |
| `bfecc_clamp_strength` | `bfeccClampStrength` | `float` | `1.0` | `[0.0, 1.0]` | Blend between 1st-order SL (`0`) and clamped BFECC (`1`) |
| `ambient_temp_k` | `ambientTempK` | `float` | `293.15` | `[200.0, 400.0]` | Ambient air temperature $T_{\text{amb}}$ (20 °C) |
| `ignition_temp_k` | `ignitionTempK` | `float` | `520.0` | `[350.0, 1500.0]` | Center temperature of smooth ignition gate (K) |
| `ignition_soft_band_k` | `ignitionSoftBandK` | `float` | `45.0` | `[1.0, 300.0]` | Half-width of smoothstep ignition ramp (K) |
| `arrhenius_pre_exp_per_s` | `arrheniusPreExpPerS` | `float` | `18.0` | `[0.1, 500.0]` | Pre-exponential Arrhenius frequency factor $A$ ($\text{s}^{-1}$) |
| `arrhenius_activation_k` | `arrheniusActivationK` | `float` | `1400.0` | `[100.0, 20000.0]` | Activation temperature $E_a / R$ (K) |
| `combustion_heat_release_k` | `combustionHeatReleaseK` | `float` | `1450.0` | `[50.0, 5000.0]` | Temperature rise $\Delta T$ per unit burned fuel (K) |
| `soot_yield_per_fuel` | `sootYieldPerFuel` | `float` | `0.65` | `[0.0, 10.0]` | Soot generated per unit burned fuel |
| `combustion_expansion_scale` | `combustionExpansionScale` | `float` | `1.35` | `[0.0, 20.0]` | Divergence expansion injection per fuel burn rate |
| `max_temp_excess_k` | `maxTempExcessK` | `float` | `1900.0` | `[200.0, 5000.0]` | Peak adiabatic flame temperature excess clamp (K) |
| `quench_latent_cooling_k` | `quenchLatentCoolingK` | `float` | `680.0` | `[50.0, 3000.0]` | Endothermic temperature drop per unit flash-vaporized water (K) |
| `quench_direct_cooling_k` | `quenchDirectCoolingK` | `float` | `140.0` | `[0.0, 1000.0]` | Sensible cooling per unit unvaporized liquid water (K) |
| `quench_fuel_suppression` | `quenchFuelSuppression` | `float` | `4.5` | `[0.0, 50.0]` | Exponential fuel wetting suppression rate |
| `steam_yield_per_water` | `steamYieldPerWater` | `float` | `2.6` | `[0.1, 20.0]` | Steam density produced per unit vaporized water |
| `steam_expansion_scale` | `steamExpansionScale` | `float` | `2.2` | `[0.0, 20.0]` | Steam flash volumetric divergence expansion multiplier |
| `soot_o2_depletion` | `sootO2Depletion` | `float` | `0.35` | `[0.0, 5.0]` | Oxygen depletion weight of soot |
| `steam_o2_depletion` | `steamO2Depletion` | `float` | `0.55` | `[0.0, 5.0]` | Oxygen smothering weight of steam |
| `thermal_buoyancy_mps2_per_k` | `thermalBuoyancyMps2PerK` | `float` | `0.018` | `[0.0, 0.5]` | Thermal upward acceleration ($\text{m s}^{-2}\text{ K}^{-1}$) |
| `steam_buoyancy_mps2` | `steamBuoyancyMps2` | `float` | `7.5` | `[0.0, 40.0]` | Steam plume upward buoyancy ($\text{m/s}^2$) |
| `soot_gravity_mps2` | `sootGravityMps2` | `float` | `0.45` | `[0.0, 20.0]` | Heavy soot settling acceleration ($\text{m/s}^2$) |
| `radiative_cooling_rate_per_s` | `radiativeCoolingRatePerS` | `float` | `0.14` | `[0.0, 10.0]` | Normalized $T^4$ radiative cooling coefficient ($\text{s}^{-1}$) |
| `sor_omega` | `sorOmega` | `float` | `1.55` | `[0.5, 1.95]` | Red-Black SOR over-relaxation parameter $\omega$ |
| `halo_activation_eps` | `haloActivationEps` | `float` | `0.008` | `[1e-5, 1.0]` | Boundary energy threshold to allocate adjacent sparse bricks |

#### Production C++20 Recipe: Bonfire + Water Quench + Radiant Heat Export

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp"
#include <vector>

using namespace engine::physics::fluids::frontier;

void setupBurningWagonVdb( engine::core::ConfigRegistry& registry ) {
	const auto res = SparseFluidVdbConfig::loadDefaultConfig( registry );
	const SparseFluidVdbConfig cfg = res ? *res.value() : SparseFluidVdbConfig{};

	std::vector<VdbEmitterGpu> emitters = {
		// Active fire core: 1.2 m radius, 6.5/s fuel rate, 380 K pilot excess, 0.35/s soot
		makeFuelFireEmitter( { 32.f, 32.f, 3.0f }, 1.2f, { 0.f, 0.f, 0.2f }, 6.5f, 380.f, 0.35f ),
		// Optional water hose quench spraying 14 kg/(m^3*s) into fire core -> steam flash
		makeWaterQuenchEmitter( { 32.f, 32.f, 3.2f }, 1.8f, { 0.f, 0.f, 0.3f }, 14.f ),
	};
	std::vector<VdbRadiantProbeGpu> probes = {
		// Overhead timber canopy probe feeding ThermomechanicalPhase charring/ignition
		makeRadiantProbe( { 32.f, 32.f, 4.5f }, 0.5f, { 0.f, 0.f, -1.f }, /*emissivity=*/0.90f ),
	};

	const VdbSimParams simParams = makeVdbSimParams(
		cfg, /*originM=*/{ 0.f, 0.f, 0.f }, uint32_t( emitters.size() ), uint32_t( probes.size() ), 0u );
	const SparseVdbMemoryFootprint mem = computeSparseVdbMemoryFootprint( cfg, /*activeBricks=*/64u );
	// Feed simParams, emitters, probes to Metal indirect compute pipeline (see FrontierFluidsTest.mm).
	(void)simParams; (void)mem;
}
```

---

## 5. Frontier `ApicFlipLiquid` — 32 B/Particle 3D APIC/FLIP Free-Surface Liquid & Curvature-Flow Optics

**Files:**
- Shared CPU/GPU ABI: `OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.h` (381 lines)
- Host Controller, Config, Phase Presets & Memory Accounting: `OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp` (337 lines)
- Metal Compute Shaders: `OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.metal` (1,027 lines)
- Config Mirror: `OrraMetal/Engine/Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json` (48 lines)
- Verification Harness: `OrraMetal/tests/FrontierFluidsTest.mm` (Proof 2)

---

### 5.1 Exact 32-Byte Dynamic-Scaled Affine Particle Layout (`16×` Smaller Than UE 5.9)

A conventional FP32 APIC particle stores position (12 B) + velocity (12 B) + full $3\times 3$ affine matrix $\mathbf{C}_p$ (36 B) + phase/flags (8 B) = `68 B` raw, and UE 5.9 Niagara FLIP double-buffered particle attribute streams consume **`512 B/particle`**. `ApicLiquidParticle` compresses full sub-millimeter position, FP16 velocity, phase/flags, AND all 9 entries of the affine velocity gradient $\mathbf{C}_p$ into **exactly 32 bytes** (two coalesced 128-bit GPU cache transactions):

```text
ApicLiquidParticle (32 bytes, alignas(16), static_assert == 32)
+0x00 ┌──────────────┬──────────────┬──────────────┬────────────────────────────────────────┐
      │  posX (f32)  │  posY (f32)  │  posZ (f32)  │           flagsPhaseScale (u32)        │
      │   4 bytes    │   4 bytes    │   4 bytes    │ [0..7]flags [8..15]phase [16..31]f16(S)│
+0x10 ├──────────────┴──────────────┼──────────────┴───────────────────┬────────────────────┤
      │      velAndC22 (half4)      │          affineC0 (u32)          │   affineC1 (u32)   │
      │ vx(f16) vy(f16) vz(f16) C22 │ snorm8: (C00, C01, C02, C10) * S │ (C11,C12,C20,C21)*S│
      └─────────────────────────────┴──────────────────────────────────┴────────────────────┘
      Total = 32 B/particle -> 65,536 particles = EXACTLY 2.00 MiB (vs UE 5.9 32.0 MiB = 16.0x!)
```

- **Dynamic Block-Exponent Quantization (`packApicParticle32` / `unpackApicParticle32`):**  
  Computes $S = \mathrm{clamp}(\max(|C_{00}|, |C_{01}|, |C_{02}|, |C_{10}|, |C_{11}|, |C_{12}|, |C_{20}|, |C_{21}|),\, 10^{-5},\, 32768)$, encodes $S$ into the upper 16 bits of `flagsPhaseScale` as IEEE-754 FP16, stores $C_{22}$ natively at FP16 in `velAndC22.w`, and quantizes the remaining 8 entries as signed `int8` ($\pm 127$) normalized by $1/S$.
- **Exact Angular Momentum Conservation (`99.75%`+):**  
  With quadratic B-spline weights (`w0 = 0.5(1.5 - fx)^2`, `w1 = 0.75 - (fx - 1)^2`, `w2 = 0.5(fx - 0.5)^2`), the APIC inertia tensor is analytically diagonal: $\mathbf{D}_p = \frac{1}{4}\Delta x^2 \mathbf{I}$, so $\mathbf{D}_p^{-1} = 4\,\Delta x^{-2}\mathbf{I}$. Total angular momentum combines orbital + affine spin:
  $$\mathbf{L}_{\text{total}} = \sum_p m_p\left(\mathbf{r}_p \times \mathbf{v}_p + D_p\,(\mathbf{C}_p - \mathbf{C}_p^T)_{\vee}\right)$$
  For pure APIC (`flipBlend = 0.0`) on a 3D solid-body vortex (`ω_z = 6 rad/s`, 20 steps), `FrontierFluidsTest.mm` Proof 2C verifies **> 95% (typically `99.75%`) angular momentum retention** even under 32-byte quantization!

#### Remaining `ApicFlipLiquid.h` ABI Struct Sizes

| Struct | `sizeof` | Layout Summary |
|---|---|---|
| `ApicLiquidParticle` | `32 B` | `posX/Y/Z` (12 B) + `flagsPhaseScale` (4 B) + `velAndC22` (`half4`, 8 B) + `affineC0/C1` (8 B) |
| `ApicLiquidPhaseGpu` | `32 B` | `densityKgM3`, `kinematicViscosityM2S`, `surfaceTensionNpm`, `adhesionStrength`, `contactAngleCos`, `dragCoeff`, `absorptionR`, `absorptionG` |
| `ApicColliderGpu` | `64 B` | `p0AndRadiusM`, `p1AndType` (`as_type<float>(ApicColliderType)`), `velAndFric`, `extra(rest, planeD, active, dynamic)` |
| `ApicRigidFeedbackGpu` | `32 B` | 3× `int32` buoyancy mN + `submergedCellCount` + 3× `int32` drag impulse µN·s + `contactCellCount` |
| `ApicSimParams` | `144 B` | 12× `uint32` + 24× `float` (note `parity` holds `innerSweeps` in `apicRedBlackPressureTiled`) |
| `LiquidSmoothParams` | `192 B` | `viewProj` (64 B) + `viewMat` (64 B) + 4× `uint32` + 8× `float` + `beerLambertSigmaRgb` (`float4`) |

**Enums (`ApicFlipLiquid.h`):**
- `ApicLiquidPhaseId`: `ApicPhaseWater = 0`, `ApicPhaseOil = 1`, `ApicPhaseHoney = 2`, `ApicPhaseMud = 3` (`ApicPhaseCount = 4`).
- `ApicParticleFlags`: `ApicParticleInactive = 0`, `ApicParticleActive = 1 << 0`, `ApicParticleSurface = 1 << 1`, `ApicParticleSplashed = 1 << 2`.
- `ApicColliderType`: `ApicColliderBox = 0`, `ApicColliderSphere = 1`, `ApicColliderPlane = 2`, `ApicColliderCapsule = 3`.

---

### 5.2 Multi-Pass 3D APIC/FLIP + Screen-Space Curvature-Flow Pipeline

```mermaid
flowchart LR
    C0["0. apicClearGrid\nZero gridMassMom, velPrev,\npressProps, colorSmooth, feedback"] --> C1["1. apicP2G\nUnpack 32B -> 3x3x3 Quad B-Spline\nAssociative int32 fixed-point atomics\nmass, mom, visc, surfTension"]
    C1 --> C2["2. apicGridNormalize\nIn-place int4 -> float4(mass,vel)\nSave half4(vOld, colorRaw)\nDecode nu & sigma"]
    C2 --> C3["3. apicSmoothColorField\n3x3x3 Separable [1,2,1]/4\nBinomial Gaussian -> C^2 color"]
    C3 --> C4["4. apicGridForcesAndColliders\nGravity + Exp Viscosity\nBrackbill CSF Curvature + Wetting\nSDF Colliders + Buoyancy/Drag Atomics"]
    C4 --> C5["5. apicComputeDivergence\nCentral-diff div - densityCorrectionK\n(over-compression volume restore)"]
    C5 --> C6["6. apicRedBlackPressureTiled (x3)\n7 KiB SRAM (sP, sRhs, sType)\n4 inner RB-SOR sweeps/pass\nAir=Dirichlet 0, Solid=Neumann"]
    C6 --> C7["7. apicProjectVelocity\nv -= grad(p) on liquid nodes"]
    C7 --> C8["8. apicG2P\n3x3x3 Quad B-Spline gather\nmix(vApic, vFlip, flipBlend)\nC_p = 4/dx^2 sum(w v dpos^T)\nSDF clamp + 32B Repack"]
    C8 -.->|Render Camera Pass| S1["9-11. Screen-Space Optics\nClear -> SplatDepthThick (atomic min/add)\n-> FinalizeDepth -> 8-10x CurvatureSmooth\n-> liquidResolveOptics (N, Thick, Beer-Lambert)"]
```

#### Exact Physics Formulations in `ApicFlipLiquid.metal`

1. **Scale-Invariant Associative Fixed-Point P2G Atomics (`apicP2G`):**  
   To avoid non-deterministic FP32 atomic loops and prevent integer overflow up to 32,768 particles/cell, `makeApicSimParams` derives:
   $$s_{\text{mass}} = \frac{32768}{\rho_0 V_p}, \qquad s_{\text{mom}} = \frac{2048}{\rho_0 V_p}, \qquad V_p = \frac{\Delta x^3}{\text{particlesPerCellRef}}$$
   Each particle scatters mass $w m_p$, affine momentum $w m_p(\mathbf{v}_p + \mathbf{C}_p(\mathbf{x}_i - \mathbf{x}_p))$, and multi-phase properties (`w * nu * 64000`, `w * sigma * 64000`) via integer `atomic_fetch_add_explicit`. `apicGridNormalize` converts `gridMassMom` **in-place** from `int4` to `float4(mass, vx, vy, vz)` using `as_type<int4>`.

2. **Unconditionally Stable Exponential Viscosity (`apicGridForcesAndColliders`, lines 296–320):**  
   Averages neighboring active liquid velocities $\bar{\mathbf{v}}$ across `wNeighbors` ($\le 6$) liquid faces and applies an unconditionally stable exponential relaxation factor (never explodes at high honey/mud viscosity `nu = 0.012 m²/s` even at large $\Delta t$!):
   $$\alpha_{\text{visc}} = \mathrm{clamp}\!\left(1 - \exp\!\left(-w_{\text{neighbors}}\,\nu\,\frac{\Delta t}{\Delta x^2}\right),\; 0,\; 0.85\right), \qquad \mathbf{v} \leftarrow \mathrm{mix}(\mathbf{v},\, \bar{\mathbf{v}},\, \alpha_{\text{visc}})$$

3. **Brackbill Continuum Surface Force (CSF) Mean Curvature & Solid Wetting Adhesion (lines 325–391):**  
   After smoothing `colorRaw` through `apicSmoothColorField` (3×3×3 `[1,2,1]/4` kernel), computes the full 3D gradient $\nabla c$ and Hessian $\mathbf{H}_c$ (`cxx, cyy, czz, cxy, cxz, cyz`) whenever $|\nabla c| > \text{colorGradThreshold}$:
   $$\kappa = \mathrm{clamp}\!\left(-\frac{(\nabla^2 c)|\nabla c|^2 - (\nabla c)^T \mathbf{H}_c (\nabla c)}{\max(10^{-8},\, |\nabla c|^3)},\; -\frac{2}{\Delta x},\; \frac{2}{\Delta x}\right), \qquad \mathbf{a}_{\text{CSF}} = \frac{\sigma\,s_{\sigma}\,\kappa\,\nabla c}{\rho_{\text{local}}}$$
   Near the domain floor (`0 <= floorDist < adhesionRangeDx * dxM`), wetting pulls hydrophilic liquids ($\cos\theta_c > 0$) downward or beads hydrophobic droplets ($\cos\theta_c < 0$):
   $$v_z \leftarrow v_z - \left(k_{\text{adh}}\cos\theta_c\,(1 - d / d_{\text{band}})\,s_{\sigma}\right)\Delta t$$

4. **Two-Way Rigid Body Archimedes Buoyancy & Reaction Impulse (`apicGridForcesAndColliders`, lines 396–460):**  
   For every active dynamic collider (`col.extra.w > 0.5`), nodes within the submerged/boundary shell $\phi \le 1.5\Delta x$ accumulate buoyant force in **milli-Newtons** (`subWeight = clamp(1 - max(phi,0)/(1.5*dx), 0, 1)`, $\mathbf{F}_{\text{buoy}} = -m_{\text{node}}\,w_{\text{sub}}\,\mathbf{g}$). Nodes penetrating $\phi \le 0$ resolve restitution + Coulomb tangential friction + gentle depenetration push (`penPush = min(-phi * 0.3/dt, 3.0)`) and accumulate the exact Newton's 3rd-law reaction impulse $-\mathbf{m}_{\text{node}}\Delta\mathbf{v}$ in **micro-Newton-seconds** (`ApicRigidFeedbackGpu`, read back via `rigidFeedbackBuoyancyN()` and `rigidFeedbackDragImpulseNs()`).

5. **Free-Surface Volume Restoration & 7 KiB SRAM Red-Black SOR (`apicComputeDivergence` + `apicRedBlackPressureTiled`):**  
   Prevents particle-clumping collapse under hydrostatic compression by subtracting an over-compression divergence boost:
   $$\text{rhs} = \left(\nabla\cdot\mathbf{v} - \frac{k_{\text{corr}}}{\Delta t}\max\!\left(0,\, \frac{m_{\text{node}}}{m_{\text{ref}}} - 1\right)\right)\Delta x^2$$
   `apicRedBlackPressureTiled` classifies `8×8×8` tiles + 6 halo faces once into `sType[1000]` (`0 = air` Dirichlet $p=0$, `1 = liquid`, `2 = solid` Neumann $\partial p/\partial n = 0$) alongside `sP[1000]` and `sRhs[512]` (**`7,048 B` SRAM**), running `4` inner Red-Black SOR sweeps per dispatch (`3 × 4 = 12` sweeps).

6. **Hybrid APIC/FLIP Gather (`apicG2P`, lines 715–808):**
   $$\mathbf{v}_{\text{APIC}} = \sum_i w_{ip}\mathbf{v}_i^{n+1}, \qquad \mathbf{v}_{\text{FLIP}} = \mathbf{v}_p^n + \sum_i w_{ip}(\mathbf{v}_i^{n+1} - \mathbf{v}_i^n), \qquad \mathbf{v}_p^{n+1} = \mathrm{mix}(\mathbf{v}_{\text{APIC}},\, \mathbf{v}_{\text{FLIP}},\, \text{flipBlend})$$
   $$\mathbf{C}_p^{n+1} = \frac{4}{\Delta x^2}\sum_i w_{ip}\,\mathbf{v}_i^{n+1}(\mathbf{x}_i - \mathbf{x}_p)^T$$
   - `flipBlend = 0.0`: pure angular-momentum-conserving APIC (smooth, viscous, swirl-preserving).
   - `flipBlend = 0.85` (default): energetic splashy liquid while retaining APIC affine velocity gradients.
   - **Boundary Clarification on Secondary Splash/Foam/Spray Particles:** `ApicParticleFlags` reserves `ApicParticleSplashed = 1 << 2`, but `ApicFlipLiquid.metal` does **not** spawn a separate secondary spray/foam particle buffer internally. Production spray/mist particles are emitted either from `FluidGasCompute`'s `FoamSplashEvent` → `particleStepAndCompactKernel` or by host/GPU culling of high-velocity `ApicParticleSurface` particles into the Lagrangian `FluidGasCompute` particle pool.

7. **Screen-Space Narrow-Band Bilateral Mean Curvature-Flow Optics (`liquidSplatDepthThickness` → `liquidCurvatureSmoothKernel` → `liquidResolveOptics`):**
   - **In-Place Ordered-Uint Depth Splat:** Converts IEEE-754 depth `zSurf = zView - R * sqrt(1 - r^2)` to a monotonic `uint32` via `floatToOrderedUint` so `atomic_fetch_min_explicit` writes directly into `bufDepthA` (`liquidFinalizeSplatDepth` converts back in-place, saving an entire depth buffer!). Optical thickness accumulates via `2 * thicknessScaleM * hemi * 65536` into `thickAtomicBuf`.
   - **Projective Mean Curvature Flow (van der Laan 2009 / Truong & Yuksel 2018):** Uses `cx = 1 / focalLengthPxX`, `cy = 1 / focalLengthPxY` and rejects silhouette jumps `|z_n - z| > 2.5 * bilateralDepthSigmaM`:
     $$D = c_y^2 z_x^2 + c_x^2 z_y^2 + c_x^2 c_y^2 z^2, \qquad H = \frac{c_y(\frac{1}{2}z_x D_x - z_{xx}D) + c_x(\frac{1}{2}z_y D_y - z_{yy}D)}{2 D^{3/2}}$$
     $$z_{\text{curv}} = z - \Delta t_{\text{curv}}\,H\,\sqrt{c_x c_y}\,z, \qquad z_{\text{out}} = \mathrm{clamp}\!\big(\mathrm{mix}(z_{\text{curv}},\, z_{\text{bilateralMean}},\, 0.35),\, z_{\min},\, z_{\max}\big)$$
     Verified in `FrontierFluidsTest.mm` Proof 2E to reduce RMS particle-sphere bumpiness by **`> 3.0×`** while preserving crisp silhouettes.
   - **TG-SRAM Separable `7×7` Depth-Guided Bilateral Thickness & Exact Silhouette Normal Resolve (`liquidResolveOptics`, `ApicFlipLiquid.metal:1721-1880`):**
     - Collaboratively stages a **`22×22` halo tile** (`16×16` core + `3`-px halo: `sDepth[484]`, `sThick0[484]`, `sThickH[352]` = **`5.16 KiB` TG SRAM**, zero extra VRAM allocations) and executes a **separable `7×7` depth-guided bilateral Gaussian thickness filter** (`sigma_s = 2.0 px`, silhouette depth gate `maxDz = bilateralDepthSigmaM * 2.5f`), completely eliminating particle-splat "polka-dot" artifacts in Beer–Lambert transmittance $\mathbf{T}_{\text{RGB}} = \exp(-\boldsymbol{\sigma}_{\text{RGB}}\,\text{thicknessM})$ (`R < G < B` for clean water).
     - Reconstructs smooth view-space unit refractive normals $\mathbf{n} = \mathrm{normalize}(\mathbf{T}_x \times \mathbf{T}_y)$ using central differences in the interior and **exact one-sided differences** (`zR - z` or `z - zL`) at depth silhouettes so silhouette slopes are never 50%-halved, producing crisp refraction outputs directly consumable by `SpectralCaustics` and `HybridReflections`.

---

### 5.3 Default Four-Phase Liquid Presets (`makeDefaultLiquidPhases`)

| Phase ID | Enum | $\rho$ (kg/m³) | $\nu$ (m²/s) | $\sigma$ (N/m) | Adhesion | $\cos\theta_c$ | Drag Mult | $\sigma_R$ / $\sigma_G$ (1/m) | Behavior |
|---|---|---|---|---|---|---|---|---|---|
| `0` | `ApicPhaseWater` | `1000.0` | `1e-6` | `0.0728` | `0.35` | `cos(65°)=0.423` | `1.0` | `0.45 / 0.12` | Splashy, hydrophilic, clear cyan transmittance |
| `1` | `ApicPhaseOil` | `860.0` | `4e-5` | `0.032` | `0.175` | `-0.25` | `1.25` | `2.2 / 3.1` | Floats on water, hydrophobic beading, amber |
| `2` | `ApicPhaseHoney` | `1420.0` | `6e-3` | `0.065` | `0.63` | `+0.75` | `2.4` | `1.6 / 3.8` | Thick, sticky coiling, damps Kolmogorov shear `>1.5×` faster |
| `3` | `ApicPhaseMud` | `1650.0` | `1.2e-2` | `0.055` | `0.49` | `+0.55` | `2.8` | `6.5 / 8.0` | Dense opaque slurry, high rigid-body drag |

---

### 5.4 `ApicFlipLiquid.metal` Kernel Binding Table

| Kernel | Dispatch Grid & TG | Buffer Bindings `[[buffer(N)]]` |
|---|---|---|
| `apicClearGrid` | 1D `dimX*Y*Z`, TG `(256,1,1)` | `0`: `gridMassMom`, `1`: `gridVelPrevColor`, `2`: `gridPressureProps`, `3`: `gridColorSmooth`, `4`: `feedback`, `5`: `ApicSimParams` |
| `apicP2G` | 1D `particleCount`, TG `(256,1,1)` | `0`: `particles`, `1`: `gridMassMom (atomic_int)`, `2`: `gridProps (atomic_int)`, `3`: `phases`, `4`: `ApicSimParams` |
| `apicGridNormalize` | 3D `(dimX,Y,Z)`, TG `(8,8,4)` | `0`: `gridMassMom`, `1`: `gridVelPrevColor`, `2`: `gridPressureProps`, `3`: `ApicSimParams` |
| `apicSmoothColorField` | 3D `(dimX,Y,Z)`, TG `(8,8,4)` | `0`: `gridVelPrevColor`, `1`: `gridColorSmooth`, `2`: `ApicSimParams` |
| `apicGridForcesAndColliders` | 3D `(dimX,Y,Z)`, TG `(8,8,4)` | `0`: `gridMassVel`, `1`: `gridVelPrevColor`, `2`: `gridProps`, `3`: `gridColorSmooth`, `4`: `phases`, `5`: `colliders`, `6`: `feedback (atomic_int)`, `7`: `ApicSimParams` |
| `apicComputeDivergence` | 3D `(dimX,Y,Z)`, TG `(8,8,4)` | `0`: `gridMassVel`, `1`: `colliders`, `2`: `gridPressureDiv`, `3`: `ApicSimParams` |
| `apicRedBlackPressureTiled` | TGs `ceil(dim/8)`, TG `(8,8,4)` | `0`: `gridMassVel`, `1`: `colliders`, `2`: `gridPressureDiv`, `3`: `ApicSimParams (parity=innerSweeps)` |
| `apicProjectVelocity` | 3D `(dimX,Y,Z)`, TG `(8,8,4)` | `0`: `gridMassVel`, `1`: `colliders`, `2`: `gridPressureDiv`, `3`: `ApicSimParams` |
| `apicG2P` | 1D `particleCount`, TG `(256,1,1)` | `0`: `particles`, `1`: `gridMassVel`, `2`: `gridVelPrevColor`, `3`: `colliders`, `4`: `ApicSimParams` |
| `liquidClearScreenBuffers` | 2D `(W,H)`, TG `(16,16,1)` | `0`: `depthAtomicBuf (bufDepthA)`, `1`: `thickAtomicBuf`, `2`: `LiquidSmoothParams` |
| `liquidSplatDepthThickness` | 1D `particleCount`, TG `(256,1,1)` | `0`: `particles`, `1`: `depthAtomicBuf (atomic)`, `2`: `thickAtomicBuf (atomic)`, `3`: `LiquidSmoothParams` |
| `liquidFinalizeSplatDepth` | 2D `(W,H)`, TG `(16,16,1)` | `0`: `depthAtomicBuf (bufDepthA)`, `1`: `depthLinear (bufDepthA in-place!)`, `2`: `LiquidSmoothParams` |
| `liquidCurvatureSmoothKernel` | 2D `(W,H)`, TG `(16,16,1)` | `0`: `depthIn`, `1`: `depthOut`, `2`: `LiquidSmoothParams` |
| `liquidResolveOptics` | 2D `(W,H)`, TG `(16,16,1)` | `0`: `depthSmoothed`, `1`: `thickAtomicBuf`, `2`: `outNormalThickness`, `3`: `outTransmittanceDepth`, `4`: `LiquidSmoothParams` |

---

### 5.5 Configuration Reference: `apic_flip_liquid_config.json`

File: `OrraMetal/Engine/Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json` (`schema_version: 1`)

| JSON Key | C++ Field (`ApicFlipLiquidConfig`) | Type | Default | Valid Range | Purpose |
|---|---|---|---|---|---|
| `grid_dim_x` / `y` / `z` | `gridDimX` / `Y` / `Z` | `uint32_t` | `64` / `64` / `64` | `[8, 4096]` | 3D background APIC grid resolution (`3.84 m³` span at `dx=6 cm`) |
| `max_particles` | `maxParticles` | `uint32_t` | `65536` | `[1, 134217728]` | Particle buffer capacity (`65536 × 32 B = 2.0 MiB`) |
| `max_colliders` | `maxColliders` | `uint32_t` | `32` | `[1, 1048576]` | Max active `ApicColliderGpu` + `ApicRigidFeedbackGpu` slots |
| `max_phases` | `maxPhases` | `uint32_t` | `16` | `[1, 256]` | Max liquid phase definitions |
| `boundary_margin_cells` | `boundaryMarginCells` | `uint32_t` | `2` | `[0, 64]` | Solid domain wall border thickness in cells |
| `pressure_iterations` | `pressureIterations` | `uint32_t` | `12` | `[0, 4096]` | Total RB-SOR pressure sweeps (`ceil(iters/4)` × 4 SRAM sweeps) |
| `curvature_smooth_iterations` | `curvatureSmoothIterations` | `uint32_t` | `8` | `[0, 512]` | Ping-pong screen-space bilateral curvature-flow passes |
| `smooth_width` / `smooth_height` | `smoothWidth` / `smoothHeight` | `uint32_t` | `512` / `512` | `[16, 16384]` | Screen-space liquid surface reconstruction resolution |
| `grid_dx_m` | `gridDxM` | `float` | `0.06` | `[0.005, 2.0]` | Grid spacing $\Delta x$ (6 cm) |
| `substep_dt_s` | `substepDtS` | `float` | `0.004` | `[1e-4, 0.05]` | Substep duration $\Delta t$ (4 ms; 4 substeps/60 Hz frame) |
| `gravity_mps2` | `gravityMps2` | `float` | `-9.80665` | `[-50.0, 50.0]` | Vertical Z gravity acceleration ($\text{m/s}^2$) |
| `flip_blend` | `flipBlend` | `float` | `0.85` | `[0.0, 1.0]` | `0.0` = pure APIC, `0.85–0.95` = energetic FLIP/APIC hybrid |
| `velocity_damping` | `velocityDamping` | `float` | `0.999` | `[0.8, 1.0]` | Per-substep grid velocity damping |
| `boundary_friction` | `boundaryFriction` | `float` | `0.15` | `[0.0, 2.0]` | Coulomb wall friction on domain boundaries |
| `reference_density_kg_m3` | `referenceDensityKgM3` | `float` | `1000.0` | `[100, 20000]` | Water reference density $\rho_0$ & fixed-point scaling basis |
| `particles_per_cell_ref` | `particlesPerCellRef` | `float` | `8.0` | `[1.0, 64.0]` | Target particles/cell for rest volume $V_p = \Delta x^3 / N_{\text{ppc}}$ |
| `surface_tension_scale` | `surfaceTensionScale` | `float` | `1.0` | `[0.0, 500.0]` | Global Brackbill CSF multiplier (`0` disables smooth color + CSF) |
| `density_correction_k` | `densityCorrectionK` | `float` | `0.45` | `[0.0, 5.0]` | Over-compression volume-preservation divergence gain |
| `sor_omega` | `sorOmega` | `float` | `1.55` | `[0.5, 1.95]` | Red-Black SOR over-relaxation factor $\omega$ |
| `color_grad_threshold` | `colorGradThreshold` | `float` | `0.15` | `[0.001, 10.0]` | Minimum $|\nabla c|$ to evaluate CSF curvature |
| `adhesion_range_dx` | `adhesionRangeDx` | `float` | `2.0` | `[0.5, 6.0]` | Floor wetting adhesion band thickness (in cells) |
| `max_substep_speed_mps` | `maxSubstepSpeedMps` | `float` | `18.0` | `[1.0, 200.0]` | CFL velocity clamp during G2P advection |
| `water_viscosity_m2_s` / `surface_tension_npm` | `waterViscosityM2S` / `waterSurfaceTensionNpm` | `float` | `1e-6` / `0.0728` | `[0,1]` / `[0,10]` | Phase 0 (Water) viscosity & surface tension |
| `water_adhesion_strength` / `contact_angle_deg` | `waterAdhesionStrength` / `waterContactAngleDeg` | `float` | `0.35` / `65.0` | `[0,50]` / `[0,180]` | Phase 0 wetting strength & equilibrium contact angle |
| `oil_*` (`density`, `viscosity`, `surface_tension`) | `oilDensityKgM3` / `Viscosity` / `SurfaceTension` | `float` | `860` / `4e-5` / `0.032` | see schema | Phase 1 (Oil) physical traits |
| `honey_*` (`density`, `viscosity`, `surface_tension`) | `honeyDensityKgM3` / `Viscosity` / `SurfaceTension` | `float` | `1420` / `0.006` / `0.065` | see schema | Phase 2 (Honey) physical traits |
| `mud_*` (`density`, `viscosity`, `surface_tension`) | `mudDensityKgM3` / `Viscosity` / `SurfaceTension` | `float` | `1650` / `0.012` / `0.055` | see schema | Phase 3 (Mud) physical traits |
| `splat_particle_radius_m` | `splatParticleRadiusM` | `float` | `0.045` | `[0.002, 1.0]` | World-space sphere splat radius for optical depth reconstruction |
| `curvature_flow_dt` | `curvatureFlowDt` | `float` | `0.22` | `[1e-5, 0.25]` | Normalized curvature-flow step size (see §8.2 comment note) |
| `bilateral_depth_sigma_m` | `bilateralDepthSigmaM` | `float` | `0.09` | `[0.001, 5.0]` | Silhouette depth discontinuity edge-stopping sigma (m) |
| `thickness_scale_m` | `thicknessScaleM` | `float` | `0.035` | `[0.001, 2.0]` | Optical thickness multiplier per splatted hemisphere |
| `beer_lambert_abs_r` / `g` / `b` | `beerLambertAbsR` / `G` / `B` | `float` | `0.45` / `0.12` / `0.045` | `[0.0, 20.0]` | Spectral Beer–Lambert absorption coefficients ($\text{m}^{-1}$) |

---
## 6. Frontier `OceanSpectrumCoupler` — Multi-Cascade JONSWAP/TMA Stockham GPU FFT & Shoreline/Buoyancy Coupling

**Files:**
- Shared CPU/GPU ABI & Unified Sampler: `OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.h` (384 lines)
- Host Controller, Config, JONSWAP Diagnostics & VRAM Accounting: `OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp` (231 lines)
- Metal Compute Shaders: `OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.metal` (417 lines)
- Config Mirror: `OrraMetal/Engine/Config/Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json` (29 lines)
- Polyhedral Ship/Hull Buoyancy Consumer: `OrraMetal/Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp` (lines 1202–1452)
- Verification Harness: `OrraMetal/tests/FrontierFluidsTest.mm` (Proof 3)

---

### 6.1 Spectral Ocean Physics, JONSWAP/TMA Model & 4-Channel Hermitian Packing

#### 6.1.1 Finite-Depth Gravity–Capillary Dispersion & JONSWAP/TMA Energy Spectrum (`oceanInitJonswapSpectrum`)

For each non-DC, non-Nyquist wavevector $\mathbf{k} = (k_x, k_y) = \frac{2\pi}{L}(m, n)$ with $m, n \in [-N/2 + 1,\, N/2 - 1]$ (exact Nyquist rows/columns `tid.x == N/2 || tid.y == N/2` and DC `(0,0)` are zeroed for strict Hermitian symmetry):

1. **Dispersion Relation & Group Velocity:**
   $$\omega(k) = \sqrt{g k \tanh(k h_{\text{ref}}) + \frac{\sigma_{\text{cap}}}{\rho_{\text{sea}}}\,k^3}, \qquad \frac{d\omega}{dk} = \frac{g\left(\tanh(kh) + kh\,\mathrm{sech}^2(kh)\right) + 3(\sigma_{\text{cap}}/\rho_{\text{sea}})k^2}{2\omega}$$
   where $g = 9.80665\text{ m/s}^2$, $\rho_{\text{sea}} = 1025.0\text{ kg/m}^3$, $\sigma_{\text{cap}} = 0.074\text{ N/m}$, and $kh$ is clamped at `20.0`.

2. **JONSWAP 1D Frequency Spectrum (Hasselmann et al. 1973):**
   $$\tilde{F} = \max\!\left(100,\, \frac{g F}{U_{10}^2}\right), \qquad \alpha_p = 0.076\,\tilde{F}^{-0.22}, \qquad \omega_p = 22\left(\frac{g^2}{U_{10} F}\right)^{1/3}$$
   $$\sigma(\omega) = \begin{cases} 0.07 & \omega \le \omega_p \\ 0.09 & \omega > \omega_p \end{cases}, \qquad S_{\text{JONSWAP}}(\omega) = \frac{\alpha_p g^2}{\omega^5}\exp\!\left(-1.25\left(\frac{\omega_p}{\omega}\right)^4\right)\gamma^{\exp\!\left(-\frac{(\omega - \omega_p)^2}{2\sigma^2\omega_p^2}\right)}$$
   Empirical Hasselmann significant wave height estimate (`jonswapAnalyticalHsM`):
   $$H_s = 0.0016\,U_{10}\sqrt{\frac{F}{g}}$$

3. **TMA Finite-Depth Attenuation $\Phi(\omega_h)$ (Bouws et al. 1985):**
   $$\omega_h = \omega\sqrt{\frac{h_{\text{ref}}}{g}}, \qquad \Phi(\omega_h) = \begin{cases} \frac{1}{2}\omega_h^2 & \omega_h \le 1 \\ 1 - \frac{1}{2}(2 - \omega_h)^2 & 1 < \omega_h < 2 \\ 1 & \omega_h \ge 2 \end{cases}$$

4. **Hasselmann Directional Spreading + Counter-Wind Bias + Viscous Short-Wave Cutoff:**
   $$D(\theta) = \frac{1}{2}\sqrt{\frac{s + 0.25}{\pi}}\left|\cos\!\left(\frac{\theta - \theta_{\text{wind}}}{2}\right)\right|^{2s} \cdot \begin{cases} 1 & \cos(\theta - \theta_{\text{wind}}) \ge 0 \\ 1 - 0.85\,\text{swellBias} & \cos(\theta - \theta_{\text{wind}}) < 0 \end{cases}$$
   $$S_{2D}(k_x, k_y) = S_{\text{JONSWAP}}(\omega)\,\Phi(\omega_h)\,D(\theta)\,\frac{d\omega/dk}{k}\,\exp(-k^2 l_{\text{small}}^2)\,M_{\text{band}}(k)$$
   where $M_{\text{band}}(k)$ smoothly splits cascades around `[kMinCutRadM, kMaxCutRadM]` (`±15%` smoothstep crossover).

5. **Parseval-Conserving Amplitude Scaling:**  
   With deterministic PCG Box–Muller complex Gaussian $\xi \sim \mathcal{CN}(0, 1)$ (`oceanGaussianPair`) and unnormalized IFFT, setting $\text{amp} = \text{spectrumScale}\cdot\frac{1}{2}\sqrt{S_{2D}\Delta k^2}$ guarantees exact Parseval variance conservation:
   $$\mathrm{Var}(h) = \sum_{\mathbf{k}} S_{2D}(\mathbf{k})\,\Delta k^2 = \int S_{\text{JONSWAP}}(\omega)\,d\omega = \left(\frac{H_s}{4}\right)^2$$
   Verified monotonically in `FrontierFluidsTest.mm` Proof 3B across `5 m/s < 10 m/s < 15 m/s` winds!

#### 6.1.2 4-Channel Hermitian Packing (`oceanEvolveSpectrum`)

To extract **8 real spatial fields** using only **4 complex 2D IFFTs** (`kOceanPackedChannels = 4`), `oceanEvolveSpectrum` evolves $H(\mathbf{k}, t) = h_0(\mathbf{k})e^{i\omega t} + h_0^*(-\mathbf{k})e^{-i\omega t}$ (strictly Hermitian: $H(-\mathbf{k}, t) = H^*(\mathbf{k}, t)$), derives all 7 spatial derivative/displacement spectra algebraically, and packs pairs via $Z = A + i B \implies \mathrm{IFFT}(Z) = a(\mathbf{x}) + i\,b(\mathbf{x})$:

| Packed Complex Channel | Real Part $a(\mathbf{x})$ | Imaginary Part $b(\mathbf{x})$ | Spectral Formula ($A$, $B$) |
|---|---|---|---|
| **Channel 0** | Height $h(\mathbf{x})$ | Choppy Disp $d_x(\mathbf{x}) / \lambda$ | $H(\mathbf{k},t),\; -i\frac{k_x}{k}H$ |
| **Channel 1** | Choppy Disp $d_y(\mathbf{x}) / \lambda$ | Slope $\partial h/\partial x$ | $-i\frac{k_y}{k}H,\; i k_x H$ |
| **Channel 2** | Slope $\partial h/\partial y$ | Strain $\frac{1}{\lambda}\partial d_x/\partial x$ | $i k_y H,\; \frac{k_x^2}{k}H$ |
| **Channel 3** | Strain $\frac{1}{\lambda}\partial d_y/\partial y$ | Shear $\frac{1}{\lambda}\partial d_y/\partial x$ | $\frac{k_y^2}{k}H,\; \frac{k_x k_y}{k}H$ |

---

### 6.2 Dynamic-SRAM Radix-2 Stockham 2D IFFT & Multi-Cascade Pipeline

```mermaid
flowchart LR
    Init["Pass 0 (On Wind/Seed Change):\noceanInitJonswapSpectrum\nPer-Cascade h0(k) + omega(k)\ninto float4 h0Spectrum"] --> Evol["Pass 1 (Per Frame, Per Cascade):\noceanEvolveSpectrum\nHermitian H(k,t) -> Pack 8 fields\ninto 4 complex slices (fftWorkA)"]
    Evol --> Rows["Pass 2 (Per Cascade):\noceanStockhamFftRows\nTGs=(N,4,1), TG=(N/2,1,1)\nDynamic SRAM 2*N*8B (4 KiB @ 256)\nfftWorkA -> fftWorkB"]
    Rows --> Cols["Pass 3B (Fused Production Kernel):\noceanStockhamColsAndAssemble\nTGs=(N,1,1), TG=(N/2,1,1)\n4 Sequential Col IFFTs in SRAM\nExact Normal + Jacobian + Foam\n-> RGBA16F DispFoam & NormalJac"]
    Cols --> SWE["Pass 4 (Coastal Strip):\noceanCoupleToSweBoundary\nCentral-diff grad(h) Bathymetry\nUnified sampleOceanSurface()\n-> OceanSweBoundaryCell"]
    Cols -.-> CPU["CPU Zero-Copy Readback:\nsampleOceanSurface(x,y,h)\n(Exact GPU Parity < 1e-3)\n-> MeshSdfBuoyancyCollider"]
```

```mermaid
sequenceDiagram
    participant Host as CPU Command Encoder
    participant GPU as M5 Max Metal Compute
    participant SRAM as Dynamic Threadgroup SRAM
    participant Casc as RGBA16F Cascade Buffers (2.0 MiB)
    participant Phys as SWE & MeshSdfBuoyancyCollider

    Note over Host,GPU: Once per weather/wind change
    Host->>GPU: oceanInitJonswapSpectrum (Cascade 0 Near 28m, Cascade 1 Swell 220m)
    Note over Host,GPU: Every frame (< 0.20 ms total for 2x 256x256 + 64x64 SWE!)
    loop For each cascade c = 0..cascadeCount-1
        Host->>GPU: oceanEvolveSpectrum (h0 -> 4 packed complex slices in fftWorkA)
        Host->>GPU: oceanStockhamFftRows (setThreadgroupMemoryLength: 2*N*8 B)
        GPU->>SRAM: log2(N) Radix-2 Stockham ping-pong butterflies (zero bank conflicts)
        SRAM-->>GPU: Write row-transformed slices to fftWorkB
        Host->>GPU: oceanStockhamColsAndAssemble (4 slices sequentially in SRAM -> registers)
        GPU->>Casc: Assemble analytical Normal, Jacobian J, Foam -> half4 DispFoam + NormalJac
    end
    Host->>GPU: oceanCoupleToSweBoundary (64x64 coastal bathymetry -> OceanSweBoundaryCell)
    Casc-->>Phys: Shared unified-memory CPU sampleOceanSurface() -> computePolyhedralBuoyancy()
```

#### Dynamic Threadgroup SRAM Scaling (`runStockham1dSram`, `OceanSpectrumCoupler.metal:201–228`)

Unlike hardcoded `256`-element FFT shaders, `runStockham1dSram` binds `threadgroup float2* sBuf [[threadgroup(0)]]` dynamically via `[enc setThreadgroupMemoryLength:(2 * N * sizeof(float2)) atIndex:0]` and dispatches `threadsPerThreadgroup = (N/2, 1, 1)`, scaling cleanly across **every power of two $N \in [16, 2048]$**:
- At default `N = 256`: `128` threads/TG, `2 × 256 × 8 B = 4,096 B` (`4 KiB`) SRAM → maximal occupancy across all 40 M5 Max cores.
- At maximum `N = 2048`: `1024` threads/TG (Apple GPU TG max), `2 × 2048 × 8 B = 32,768 B` (`32 KiB`, Apple GPU TG SRAM max).
- **Verified Numerical Accuracy (`FrontierFluidsTest.mm` Proof 3A):** `oceanStockhamFftRows` + `oceanStockhamFftColsRaw` matches an analytical double-precision 2D IDFT to **`maxAbsErr < 1e-4`**.

#### Analytical Gerstner Normals & Wave-Crest Jacobian (`oceanStockhamColsAndAssemble`, lines 351–377)

With choppy displacement $\mathbf{D} = (\lambda c_0.y,\, \lambda c_1.x)$ and Jacobian components $J_{xx} = 1 + \lambda\partial_x d_x$, $J_{yy} = 1 + \lambda\partial_y d_y$, $J_{xy} = \lambda\partial_x d_y$:
$$J = J_{xx} J_{yy} - J_{xy}^2, \qquad \text{foam}_{\text{deep}} = \mathrm{clamp}\!\left(\frac{J_{\text{break}} - J}{\max(0.05,\, J_{\text{break}} - J_{\text{full}})},\; 0,\; 1\right)$$
$$\mathbf{T}_x = (J_{xx},\, J_{xy},\, \partial_x h), \qquad \mathbf{T}_y = (J_{xy},\, J_{yy},\, \partial_y h), \qquad \mathbf{n} = \mathrm{normalize}(\mathbf{T}_x \times \mathbf{T}_y)$$
Output stored directly into two compact `RGBA16F` buffers (`8 B + 8 B = 16 B/texel` → **`2.00 MiB`** for two `256×256` cascades):
- `outDispFoam[idx]` = `half4(dx, dy, h, foam)`
- `outNormalJac[idx]` = `half4(n.x, n.y, n.z, J)`

---

### 6.3 Unified CPU/GPU `sampleOceanSurface` & `MeshSdfBuoyancyCollider` Ship Integration

`sampleOceanSurface()` lives in `OceanSpectrumCoupler.h` (lines 295–520) and compiles **verbatim on both C++20 CPU and Metal GPU** (verified `maxCpuGpuDiff < 1e-3` in `FrontierFluidsTest.mm` Proof 3C):

1. **Built-In 2-Iteration Fixed-Point Eulerian Gerstner Inversion (`invertEulerian = true` default, lines 384–405):** Solves $(x_u, y_u) + A(h)\,\mathbf{D}_{xy}(x_u, y_u) = (x_{\text{world}}, y_{\text{world}})$ internally across all active cascades weighted by their Nyquist distance fade, giving exact Eulerian elevation and normal queries for ship buoyancy, camera waterlines, and planar reflections without requiring an external wrapper loop.
2. **Multi-Cascade Accumulation, Full `2×2` Cross-Cascade Jacobian & Toksvig Roughness (lines 320–463):**
   - Geometric patch span progression $L_c = L_{\text{near}}(L_{\text{swell}}/L_{\text{near}})^{c/(N_c - 1)}$ (arbitrary `cascade_count` up to `64`).
   - **Full `2×2` Cross-Cascade Jacobian (Zero Extra DRAM Reads):** `sampleCascadeBilinearWithGrad()` extracts all four finite-difference partials (`dDx/dx`, `dDx/dy`, `dDy/dx`, `dDy/dy`) from the exact same 4 bilinear displacement texels, adding the exact cross-cascade shear correction $J_{\text{deep}} = J_{\text{spec}} + \big(J_{\text{FD}}^{\text{total}} - J_{\text{FD}}^{\text{single}}\big)$ so multi-cascade wave intersections generate accurate breaking-crest foam.
   - **Smooth Nyquist Cascade Fade & Toksvig Normal-Variance Roughness (`oceanNyquistCascadeFade` + `oceanToksvigRoughnessFromVariance`, lines 339–353):** Applies a $C^1$ Hermite fade as `pixelFootprintM` exceeds each cascade's texel spacing and converts filtered-out sub-pixel slope variance `(1 - fadeC^2) * 0.5 * (sx^2 + sy^2)` via Toksvig (2005) directly into effective GGX roughness, preserving distant specular sun-glitter energy with zero aliasing shimmer.
3. **Depth-Aware Shoreline Attenuation & $C^1$ Smooth `tanh` McCowan Breaking Cap (lines 464–490):**
   $$A(h) = \tanh\!\left(\frac{h}{h_{\text{atten}}}\right)^{p_{\text{shoal}}}, \qquad \eta_{\max} = \frac{1}{2}\gamma_b h, \qquad \eta_{\text{final}} = \eta_{\max}\tanh\!\left(\frac{\eta_{\text{raw}}}{\eta_{\max}}\right)$$
   Replacing hard `clamp` with $C^1$-smooth `tanh` eliminates flat-top clipping seams on shallow shoaling waves while multiplying the wave surface slope by the exact analytical chain-rule derivative $\mathrm{sech}^2(\eta_{\text{raw}} / \eta_{\max}) = 1 - \tanh^2(\eta_{\text{raw}} / \eta_{\max})$. Breaking energy remains $E_{\text{break}} = \frac{1}{8}\rho_{\text{sea}} g \left(\max(0,\, |\eta_{\text{deep}}| - \eta_{\max})\right)^2$.
4. **Bathymetry Refraction (`shoreGradXy` = $\nabla h$):** Bends wave propagation direction toward shallower water ($-\nabla h / |\nabla h|$) by `refractBlend = (1 - A(h)) * 0.65`.
5. **Shoaling Surf Jacobian Compression:**
   $$J_{\text{eff}} = J_{\text{deep}} - k_{\text{shoalBreak}}\,\frac{|\eta_{\text{deep}}| + 0.35 H_{s,\text{ref}}}{\max(0.15,\, h)}\,(1 - A(h))$$
   driving surf foam $\text{foam}_{\text{final}} = \max(\text{foam}(J_{\text{eff}}),\, \text{foam}_{\text{deep}}\,A(h))$.
6. **Shallow-Water Orbital Velocity & SWE Momentum Handoff:**
   $$c_{\text{shallow}} = \sqrt{g\max(0.02, h)}, \qquad u_{\text{orb}} = \frac{\eta_{\text{final}}}{\max(0.08, h)}\,c_{\text{shallow}}, \qquad \mathbf{q}_{\text{SWE}} = \max(0, h + \eta_{\text{final}})\,\mathbf{u}_{\text{orb}}$$

#### Production C++20 Recipe: Wiring `OceanSpectrumCoupler` Directly into `MeshSdfBuoyancyCollider` for Ships

`engine::physics::rigid::frontier::computePolyhedralBuoyancy` (`MeshSdfBuoyancyCollider.hpp:1286–1450`) is templated on `WaveSampler`, requiring only `fluidDensityKgM3`, `waveHeightM(x, y, t)`, and `currentAt(x, y, z, t)`. On Apple Silicon unified memory, the CPU reads `bufDispFoam.contents` and `bufNormalJac.contents` directly with **zero copies** (`sampleOceanSurface` already performs 2-iteration Eulerian Gerstner inversion by default when `invertEulerian = true`):

```cpp
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp"

using namespace engine::physics::fluids::frontier;
using namespace engine::physics::rigid::frontier;

// Zero-allocation WaveSampler adapter bridging GPU FFT Ocean cascades into exact polyhedral ship buoyancy!
struct FftOceanBuoyancyAdapter {
	const OceanHalf4* dispCascades = nullptr;	   // Shared MTLBuffer::contents from OceanFftGpuRunner
	const OceanHalf4* normalJacCascades = nullptr; // Shared MTLBuffer::contents from OceanFftGpuRunner
	OceanCouplerParams coupler{};
	float bathymetryDepthM = 40.f;
	OceanVec2 shoreGradXy{ 0.f, 0.f };
	float fluidDensityKgM3 = kOceanSeawaterDensityKgM3; // 1025.0 kg/m^3

	float waveHeightM( float x, float y, float /*t*/ ) const noexcept {
		// Built-in 2-iteration fixed-point Eulerian Gerstner inversion (invertEulerian = true default)
		const OceanSurfaceSample s =
			sampleOceanSurface( dispCascades, normalJacCascades, coupler, x, y, bathymetryDepthM, shoreGradXy );
		return s.displacementM.z;
	}

	V3 currentAt( float x, float y, float /*z*/, float /*t*/ ) const noexcept {
		const OceanSurfaceSample s =
			sampleOceanSurface( dispCascades, normalJacCascades, coupler, x, y, bathymetryDepthM, shoreGradXy );
		return V3{ s.orbitalVelMps.x, s.orbitalVelMps.y, 0.f };
	}
};

BuoyancyResult stepShipOnFftOcean( const PolyhedronHull& shipHull, V3 posM, V4 rotQ, V3 velMps, V3 angVel,
								   const FftOceanBuoyancyAdapter& oceanAdapter, float simTimeS,
								   const MeshSdfBuoyancyColliderConfig& buoyCfg ) {
	// Zero heap allocations: exact clipped tetrahedron Archimedes lift + righting torque + 3-pt face drag!
	return computePolyhedralBuoyancy( shipHull, posM, rotQ, velMps, angVel,
									  /*comLocalM=*/V3{ 0.f, 0.f, -0.45f }, oceanAdapter, simTimeS, buoyCfg );
}
```

---

### 6.4 `OceanSpectrumCoupler` Binary ABI, Kernel Bindings & Config Reference

```text
OceanSpectrumParams (96 bytes — 6 x 16B, static_assert == 96; note header comment §8.2)
+0x00: fftDim(u32)       fftLog2(u32)      cascadeIndex(u32)  randomSeed(u32)
+0x10: patchSizeM        kMinCutRadM       kMaxCutRadM        windSpeedMps
+0x20: windDirRad        fetchM            jonswapGamma       swellAlignment
+0x30: choppinessLambda  refWaterDepthM    simTimeS           spectrumScale
+0x40: foamJacobianBreak foamJacobianFull  dampShortWavesM    invScaleOut
+0x50: fftDirectionSign  channelCount(u32) swellBias          pad0

OceanCouplerParams (80 bytes — 5 x 16B, static_assert == 80)
+0x00: fftDim(u32)       sweWidth(u32)     sweHeight(u32)     cascadeCount(u32)
+0x10: nearPatchSizeM    swellPatchSizeM   windDirCos         windDirSin
+0x20: depthAttenScaleM  shoalingExponent  breakingHeightRat  shoalBreakStrength
+0x30: foamJacobianBreak foamJacobianFull  refSignificantHtM  sweCoupleMaxDepthM
+0x40: sweOriginXM       sweOriginYM       sweDxM             simTimeS

OceanSweBoundaryCell (32 bytes — 2 x 16B, static_assert == 32)
+0x00: dispAndFoam  = float4(dx, dy, dz, foam01)
+0x10: fluxDepthBrk = float4(sweFluxX, sweFluxY, targetSurfaceZ, breakingEnergy)
```

#### `OceanSpectrumCoupler.metal` Kernel Binding Table

| Kernel | Dispatch Grid & TG | Dynamic TG Memory | Buffer Bindings `[[buffer(N)]]` |
|---|---|---|---|
| `oceanInitJonswapSpectrum` | 2D `(N,N)`, TG `(16,16,1)` | — | `0`: `h0Spectrum (float4)`, `1`: `OceanSpectrumParams` |
| `oceanEvolveSpectrum` | 2D `(N,N)`, TG `(16,16,1)` | — | `0`: `h0Spectrum`, `1`: `fftWork (float2, 4 slices)`, `2`: `OceanSpectrumParams` |
| `oceanStockhamFftRows` | TGs `(N, channelCount, 1)`, TG `(N/2,1,1)` | `[[threadgroup(0)]]` = `2*N*8 B` | `0`: `inBuf`, `1`: `outBuf`, `2`: `OceanSpectrumParams` |
| `oceanStockhamFftColsRaw` | TGs `(N, channelCount, 1)`, TG `(N/2,1,1)` | `[[threadgroup(0)]]` = `2*N*8 B` | `0`: `inBuf`, `1`: `outBuf`, `2`: `OceanSpectrumParams` |
| `oceanStockhamColsAndAssemble` | TGs `(N,1,1)`, TG `(N/2,1,1)` | `[[threadgroup(0)]]` = `2*N*8 B` | `0`: `rowFftBuf`, `1`: `outDispFoam (half4)`, `2`: `outNormalJac (half4)`, `3`: `OceanSpectrumParams` |
| `oceanCoupleToSweBoundary` | 2D `(sweW,sweH)`, TG `(16,16,1)` | — | `0`: `dispCascades`, `1`: `normalJacCascades`, `2`: `bathymetryDepthM`, `3`: `outSweCells`, `4`: `OceanCouplerParams` |

#### Configuration Reference: `ocean_spectrum_coupler_config.json`

File: `OrraMetal/Engine/Config/Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json` (`schema_version: 1`)

| JSON Key | C++ Field (`OceanSpectrumCouplerConfig`) | Type | Default | Valid Range | Purpose |
|---|---|---|---|---|---|
| `fft_dim` | `fftDim` | `uint32_t` | `256` | Pow2 in `[16, 2048]` | 2D FFT resolution per cascade (strict power-of-two check) |
| `cascade_count` | `cascadeCount` | `uint32_t` | `2` | `[1, 64]` | Number of non-overlapping spectral cascades |
| `random_seed` | `randomSeed` | `uint32_t` | `1337` | `uint32_t` | Base PCG seed (cascade $c$ uses `randomSeed + c * 9781`) |
| `swe_strip_width` / `height` | `sweStripWidth` / `Height` | `uint32_t` | `64` / `64` | `[1, 16384]` | Coastal bathymetry handoff strip dimensions |
| `near_patch_size_m` | `nearPatchSizeM` | `float` | `28.0` | `[2.0, 200.0]` | Cascade 0 physical tile length $L_0$ (m) |
| `swell_patch_size_m` | `swellPatchSizeM` | `float` | `220.0` | `[20.0, 2000.0]` | Cascade $N-1$ physical tile length $L_{\text{swell}}$ (m) |
| `cascade_split_wavelength_m` | `cascadeSplitWavelengthM` | `float` | `6.5` | `[0.5, 100.0]` | Crossover wavelength splitting 2-cascade wavenumber bands (m) |
| `wind_speed_mps` | `windSpeedMps` | `float` | `12.0` | `[0.5, 60.0]` | $U_{10}$ wind speed at 10 m height (m/s) |
| `wind_direction_deg` | `windDirectionDeg` | `float` | `35.0` | `[-360.0, 360.0]` | Dominant wind propagation azimuth (degrees) |
| `fetch_m` | `fetchM` | `float` | `100000.0` | `[500, 2e6]` | Open-water wind fetch distance $F$ (m) |
| `jonswap_gamma` | `jonswapGamma` | `float` | `3.3` | `[1.0, 7.0]` | JONSWAP spectral peak enhancement factor $\gamma$ |
| `swell_alignment` | `swellAlignment` | `float` | `3.5` | `[0.5, 20.0]` | Hasselmann directional spreading exponent $s$ |
| `swell_bias` | `swellBias` | `float` | `0.35` | `[0.0, 1.0]` | Counter-wind attenuation weight (`1 - 0.85 * swellBias`) |
| `choppiness_lambda` | `choppinessLambda` | `float` | `1.15` | `[0.0, 3.0]` | Horizontal Gerstner displacement choppiness $\lambda$ |
| `ref_water_depth_m` | `refWaterDepthM` | `float` | `80.0` | `[1.0, 5000.0]` | Reference offshore depth for TMA dispersion (m) |
| `spectrum_scale` | `spectrumScale` | `float` | `1.0` | `[0.05, 10.0]` | Global linear amplitude multiplier (`1.0` = physical JONSWAP) |
| `damp_short_waves_m` | `dampShortWavesM` | `float` | `0.04` | `[0.001, 2.0]` | Short-wavelength viscous roll-off scale $l_{\text{small}}$ (m) |
| `foam_jacobian_break` | `foamJacobianBreak` | `float` | `0.45` | `[-1.0, 1.0]` | Crest Jacobian $J_{\text{break}}$ threshold for foam onset |
| `foam_jacobian_full` | `foamJacobianFull` | `float` | `0.05` | `[-2.0, 0.9]` | Crest Jacobian $J_{\text{full}}$ for 100% whitecap saturation |
| `depth_atten_scale_m` | `depthAttenScaleM` | `float` | `3.5` | `[0.1, 50.0]` | Shoaling attenuation scale depth $h_{\text{atten}}$ (m) |
| `shoaling_exponent` | `shoalingExponent` | `float` | `0.85` | `[0.1, 4.0]` | Depth attenuation power $p_{\text{shoal}}$ |
| `breaking_height_ratio` | `breakingHeightRatio` | `float` | `0.78` | `[0.1, 2.0]` | McCowan depth-limited breaking ratio $\gamma_b$ |
| `shoal_break_strength` | `shoalBreakStrength` | `float` | `0.65` | `[0.0, 5.0]` | Shallow-water Jacobian surf compression factor |
| `swe_couple_max_depth_m` | `sweCoupleMaxDepthM` | `float` | `4.5` | `[0.2, 50.0]` | Caller-side coastal SWE blend max depth (m; see §8.2) |
| `swe_dx_m` | `sweDxM` | `float` | `0.5` | `[0.05, 10.0]` | Coastal SWE strip cell spacing (m) |

---

## 7. Apple M5 Max Performance Budgets, Roofline & UE 5.9 VRAM Scorecard

### 7.1 Verified M5 Max Compute Latency, SRAM Footprint & Memory Accounting

| Subsystem | Reference Configuration | GPU Compute Latency (M5 Max) | Peak TG SRAM / Dispatch | OrraMetal GPU VRAM | UE 5.9 Niagara Baseline VRAM | VRAM Savings Factor |
|---|---|---|---|---|---|---|
| `FluidGasCompute` SWE | `128×128` tiled (`8×8`), 93.8% skip | **`0.0467 ms/step`** | `4.5 KiB` (`sTile`+`sFluxX/Y`) | `< 1.0 MiB` | — | — |
| `FluidGasCompute` 3D Air NS | `64×64×16` + 3-level FMG/V-cycle | **`0.579 ms/tick`** (`132.3×` div cut) | `17.2 KiB` (`airMgProlongSmooth`) | `~2.4 MiB` | — | — |
| `SparseFluidVdb` | `256×256×128` virtual (`512` max bricks) | **`< 0.35 ms`** p50 gate | `6.05 KiB` (`vdbRedBlackPressureTiled`) | **`12.08 MiB`** pool (`0.56 MiB` @ 64 active) | **`512.0 MiB`** dense FP32 | **`42.4×`** (pool) / **`>200×`** (active) |
| `ApicFlipLiquid` | `65,536 × 32 B` particles + `64³` + `512²` | **`< 1.0 ms`** step + smooth | `7.05 KiB` (`apicRedBlackPressureTiled`) | **`16.51 MiB`** formula (`17.51 MiB` actual, see §8.2) | **`256.0 MiB`** (`32 MiB` p + `224 MiB` grid) | **`15.5×`** total (**`16.0×`** particle!) |
| `OceanSpectrumCoupler` | `2 × 256×256` Stockham FFT + `64×64` SWE | **`< 0.20–0.25 ms`** p50 gate | `4.0 KiB` (`2*256*8 B` Stockham) | **`8.125 MiB`** total (`2.0 MiB` RGBA16F cascades) | **`112.0 MiB`** multi-cascade FP32 | **`13.8×`** |
| **Combined Frontier Fluids Suite** | All 3 active simultaneously | **`< 1.5 ms`** combined | `≤ 7.05 KiB` (high occupancy!) | **`36.7 MiB`** (`37.7 MiB` actual) | **`880.0 MiB`** | **`23.3×–24.0×` less VRAM!** |

### 7.2 Visual VRAM Comparison vs. UE 5.9 Niagara Fluids (`xychart-beta`)

```mermaid
xychart-beta
    title "Frontier Fluids GPU VRAM Footprint (MiB): OrraMetal vs UE 5.9 Niagara (Lower is Better)"
    x-axis ["SparseVDB Pool", "APIC Particles", "APIC Total", "FFT Ocean Total", "Combined Suite"]
    y-axis "GPU VRAM (MiB)" 0 --> 900
    bar [512, 32, 256, 112, 880]
    bar [12.1, 2.0, 17.5, 8.1, 37.7]
```

> **Chart Legend:** First bar in each pair = **UE 5.9 Niagara Baseline (MiB)** (`compute*MemoryFootprint()` reference constants); Second bar = **OrraMetal Live GPU Allocation (MiB)** (using true 5-buffer 28 B/px allocation for APIC smoother).

### 7.3 GPU Dispatch Latency Budgets on Apple M5 Max (`xychart-beta`)

```mermaid
xychart-beta
    title "OrraMetal Fluid Solvers M5 Max 40-Core GPU Frame Budgets (ms per Tick)"
    x-axis ["SWE 128x128", "Ocean 2x256 FFT", "SparseVDB Burn", "Air 64x64x16 MG"]
    y-axis "GPU Time (ms)" 0 --> 0.70
    bar [0.047, 0.200, 0.350, 0.579]
```

> **Legend:** `SWE 128×128` (`0.0467 ms`) and `Air 64×64×16 MG` (`0.579 ms`) are measured M5 Max steady-state timings; `Ocean 2×256 FFT` (`< 0.20 ms` target / `0.25 ms` CI gate) and `SparseVDB Burn` (`< 0.35 ms` CI gate) reflect the strict `FrontierFluidsTest.mm` M5 Max regression ceilings.

---

## 8. Production Troubleshooting Playbook & Live Disk Audit Log

### 8.1 Production Troubleshooting & Invariant Failure Matrix

| Symptom / Failure Mode | Root Cause in Live Code | Exact Diagnostic & Fix |
|---|---|---|
| **3D Air smoke/wind dies out unexpectedly fast in `FluidGasCompute`** | `airAdvectKernel` computes `exp(-dt * velocityDamping)` & `exp(-dt * scalarDamping)`, treating both fields as continuous decay rates ($\text{s}^{-1}$); passing a per-step retention multiplier like `0.995` in a custom override causes `~3.3%/step` decay at 30 Hz. | Keep `air_velocity_damping` / `air_scalar_damping` in true physical decay-rate units ($\text{s}^{-1}$, shipped defaults `0.05` and `0.03` in `[0.0, 20.0]`) and build `AirParams` via `FluidGasComputeConfig::makeAirParams()` / `applyTo()`. |
| **Sparse VDB fire/smoke clips against invisible cube wall** | `VdbIndirectDispatch::overflowCount > 0` because active bricks hit `max_active_bricks` (`512`). `vdbTryAllocateBrick` refuses new bricks and increments `overflowCount` explicitly (never silently corrupts). | Read `VdbIndirectDispatch::overflowCount` on CPU. Increase `max_active_bricks` in `sparse_fluid_vdb_config.json` (up to `8,388,607`), raise `halo_activation_eps` (default `0.008`), or call `reset()` when emitters move out of region. |
| **Sparse VDB fire never ignites despite fuel injection** | `ignitionGate = smoothstep(ignitionTempK - band, ignitionTempK + band, ambientTempK + tempEx)`. Default `ignitionTempK = 520 K`, `band = 45 K`, `ambientTempK = 293.15 K` → pilot `targetTempExcessK` must exceed `182 K` (recommended `380 K`+). | Verify `VdbEmitterGpu::chemRates.y` (`targetTempExcessK`) ≥ `250 K`, `enable_combustion = true`, and `typeAndFlags.x == VdbEmitterFuelFire`. |
| **APIC liquid particles explode or lose volume when mixing Honey/Mud** | Either `substep_dt_s` violates CFL (`v * dt > dx`) or `particles_per_cell_ref` was changed away from `8.0` (affecting `apicGridNormalize` line 216's hardcoded `/ 8.f` viscosity/tension denominator). | Keep `max_substep_speed_mps * substep_dt_s <= grid_dx_m` (`18 * 0.004 = 0.072 ≈ 1.2 dx`), keep `particles_per_cell_ref = 8.0`, and verify `density_correction_k >= 0.45`. |
| **APIC droplets do not bead on hydrophobic surfaces** | `apicGridForcesAndColliders` lines 387–389 read `phases[0]` (`Water`) for floor wetting adhesion regardless of the liquid phase in that cell! | To test hydrophobic beading on the domain floor, set `water_contact_angle_deg > 90.0` (so `phases[0].contactAngleCos < 0`) or wait for per-phase contact-angle transfer in `apicP2G`. |
| **Ocean FFT fails with Metal validation error when `fft_dim = 512` or `1024`** | Host forgot `[enc setThreadgroupMemoryLength:(2 * N * sizeof(float2)) atIndex:0]` or passed `N` not a power of 2 or `N > 2048` (exceeds Apple GPU 1024 threads/TG and 32 KiB TG SRAM). | Always bind `2 * N * 8` bytes at TG index `0`, dispatch TG size `(N/2, 1, 1)`, and keep `fft_dim` a power of two in `[16, 2048]`. |
| **Ocean shoreline produces `NaN` or wrong wave height in `MeshSdfBuoyancyCollider`** | Passing negative `bathymetryDepthM` or forgetting to divide out `choppinessLambda` horizontal shift when querying Eulerian height `z(x, y)`. | `sampleOceanSurface` clamps `h = max(0, bathymetryDepthM)`, and for sharp Gerstner crests use the 1-step fixed-point inversion shown in `FftOceanBuoyancyAdapter::waveHeightM()`. |
| **`Thermo::evaluate()` or `Thermo::advance()` throws `std::domain_error`** | Temperature outside `[minK, maxK]` (`[253.15, 383.15] K` for `FreshWater`), pressure outside `[1000, 1e7] Pa`, salinity `> 42 g/kg`, or hydrostatic column compression ratio `rho*g*z / K >= 0.02`. | Clamp environmental queries to `sourceK(d.minK)`..`sourceK(d.maxK)` and `1000..1e7 Pa`, or handle `Exchange::rejectedJ` explicitly when cooling below freezing / heating above `maxK`. |
| **SWE particles bounce at wrong elevation** | Unit mismatch: `ParticleParams` origins & `floorZCm` are in **centimeters**, while `SweParams::dxM` and `sweHeightTex` values are in **meters** (kernel scales `sweHeightTex * 100.f`). | Verify `airOrigin*Cm`, `sweOrigin*Cm`, `airInvExtent*Cm`, `sweInvExtentCm` are all in `cm` / `cm^-1`, while `XpbdParams` origins are in `m` / `m^-1`! |

---

### 8.2 Verified Header-vs-Config & Comment Discrepancy Audit Log

Every item below was verified directly against live disk source files during authoring (READ-ONLY audit; no source files modified):

1. **`FluidGasCompute.hpp` & `FluidGasCompute.metal` (Resolved — Continuous Decay Rates & Config Wiring):**  
   `fluid_gas_compute_config.json` and `FluidGasComputeConfig` ship `"air_velocity_damping": 0.05` and `"air_scalar_damping": 0.03` (validated in `[0.0, 20.0]`), matching `FluidGasCompute.metal`'s `exp(-dt * max(0.f, rate))` continuous exponential decay semantics ($\text{s}^{-1}$). `FluidGasComputeConfig` provides `applyTo()` and `makeSweParams()` / `makeAirParams()` / `makeParticleParams()` / `makeXpbdParams()` helpers to copy all 21 configured parameters directly into GPU uniform structs.
2. **`Condensation.hpp` & `LiquidProperties.hpp` (Parsed Config Fields vs Hardcoded `constexpr` Math Constants):**  
   `CondensationConfig::fromConfig()` strictly validates 12 JSON keys (including `reference_pressure_pa`, `latent_heat_j_kg`, `dry_air_cp_j_kg_k`, `vapour_cp_j_kg_k`, `wmo_split_temp_c`, `max_newton_iterations`, `residual_tolerance_scale`, `bracket_tolerance_scale`), yet `moist::Environment::condensed()` and `SaturationTable` hardcode `pressurePa = 101325.`, `latentJkg = 2.48e6`, `dryCp = 1005.`, `vapourCp = 1850.`, `splitC = 60.`, `16` iterations, `1e-11`, and `1e-13`; only `defaultAtmosphere()` consumes config values. Similarly, `LiquidPropertiesConfig` parses `atmosphere_pa`, `min_pressure_pa`, `max_pressure_pa`, `max_depth_m`, and `max_low_compression_ratio`, whereas `evaluate()` and `head()` check hardcoded constants (`101325.`, `1000.`, `1e7`, `20000`, `0.02`), though `LiquidProfileEntry::asProfile()` dynamically feeds parsed `liquids[]` into `evaluate()`.
3. **`SparseFluidVdb.h` / `SparseFluidVdb.hpp` (20 KiB Comment vs 24 KiB Formula & Unused Reclamation Fields):**  
   `SparseFluidVdb.hpp` lines 125–126 comment `activeBricks * 20 KiB` and `maxActiveBricks * 20 KiB`, and `SparseFluidVdb.h` line 12 describes a single `4 KiB/brick` aliased scratch, while `computeSparseVdbMemoryFootprint()` line 143 correctly computes `3 * 8192 = 24 KiB/brick` (`A` 8 KiB + `B` 8 KiB + `scratchA` 4 KiB + `scratchB` 4 KiB, matching `SparseVdbGpuRunner::init`). Additionally, `VdbActiveBrickInfo::idleFrames` and `VdbIndirectDispatch::activeHotBrickCount` are zero-initialized but not yet updated by a brick-eviction pass in `SparseFluidVdb.metal`.
4. **`ApicFlipLiquid.h` / `ApicFlipLiquid.hpp` / `ApicFlipLiquid.metal` (4 Subtle Mismatches):**
   - `ApicFlipLiquid.h` line 189 comments `LiquidSmoothParams` as `(160 bytes)`, whereas line 210 asserts `sizeof(LiquidSmoothParams) == 192` (actual size: `192 B`).
   - `ApicFlipLiquid.h` line 204 comments `curvatureFlowDt` as `(e.g. 0.0008..0.0025)`, whereas `apic_flip_liquid_config.json` and `ApicFlipLiquidConfig` default to `0.22` (range `[1e-5, 0.25]`) because the kernel multiplies by `sqrt(cx * cy) * z`.
   - `ApicFlipLiquid.hpp` lines 164–166 list 5 screen buffers (`4 + 4 + 4 + 8 + 8 = 28 B/px = 7.0 MiB` at `512²`) in the comment, yet say `= 24 B/px (6.0 MiB)` and multiply by `24u` (under-reporting smoother VRAM by `1.0 MiB` at `512²` compared to `ApicLiquidGpuRunner::init` lines 476–480).
   - `ApicFlipLiquid.metal` line 216 hardcodes `g.refCellMassKg / 8.f` when normalizing per-cell `nu` and `sigma` (ignoring non-default `particles_per_cell_ref`), and line 387 hardcodes `phases[0]` for floor wetting adhesion.
5. **`OceanSpectrumCoupler.h` / `OceanSpectrumCoupler.hpp` (Struct Size Comment, `fftWorkBytes` Comment, `sweCoupleMaxDepthM`):**
   - `OceanSpectrumCoupler.h` line 61 comments `OceanSpectrumParams` as `(112 bytes)`, whereas line 93 asserts `sizeof(OceanSpectrumParams) == 96` (actual size: `96 B`).
   - `OceanSpectrumCoupler.h` line 63 comments `fftDim` as `(default 256; supports 16..256)`, whereas `OceanSpectrumCouplerConfig::fromConfig` and `runStockham1dSram` support power-of-two `16..2048`.
   - `OceanSpectrumCoupler.hpp` line 114 comments `fftWorkBytes = 2.0 MiB at 256^2`, whereas line 116 multiplies by `2u` (accounting for the `bufFftWorkA` + `bufFftWorkB` ping-pong pair = `4.0 MiB` at `256²`).
   - `OceanCouplerParams::sweCoupleMaxDepthM` (`swe_couple_max_depth_m = 4.5`) is populated in the GPU uniform struct but not referenced inside `sampleOceanSurface()` or `oceanCoupleToSweBoundary()` (intended for host/downstream coastal blending masks).

---

## 9. Complete Host Metal Integration Cookbook, Full `Thermo/*` API Reference & CI Verification Matrix

This chapter serves as an authoritative quick-reference desk manual for engine programmers wiring Metal resource descriptors, buffer lifetimes, `Thermo/*` C++20 APIs, and automated regression gates without re-reading the headers.

---

### 9.1 Metal Resource Descriptor & Storage Mode Reference Across All Four GPU Fluid Suites

Every buffer and texture below mirrors the verified production runners in `tests/MaterialsFluidGasTest.mm` and `tests/FrontierFluidsTest.mm`. On Apple Silicon Unified Memory, use `MTLResourceStorageModePrivate` for GPU-only ping-pong state (allowing Apple GPU lossless compression and maximum L2 bandwidth) and `MTLResourceStorageModeShared` **only** for CPU-uploaded uniform/emitter descriptors, indirect inspection headers, and unified-memory readback surfaces (`sampleOceanSurface`, `ApicRigidFeedbackGpu`, `VdbRadiantHeatSample`).

#### 9.1.1 `FluidGasCompute` Resource Table

| Resource | Metal Type & Format | Dimensions / Byte Formula | Storage Mode | Ping-Pong / Aliasing Notes |
|---|---|---|---|---|
| `heightA` / `heightB` | `MTLBuffer` (`float`) | `W * H * 4 B` | `Private` | Swap after `sweFusedStepKernel` |
| `qxA` / `qxB`, `qyA` / `qyB` | `MTLBuffer` (`float`) | `W * H * 4 B` each | `Private` | Swap after `sweFusedStepKernel` |
| `bedAndPorosity` | `MTLBuffer` (`float4`) | `W * H * 16 B` | `Private` | Static `(bedZ_m, manningN, porosity, infilMps)` |
| `poreAndSediment` | `MTLBuffer` (`float4`) | `W * H * 16 B` | `Private` | Updated in-place `(poreM, sed, foam01, splashWet01)` |
| `maskA` / `maskB` | `MTLBuffer` (`uint32_t`) | `((tilesX*tilesY+31)>>5) * 4 B` | `Private` | Swap `prevActiveMask` ↔ `curActiveMask` per step |
| `activeTileList` | `MTLBuffer` (`uint32_t`) | `tilesX * tilesY * 4 B` | `Private` | Packed `(tgY << 16) | tgX` |
| `sweIndirect` | `MTLBuffer` (`SweActiveIndirect`) | `16 B` | `Private` / `Shared` | First 12 B = `MTLDispatchThreadgroupsIndirectArguments` |
| `splashEvents` / `splashCount` | `MTLBuffer` (`FoamSplashEvent` / `uint32_t`) | `maxSplashEvents * 32 B` / `4 B` | `Private` / `Shared` | Reset `splashCount = 0` before `sweFusedStepKernel` |
| `velA` / `velB`, `densA` / `densB` | `MTLTextureType3D` `RGBA16Float` | `64 × 64 × 16` (`512 KiB` each) | `Private` | `ShaderRead \| ShaderWrite`; `dens = (smoke, dT, soot, |ω|)` |
| `p0A/B`, `div0` | `MTLTextureType3D` `R32Float` | `64 × 64 × 16` (`256 KiB` each) | `Private` | Level 0 multigrid pressure & divergence |
| `p1A/B`, `div1` | `MTLTextureType3D` `R32Float` | `32 × 32 × 8` (`32 KiB` each) | `Private` | Level 1 multigrid pressure & divergence |
| `p2`, `div2` | `MTLTextureType3D` `R32Float` | `16 × 16 × 4` (`4 KiB` each) | `Private` | Coarsest Level 2 (solved inside 4 KiB TG SRAM) |
| `obsRaw0..2`, `obsMask0..2` | `MTLTextureType3D` `R8Uint` | `64×64×16`, `32×32×8`, `16×16×4` | `Private` | Baked once via `airBakeObstacleMask` + `airCoarsenObstacle` |
| `wakeBuf` / `fbBuf` | `MTLBuffer` (`WakeBody` / `WakeForceFeedback`) | `N * 48 B` / `N * 16 B` | `Shared` / `Private` | Zero `fbBuf` before `airAdvectKernel` |
| `plIn/Out`, `vrIn/Out`, `cmIn/Out` | `MTLBuffer` (`float4`) | `count * 16 B` each (6 buffers) | `Private` | Ping-pong compacted SoA streams (`MaxParticles = 131072`) |
| `drawBuf` | `MTLBuffer` (`DrawPrimitivesIndirectArgs`) | `16 B` | `Private` / `Shared` | Directly feeds `drawPrimitives(indirectBuffer:)` |
| `posBuf`, `velBuf` (Garment XPBD) | `MTLBuffer` (`float4`) | `nodeCount * 16 B` (`≤ 1024`) | `Private` | Updated in-place by single-dispatch `xpbdSolveGarmentKernel` |
| `conBuf`, `colBuf` (Garment XPBD) | `MTLBuffer` (`XpbdConstraint` / `XpbdColliderSphere`) | `M * 16 B` / `K * 16 B` | `Private` / `Shared` | Constraints grouped into ≤8 graph-colored batches (≤512/color) |

#### 9.1.2 `SparseFluidVdb`, `ApicFlipLiquid` & `OceanSpectrumCoupler` Buffer Tables

| Suite | Buffer Symbol | Element Type | Exact Allocation Length | Storage Mode | Role |
|---|---|---|---|---|---|
| **VDB** | `bufBrickTable` | `uint32_t` | `brickDimX * Y * Z * 4 B` (`64 KiB` default) | `Shared` | Coarse page table (`kVdbEmptyBrick = 0xFFFFFFFFu`) |
| **VDB** | `bufActiveBricks` | `VdbActiveBrickInfo` | `maxActiveBricks * 16 B` (`8 KiB`) | `Shared` | Active brick coordinates, flags & slot map |
| **VDB** | `bufIndirect` | `VdbIndirectDispatch` | `32 B` | `Shared` | Indirect TG args + `active/peak/overflow` counters |
| **VDB** | `bufVelDivA`, `bufChemA` | `VdbHalf4` | `maxActiveBricks * 512 * 8 B` (`2 MiB` each) | `Shared` | Canonical active brick state (host readable via `sampleVdbVoxelHost`) |
| **VDB** | `bufVelDivB`, `bufChemB` | `VdbHalf4` | `maxActiveBricks * 512 * 8 B` (`2 MiB` each) | `Private` | Advection ping-pong state |
| **VDB** | `bufScratchA`, `bufScratchB` | `VdbVec2` / `VdbHalf4` | `maxActiveBricks * 512 * 8 B` (`2 MiB` each) | `Private` | BFECC forward scratch & FP32 `(pressure, div)` scratch |
| **VDB** | `bufEmitters`, `bufProbes`, `bufSamples` | `64 B` / `32 B` / `32 B` | `maxEmitters*64`, `maxProbes*32` × 2 | `Shared` | Emitters & `ThermomechanicalPhase` radiant/convective readback |
| **APIC** | `bufParticles` | `ApicLiquidParticle` | `maxParticles * 32 B` (`2.0 MiB` @ 65K) | `Shared` | Ultra-compact 32 B particles |
| **APIC** | `bufGridMassMom` | `ApicInt4` / `float4` | `dimX*Y*Z * 16 B` (`4.0 MiB` @ 64³) | `Private` | P2G fixed-point atomics → in-place `float4(mass, vel)` |
| **APIC** | `bufGridVelPrev` | `ApicHalf4` | `dimX*Y*Z * 8 B` (`2.0 MiB` @ 64³) | `Private` | FLIP `v_old` + raw cell color fraction |
| **APIC** | `bufGridPressProps` | `int2` / `float2` | `dimX*Y*Z * 8 B` (`2.0 MiB` @ 64³) | `Private` | Aliased: `(nu, sigma)` in Passes 1–4 → `(p, rhs)` in Passes 5–7! |
| **APIC** | `bufGridColorSmooth` | `half` (`uint16_t`) | `dimX*Y*Z * 2 B` (`512 KiB` @ 64³) | `Private` | Binomial-smoothed 3D liquid color field for CSF curvature |
| **APIC** | `bufPhases`, `bufColliders`, `bufFeedback` | `32 B` / `64 B` / `32 B` | `maxPhases*32`, `maxColliders*(64+32)` | `Shared` | Phase traits, SDF colliders & two-way rigid buoyancy/drag |
| **APIC** | `bufThickAtomic`, `bufDepthA`, `bufDepthB` | `uint32_t` / `float` | `smoothW * smoothH * 4 B` (`1 MiB` each @ 512²) | `Priv` / `Shrd` | `bufDepthA` aliases ordered-uint atomic depth in-place! |
| **APIC** | `bufNormalThick`, `bufTransDepth` | `ApicHalf4` | `smoothW * smoothH * 8 B` (`2 MiB` each @ 512²) | `Shared` | Final optics outputs for `SpectralCaustics` & `HybridReflections` |
| **Ocean** | `bufH0` | `OceanVec4` | `cascadeCount * N^2 * 16 B` (`2.0 MiB` @ 2×256²) | `Private` | Initial complex `h0(k)` + `(omega, k)` |
| **Ocean** | `bufFftWorkA`, `bufFftWorkB` | `OceanVec2` | `4 * N^2 * 8 B` (`2.0 MiB` each @ 256²) | `Shared` | Reused sequentially across all cascades (4.0 MiB pair) |
| **Ocean** | `bufDispFoam`, `bufNormalJac` | `OceanHalf4` | `cascadeCount * N^2 * 8 B` (`1.0 MiB` each) | `Shared` | Compact RGBA16F cascades (`2.0 MiB` total); CPU readable! |
| **Ocean** | `bufBathy`, `bufSweOut` | `float` / `OceanSweBoundaryCell` | `sweW * sweH * (4 B + 32 B)` (`144 KiB` @ 64²) | `Shared` | Bathymetry depth input & coastal SWE handoff cells |

---

### 9.2 Complete Production Recipe: Multi-Phase `ApicFlipLiquid` Waterfall, Rigid Buoyancy & Curvature-Flow Optics

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp"
#include <cmath>
#include <vector>

using namespace engine::physics::fluids::frontier;
using namespace engine::physics::fluids::frontier::detail;

void buildApicWaterfallAndOpticsScene( engine::core::ConfigRegistry& registry ) {
	const auto res = ApicFlipLiquidConfig::loadDefaultConfig( registry );
	const ApicFlipLiquidConfig cfg = res ? *res.value() : ApicFlipLiquidConfig{};

	// 1. Upload default physical phases (Water=0, Oil=1, Honey=2, Mud=3)
	const std::vector<ApicLiquidPhaseGpu> phases = makeDefaultLiquidPhases( cfg );

	// 2. Pack compact 32 B/particle liquid streams (pouring column + lower catch pool)
	std::vector<ApicLiquidParticle> particles;
	particles.reserve( 8192u );
	const ApicMat3 zeroC{ { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f } };
	for ( int iz = 0; iz < 16; ++iz ) {
		for ( int iy = 0; iy < 16; ++iy ) {
			for ( int ix = 0; ix < 22; ++ix ) {
				ApicParticleUnpacked u{};
				u.pos = { 0.65f + ix * 0.052f, 1.50f + iy * 0.052f, 1.90f + iz * 0.045f };
				u.vel = { 2.1f, 0.f, 0.f };
				u.C = zeroC;
				u.phaseId = ApicPhaseWater;
				u.flags = ApicParticleActive;
				particles.push_back( packApicParticle32( u ) );
			}
		}
	}

	// 3. Configure static 3D step ledge + dynamic two-way buoyant rigid sphere
	const std::vector<ApicColliderGpu> colliders = {
		makeApicBoxCollider( /*centerM=*/{ 0.95f, 1.90f, 0.89f }, /*halfExtentsM=*/{ 0.85f, 1.80f, 0.89f },
							 /*velMps=*/{ 0.f, 0.f, 0.f }, /*friction=*/0.05f, /*restitution=*/0.05f,
							 /*dynamicBody=*/false ),
		makeApicSphereCollider( /*centerM=*/{ 2.35f, 1.90f, 0.34f }, /*radiusM=*/0.22f,
								/*velMps=*/{ 0.f, 0.f, -0.5f }, /*friction=*/0.20f, /*restitution=*/0.10f,
								/*dynamicBody=*/true ),
	};

	// 4. Build simulation uniforms (scale-invariant associative fixed-point scales computed automatically!)
	ApicSimParams simParams = makeApicSimParams(
		cfg, /*originM=*/{ 0.f, 0.f, 0.f }, uint32_t( particles.size() ), uint32_t( colliders.size() ), 0u,
		uint32_t( phases.size() ) );

	// 5. Build narrow-band bilateral curvature-flow optics uniforms for the active render camera
	const float fovYRad = 50.f * 0.0174532925f;
	const float focalPx = 0.5f * float( cfg.smoothHeight ) / std::tan( 0.5f * fovYRad );
	LiquidSmoothParams smoothParams{};
	smoothParams.width = cfg.smoothWidth;
	smoothParams.height = cfg.smoothHeight;
	smoothParams.particleCount = uint32_t( particles.size() );
	smoothParams.particleRadiusM = cfg.splatParticleRadiusM;
	smoothParams.focalLengthPxX = focalPx;
	smoothParams.focalLengthPxY = focalPx;
	smoothParams.nearPlaneM = 0.1f;
	smoothParams.farPlaneM = 30.f;
	smoothParams.curvatureFlowDt = cfg.curvatureFlowDt;
	smoothParams.bilateralDepthSigmaM = cfg.bilateralDepthSigmaM;
	smoothParams.thicknessScaleM = cfg.thicknessScaleM;
	smoothParams.beerLambertSigmaRgb = { cfg.beerLambertAbsR, cfg.beerLambertAbsG, cfg.beerLambertAbsB,
										 kApicWaterIor };

	// After GPU step completes, read back exact Newton 3rd-law buoyant lift & drag impulse on collider[1]:
	ApicRigidFeedbackGpu fb{};
	const ApicVec3 buoyancyForceN = rigidFeedbackBuoyancyN( fb );
	const ApicVec3 dragImpulseNs = rigidFeedbackDragImpulseNs( fb );
	(void)simParams; (void)smoothParams; (void)buoyancyForceN; (void)dragImpulseNs;
}
```

#### Configuring Non-Helper Collider Primitives (`ApicColliderPlane` & `ApicColliderCapsule`)

`ApicFlipLiquid.hpp` provides `makeApicBoxCollider` and `makeApicSphereCollider`. For `ApicColliderPlane` (`2u`) and `ApicColliderCapsule` (`3u`), pack the enum bits into `p1AndType.w` via `std::memcpy` (matching `as_type<uint32_t>(c.p1AndType.w)` in `apicEvalColliderSdf`):
- **Plane (`ApicColliderPlane = 2u`):** `p1AndType.xyz` = unit outward normal $\hat{\mathbf{n}}$, `extra.y` = plane offset $d$ so $\phi(\mathbf{x}) = \hat{\mathbf{n}}\cdot\mathbf{x} - d$, `extra.z = 1.f` (active).
- **Capsule (`ApicColliderCapsule = 3u`):** `p0AndRadiusM.xyz` = segment start $\mathbf{a}$, `p0AndRadiusM.w` = radius $R$, `p1AndType.xyz` = segment end $\mathbf{b}$, `extra.z = 1.f`.

---

### 9.3 Complete `Thermo/*` C++20 API, Error Contract & Constant Quick-Reference

#### 9.3.1 `WaterEquation.hpp` (`engine::physics::thermo::ordinary`)

| Symbol | Signature / Fields | Domain / Preconditions | Throws |
|---|---|---|---|
| `tripleK`, `criticalK`, `criticalPa` | `273.16 K`, `647.096 K`, `22.064e6 Pa` | Constants | Never |
| `struct Law` | `specificM3Kg, dVdP, dVdT, d2VdT2, cpJkgK, viscosityPaS, conductivityWmK, tensionNm, primitiveJkg`; `isothermalPa()`, `soundMps(k)` | `0.1 MPa` ordinary water | Never |
| `struct ThermalLaw` / `ThermalLawDeriv` / `ThermalLawFloat` | Compact 3-field (`specificM3Kg, dVdT, primitiveJkg`) + optional `cpJkgK, d2VdT2` | Liquid range `[253.15, 383.15] K` | Never |
| `reference(double k)` / `referenceAnalytic(k)` | Returns `Law` | `253.15 <= k <= 383.15` | `std::domain_error` |
| `referenceThermal(k)` / `referenceThermalWithDerivs(k)` | Returns `ThermalLaw` / `ThermalLawDeriv` | `253.15 <= k <= 383.15` | `std::domain_error` |
| `referenceThermal4(const double k[4], ThermalLaw out[4])` | 4-wide NEON64 quintic Hermite LUT | All 4 `k[i] ∈ [253.15, 383.15]` | `std::domain_error` |
| `referenceThermal4f(const float k[4], ThermalLawFloat out[4])` | 4-wide NEON32 register-only Remez Estrin (`noexcept`) | Auto-clamps `k[i]` to `[253.15, 383.15]` | Never (`noexcept`) |
| `referenceThermalBatchF(k, spec, dvdt, prim, n)` | 16-wide SoA interleaved Horner6 (`noexcept`) | Auto-clamps `k[i]` to `[253.15, 383.15]` | Never (`noexcept`) |
| `saturation(k)` / `saturationAnalytic(k)` / `saturation4(k, out)` | Returns `Saturation{ pa, dpdT }` | `tripleK <= k < criticalK` | `std::domain_error` |
| `boilingK(double absolutePa)` | Returns exact boiling temperature (K) | `triplePa <= pa < criticalPa` | `std::domain_error` |
| `latentJkg(k)` / `latentJkgAnalytic(k)` / `latentJkg4(k, out)` | Returns enthalpy of vaporization (J/kg) | `tripleK <= k < criticalK` | `std::domain_error` |

**Pole-Warped Remez Degree-6 Minimax Constants (`WaterEquation.hpp:188–195`):**  
Coordinate transform $x = \sqrt{T - 232.0} - 8.44661045$ (`thermPoleK = 232.0f`, `thermSqrtMid = 8.44661045f`) cancels the IAPWS SR6-08 supercooled singularity at `232 K`, achieving `7.87e-7` max relative error on `specificM3Kg`, `8.66e-7` on `primitiveJkg`, and `8.68e-11` max absolute error on `dVdT` across 100,000 samples using 7 `float` coefficients per channel with zero LUT loads and zero divisions.

#### 9.3.2 `LiquidProperties.hpp`, `LiquidCondition.hpp`, `Enthalpy.hpp`, `Condensation.hpp`, `WaveModes.hpp`

| Header | Public Symbol | Key Behavior / Contract | Error Contract |
|---|---|---|---|
| `LiquidProperties.hpp` | `valid(const Data&)` | Enforces strict consistency: `Aqueous` ↔ `VaporLaw::Water` & `ViscosityLaw::Water`; salinity `∈ [0, 42]` for aqueous and `0` for non-aqueous; non-zero phase fields consistent | Returns `bool` |
| `LiquidProperties.hpp` | `evaluate(profile, kelvin, absolutePa)` | Computes complete `Properties` struct + derived `kinematicM2S()`, `diffusivityM2S()`, `prandtl()`, `capillaryLengthM(accel)`, `superheated()`, `belowFusion()` | `std::domain_error` if state out of range or degenerate |
| `LiquidProperties.hpp` | `head(surface, depthM, downMps2)` | Isothermal hydrostatic column integration via conjugate root | `std::invalid_argument` (bad inputs), `std::domain_error` (`ratio >= 0.02`) |
| `LiquidProperties.hpp` | `activity(s)`, `freezing(d, pa)`, `boiling(d, pa)`, `vapor(d, k)`, `latent(d, k)` | Standalone phase-curve evaluators (UNESCO 44 freezing, DIPPR 101 ethanol, Clausius–Clapeyron integrated) | `std::invalid_argument` / `std::domain_error` |
| `LiquidCondition.hpp` | `fills::{Temperate, Coastal, Distillate, Humectant, LightBath, HeavyBath}` | 6 registered `Fill` assets with canonical UUIDs matching `catalog::all` | `Placement` ctor throws `std::invalid_argument` on unregistered UUID |
| `Enthalpy.hpp` | `charge(profile, k, pa, kg)` | Creates extensive `Charge{ massKg, saltKg, enthalpyJ }` referenced to `273.15 K, 101325 Pa` | `std::invalid_argument` / `std::overflow_error` |
| `Enthalpy.hpp` | `Charge::portion(fraction)` / `operator+=` | Exact extensive splitting (`fraction ∈ [0, 1]`) and conservative addition | `std::invalid_argument` if fraction out of `[0, 1]` |
| `Enthalpy.hpp` | `advance(profile, pa, initial, heatJ)` | Advances parcel through sensible heating/cooling, ice/brine liquidus freezing, or boiling | `std::invalid_argument` / `std::domain_error` |
| `Enthalpy.hpp` | `evaporate(profile, pa, initial, requestedKg, heatJ)` | Energy-bounded evaporative cooling with freezing floor & optional boiling | `std::invalid_argument` |
| `Enthalpy.hpp` | `atPhase(profile, pa, phase)` | Evaluates mobile liquid `Properties` at the brine salinity and temperature of a `Phase` | `std::domain_error` if `liquidKg <= 0` |
| `Enthalpy.hpp` | `enthalpy::{sensible, sensibleAndCp, sensible4, invert, invert4}` | Low-level scalar & 4-wide NEON sensible enthalpy forward/inverse solvers | `std::domain_error` if Newton fails to converge in 32 steps |
| `Condensation.hpp` | `moist::{saturationPa, saturationPaAnalytic, saturationWithDeriv, saturationPa4, saturationWithDeriv2}` | Hybrid WMO (`≤60 °C`) + IAPWS (`>60 °C`) quintic saturation curves (scalar + NEON64) | Never (analytical fallback below `-60 °C`, clamped above `boilC`) |
| `Condensation.hpp` | `moist::Exhaust::source(waterKg, volM3, K)` | Converts steam mass/volume/T to dry-air humidity ratio (`ratio == 0` = pre-condensed liquid contract) | `std::logic_error` if partial pressure exceeds `101325 Pa * (1 + 1e-6)` |
| `Condensation.hpp` | `moist::Environment::condensed` / `condensed4` | Solves adiabatic vent dilution + condensation fraction `[0, 1]` via pole-free Newton | Never |
| `WaveModes.hpp` | `modes::surface(k, h, g, rho, sigma, mu)` | Exact Ghahraman & Bene (2023) viscous dispersion mode (`omega, groupMps, decayPerS, derivativeMps, restoringPerS`) | Returns `{}` on non-positive inputs; `std::domain_error` if root unresolved |
| `WaveModes.hpp` | `Dispersion::settle(cm, residualCmS, capCm, seconds)` | Two-pole dimple relaxation closure in cm & cm/s | Never |
| `CloudSample.h` | `CloudSample{ kelvin, weight }`, `PriorTemperatures`, `cloudSample(lane, lanes, ticks, kelvin, earlier, offset)` | Bit-identical C++/Metal (`#ifdef __METAL_VERSION__`) equal-duration quadrature over newest-first release temperature history; exact remainder normalization when `lanes % ticks != 0` | Precondition `0 <= lane < lanes`, `0 <= ticks <= lanes` |

---

### 9.4 Automated Regression Suites & CI Acceptance Gates

Before shipping any tuning, shader edit, or config override across Fluids/Thermo, run the serialized test harnesses (respecting single-GPU machine discipline on Apple Silicon):

| Test Executable Source | Key Quantitative Assertions Enforced by CI |
|---|---|
| `OrraMetal/tests/MaterialsFluidGasTest.mm` | • `WaterEquation`: `maxRelRef < 1e-11`, `maxAbsDvdt < 1e-15`, `maxRelTherm4 < 1e-12`, `maxRelBatchF < 1e-6`, `maxRelSat < 1e-11`, `maxRelLat < 1e-10`, `maxBoilErr < 1e-9 K`<br>• `Enthalpy`: `maxInvErr < 1e-10`, `maxEvapMassErr < 1e-14`, `maxEvapHeatErr < 1e-7`<br>• `Condensation`: `maxCondPaErr < 1e-2`, `maxCond4Diff < 1e-12`<br>• `FluidGasCompute` SWE: Lake-at-rest `< 1e-5`, 64-heading isotropic drag parity, pore absorption zero phantom KE, sparse frontier mass error `< 1e-9` (`< 1e-12` drizzle), `FluidSpatialCell` bit-exact vs brute force<br>• `FluidGasCompute` 3D Air NS: `divReduction > 20×` (M5 Max measured `132.3×`), plume rises `> 1.0` voxel, non-zero `WakeForceFeedback`, zero velocity inside obstacles<br>• `FluidGasCompute` Particles & XPBD: 65,536 compaction exact `32,768` alive, zero NaN; 1,024-node garment `maxPinDrift < 1e-6`, `maxStretchPct < 5%`, `minSphereClear > -1e-3 m` |
| `OrraMetal/tests/FrontierFluidsTest.mm` | • Strict schema v1 rejection of malformed/unknown JSON keys + upward capacity override proofs (`brick_dim_x=1024`, `max_active_bricks=262144`, `max_particles=16M`, `fft_dim=1024`, `cascade_count=6`)<br>• `SparseFluidVdb`: BFECC peak gradient `≥ 1.5×` sharper & peak `> 1.25×` higher than 1st-order SL; `0` bricks in empty corners; `< 5%` dense half VRAM; `maxTempEx > 650 K`; `maxUz > 1.5 m/s`; radiant+conv `> 1000 W/m²`; water quench cuts core temp `> 45%` & flashes steam; GPU `p50 < 0.35 ms`<br>• `ApicFlipLiquid`: Exact `32 B` particle round-trip `< 0.02` error; waterfall simultaneous ledge+cascade + sphere buoyancy `> 2 N`; vortex angular momentum retention `> 95%` (measured `99.75%`); droplet aspect ratio contracts `< 0.80×`; Honey shear `< 0.65×` Water; curvature-flow bump reduction `> 3.0×` & Beer–Lambert `T_R < T_G < T_B`; `≥ 15×` less VRAM than UE 5.9<br>• `OceanSpectrumCoupler`: Stockham 2D IFFT vs double DFT `maxErr < 1e-4`; monotonic $H_s(15) > H_s(10) > H_s(5)$; shallow `0.2 m` rmsZ `< 0.25×` deep `23 m`; shoreline surf foam `> 0.75` peak; CPU/GPU `sampleOceanSurface` diff `< 1e-3`; GPU `p50 < 0.25 ms`<br>• Combined Frontier Fluids VRAM savings `≥ 10×` vs UE 5.9 (`~23.3×–24.0×` achieved!) |
| `OrraMetal/tests/{WaterEquation,Condensation,Enthalpy,WaveModes,LiquidProperties}Test.cpp` | Unit-level thermodynamic invariants, UNESCO 44 salinity bounds, supercooled extensions, and Ghahraman & Bene (2023) root coalescence proofs |

---

## Appendix A — Exact IAPWS SR6-08 (2011) & SR1-86 Reference Coefficients (`WaterEquation.hpp`)

`Engine/Physics/Thermo/WaterEquation.hpp` (`namespace engine::physics::thermo::ordinary`) implements the exact analytical International Association for the Properties of Water and Steam (IAPWS) SR6-08 (2011) 0.1 MPa liquid-water reference formulation (valid over $T \in [253.15, 383.15]\text{ K}$, including supercooled liquid down to $-20^\circ\text{C}$) together with the IAPWS SR1-86 vapour-liquid saturation curve ($T \in [273.16, 647.096)\text{ K}$), backed by precomputed **quintic-Hermite LUTs** (`QuinticPoly::fromHermite`) and ARM64 NEON batch evaluators achieving `< 1e-12` relative accuracy with **zero runtime `std::pow`, `std::exp`, or `std::cbrt` calls**.

### A.1 Fundamental Constants & Exact Power-Series Basis

| Constant / Basis | Symbol / Code Identifier | Exact Value (`WaterEquation.hpp`) | Physical Meaning |
|---|---|---|---|
| Specific gas constant of water | `R` | `461.51805` $\text{J/(kg}\cdot\text{K)}$ | $R_{\text{univ}} / M_{\text{H}_2\text{O}}$ |
| Triple-point temperature | `tripleK` | `273.16` K (`0.01 °C`) | Lower bound of liquid-vapour saturation arc |
| Critical temperature | `criticalK` | `647.096` K (`373.946 °C`) | Upper bound of liquid-vapour saturation arc |
| Critical pressure | `criticalPa` | `22.064e6` Pa (`22.064 MPa`) | Saturation pressure at critical point |
| Critical density divisor | `322.` (line 110) | `322.0` $\text{kg/m}^3$ | $\rho_c$ used in Clausius-Clapeyron latent heat |
| High-$T$ singular variable | `a` | $10 / (593 - T)$ | High-temperature liquid expansion pole |
| Low-$T$ supercooled variable | `b` | $10 / (T - 232)$ | Supercooled anomaly pole near $232\text{ K}$ |
| Transport reduced variable | `x` | $300 / T$ | Dynamic viscosity & thermal conductivity basis |
| Surface-tension reduced temp | `tau` | $1 - T / 647.096$ | IAPWS surface-tension scaling variable |

Each `Power::sum(variable, sign, coefficient)` simultaneously computes the series value $f$, first temperature derivative $df/dT$ (`rate = variable * 0.1`), and second temperature derivative $d^2f/dT^2$ in a single pass with zero finite differencing (`WaterEquation.hpp` lines 35–48):

| Series (`referenceAnalytic`) | Variable & Sign | Exact Non-Zero Polynomial Coefficients $[n: c_n]$ |
|---|---|---|
| Enthalpy high-$T$ `h` | `a`, `+1` | `[4: -1.661470539e5, 5: +2.708781640e6, 7: -1.557191544e8]` |
| Enthalpy low-$T$ `l` | `b`, `-1` | `[2: -0.8237426256, 3: +1.908956353, 4: -2.017597384, 5: +0.8546361348]` |
| Volume high-$T$ `va` | `a`, `+1` | `[0: +1.93763157e-2, 4: +6.74458446e3, 5: -2.22521604e5, 7: +1.00231247e8, 8: -1.63552118e9, 9: +8.32299658e9]` |
| Volume low-$T$ `vb` | `b`, `-1` | `[1: +5.78545292e-3, 2: -1.53195665e-2, 3: +3.11337859e-2, 4: -4.23546241e-2, 5: +3.38713507e-2, 6: -1.19946761e-2]` |
| Compressibility high-$T$ `pa` | `a`, `+1` | `[1: -7.5245878e-6, 3: -1.3767418e-2, 5: +1.0627293e1, 6: -2.0457795e2, 7: +1.2037414e3]` |
| Compressibility low-$T$ `pb` | `b`, `-1` | `[1: -3.1091470e-6, 3: +2.8964919e-5, 4: -1.3112763e-4, 5: +3.0410453e-4, 6: -3.9034594e-4, 7: +2.3403117e-4, 9: -4.8510101e-5]` |

### A.2 Derived Thermodynamic, Transport & Saturation Formulas

From `referenceAnalytic(k)` (`WaterEquation.hpp` lines 75–86):
- **Specific Volume & Derivatives:** $v = R\cdot 10^{-4}(v_a + v_b)$ $[\text{m}^3/\text{kg}]$, $\partial v/\partial p = R\cdot 10^{-9}(p_a + p_b)$, $\partial v/\partial T = R\cdot 10^{-4}(v_a' + v_b')$, $\partial^2 v/\partial T^2 = R\cdot 10^{-4}(v_a'' + v_b'')$.
- **Isobaric Specific Heat & Enthalpy Primitive:**
  $$c_p = R\left(8.983025854 - 10\,T\,(h'' + l'')\right), \qquad h_{\text{prim}} = R\left(8.983025854\,T - 10\left(T(h' + l') - h - l\right)\right)$$
- **Isothermal Bulk Modulus & Adiabatic Speed of Sound (`Law` lines 20–24):**
  $$K_T = -\frac{v}{\partial v/\partial p}, \qquad c_s(T) = \frac{v}{\sqrt{-\left(\partial v/\partial p + \frac{T}{c_p}(\partial v/\partial T)^2\right)}}$$
- **Dynamic Viscosity ($\text{Pa}\cdot\text{s}$), Thermal Conductivity ($\text{W/(m}\cdot\text{K)}$) & Surface Tension ($\text{N/m}$):**
  $$\mu(T) = 10^{-6}\left(280.68\,x^{1.9} + 511.45\,x^{7.7} + 61.131\,x^{19.6} + 0.45903\,x^{40}\right)$$
  $$k_t(T) = 1.663\,x^{1.15} - 1.7781\,x^{3.4} + 1.1567\,x^6 - 0.432115\,x^{7.6}, \qquad \gamma(T) = 0.2358\,\tau^{1.256}(1 - 0.625\,\tau)$$
- **IAPWS SR1-86 Saturation Vapour Pressure & Exact Derivative (`saturationAnalytic`, lines 88–99):**
  With $\vartheta = 1 - T/T_c$ and coefficients $a_1 = -7.85951783$, $a_2 = +1.84408259$, $a_3 = -11.7866497$, $a_4 = +22.6807411$, $a_5 = -15.9618719$, $a_6 = +1.80122502$:
  $$\ln\!\left(\frac{p_{\text{sat}}}{p_c}\right) = \frac{T_c}{T}\left(a_1\vartheta + a_2\vartheta^{1.5} + a_3\vartheta^3 + a_4\vartheta^{3.5} + a_5\vartheta^4 + a_6\vartheta^{7.5}\right)$$
  $$\frac{dp_{\text{sat}}}{dT} = -\frac{p_{\text{sat}}}{T}\left(\ln\!\frac{p_{\text{sat}}}{p_c} + \frac{d}{d\vartheta}\!\left[\frac{T}{T_c}\ln\frac{p_{\text{sat}}}{p_c}\right]\right)$$
- **Clausius-Clapeyron Latent Heat of Vaporization (`latentJkgAnalytic`, lines 101–111):**
  With $x_c = \vartheta^{1/3}$, saturated liquid density ratio $l = \rho_l / \rho_c$, and saturated vapour log-density ratio $v = \ln(\rho_v / \rho_c)$:
  $$h_{fg}(T) = \frac{T}{\rho_c}\,\frac{dp_{\text{sat}}}{dT}\left(e^{-v} - \frac{1}{l}\right), \qquad \rho_c = 322\text{ kg/m}^3$$

### A.3 Quintic-Hermite LUT Formulation (`detail::QuinticPoly`)

On each subinterval $[T_0, T_0 + h]$ with local parameter $t = (T - T_0)/h \in [0, 1]$, `QuinticPoly::fromHermite(y0, d0, s0, y1, d1, s1, h)` constructs the exact $C^2$-continuous degree-5 Hermite interpolant matching value $y$, first derivative $d$, and second derivative $s$ at both endpoints (`WaterEquation.hpp` lines 114–138):

$$c_0 = y_0, \quad c_1 = d_0 h, \quad c_2 = \tfrac{1}{2} s_0 h^2$$
$$c_3 = 10\Delta y - 6 m_0 - 4 m_1 - \tfrac{3}{2}a_0 + \tfrac{1}{2}a_1, \quad c_4 = -15\Delta y + 8 m_0 + 7 m_1 + \tfrac{3}{2}a_0 - a_1, \quad c_5 = 6\Delta y - 3 m_0 - 3 m_1 - \tfrac{1}{2}a_0 + \tfrac{1}{2}a_1$$

where $m_k = d_k h$ and $a_k = s_k h^2$. Evaluation uses an instruction-level-parallel Estrin scheme `(c0 + t*c1) + t^2*(c2 + t*c3) + t^4*(c4 + t*c5)` that pipelines cleanly on Apple Silicon FP64/NEON units without serial Horner stalls.

| State Point ($T$) | $\rho = 1/v$ ($\text{kg/m}^3$) | $c_p$ ($\text{J/(kg}\cdot\text{K)}$) | $\mu$ ($\text{mPa}\cdot\text{s}$) | $\gamma$ ($\text{mN/m}$) | $p_{\text{sat}}$ ($\text{kPa}$) | $h_{fg}$ ($\text{MJ/kg}$) |
|---|---|---|---|---|---|---|
| `273.16 K` (`0.01 °C`) | `999.84` | `4,219.9` | `1.792` | `75.65` | `0.6117` | `2.501` |
| `288.15 K` (`15.0 °C`) | `999.10` | `4,188.8` | `1.138` | `73.49` | `1.7058` | `2.465` |
| `293.15 K` (`20.0 °C`) | `998.21` | `4,184.4` | `1.002` | `72.74` | `2.3393` | `2.454` |
| `373.15 K` (`100.0 °C`) | `958.37` | `4,215.7` | `0.282` | `58.91` | `101.42` | `2.256` |

---

## Appendix B — `FluidGasCompute` Single-Dispatch Threadgroup-Resident GPU Garment XPBD (`xpbdSolveGarmentKernel`)

In addition to the 18-core CPU `XpbdSoftBodyCloth` Frontier solver (documented in [ContinuumSoftBodyAndAero.md](../Frontier/ContinuumSoftBodyAndAero.md)), `Engine/Physics/Fluids/FluidGasCompute.metal` (lines 1308–1439) provides a **single-dispatch, threadgroup-SRAM-resident GPU XPBD cloth/hair kernel** (`xpbdSolveGarmentKernel`) directly coupled to both the 3D `airVelocityTex` Navier-Stokes grid and the 2D `sweHeightTex` Shallow-Water heightfield.

### B.1 Architecture: 1 Dispatch Replacing 50 Global Passes (Unpacked `float4` SRAM & 64-Stripe Zero-Drop Constraints)

For any character garment or cape with `nodeCount <= 1024`, a single `256`-thread threadgroup loads all node positions into unpacked **`threadgroup float4 sPos[1024]` (`16,384 B` = `16.0 KiB` SRAM)**, holds `prevP[4]` and `vdReg[4]` (`4` nodes per thread) plus **64 contiguous Lagrange-multiplier stripes** `float lam[kMaxLamStripes]` (`kMaxLamStripes = 64u`, up to `16,384` constraints across up to `8` color batches with **zero per-color 512/1024-constraint truncation**) **strictly in registers**:
- **Zero global `prevPos` buffer**, **zero global `lambda` buffer**, **zero CPU `memset`**, and **1 GPU dispatch** instead of `1 predict + 8 colors * 6 iters + 1 finalize = 50` dispatches!
- **Staggered MAC Hardware 3D Air Coupling:** Each free node (`pm.w > 0`) samples `airVelocityTex` via `sampleMacVelocityHW` over the 3D Eulerian air domain.
- **Smooth Bilinear SWE Wet-Hem Drag Boost (`1.0× → 4.0×`):** Reads `waterH = sampleSweHeightBilinear(sweHeightTex, sweUv, sweDims)` and smoothly ramps `wetDragBoost = mix(1.f, 4.f, smoothstep(0.f, clamp(waterH, 0.005f, 0.03f), submergeM))` so submerged hems drag smoothly without snapping at cell boundaries.
- **8-Color Multi-Stripe Register-Resident Projection:** Loops `iter = 0..params.iterations - 1`, `col = 0..min(colorCount, 8) - 1`, and `s = 0..((bCnt + 255) >> 8) - 1` inside `sPos[]` with a single `threadgroup_barrier(mem_flags::mem_threadgroup)` per color, followed by body sphere collision, floor clamping, and single coalesced global store.

### B.2 Exact ABI Layout (`XpbdGarmentParams` — Shared in `FluidGasCompute.hpp:311-324`)

`XpbdParams` (`64 B`), `XpbdConstraint` (`16 B`), `XpbdColliderSphere` (`16 B`), and `XpbdGarmentParams` (`160 B`, `static_assert(sizeof(XpbdGarmentParams) == 160)`) are all shared directly in `FluidGasCompute.hpp`:

```text
XpbdGarmentParams (160 Bytes — Shared in FluidGasCompute.hpp:311-324 & FluidGasCompute.metal)
=============================================================================================================
+000..+063: XpbdParams base (64 B):
            +00: nodeCount       +04: batchOffset      +08: batchCount        +12: colliderCount
            +16: dtS             +20: gravityMps2 (-)  +24: airDragCoeff      +28: damping
            +32: floorZM         +36: airOriginXM      +40: airOriginYM       +44: airOriginZM
            +48: airInvExtentXYM +52: airInvExtentZM   +56: sweOriginXM       +60: sweOriginYM
+064..+095: +64: sweInvExtentXYM +68: invDt            +72: invDt2            +76: colorCount (<= 8)
            +80: iterations      +84: pad0             +88: pad1              +92: pad2
+096..+127: uint32_t batchOffsets[8]  (starting constraint index per color wave 0..7)
+128..+159: uint32_t batchCounts[8]   (constraint count per color wave 0..7; multi-stripe up to 16,384 total)
=============================================================================================================
```

*(Sign Convention Note: `xpbdSolveGarmentKernel` line 1424 adds `float3(0, 0, params.base.gravityMps2)` directly, matching the signed negative convention `gravityMps2 = -9.80665f` used by `XpbdSoftBodyClothConfig`.)*

| Kernel | Dispatch | Buffers (`[[buffer(n)]]`) | Textures (`[[texture(n)]]`) |
|---|---|---|---|
| `xpbdSolveGarmentKernel` | `(1, 1, 1)` TG of `(256, 1, 1)` per garment | `0`: `XpbdGarmentParams (160 B)`, `1`: `float4* posInvMass`, `2`: `float4* velDrag`, `3`: `XpbdConstraint*`, `4`: `XpbdColliderSphere*` | `0`: `airVelocityTex (3D, sample)`, `1`: `sweHeightTex (2D, read)` |

---

## Appendix C — Companion Coupled Continuum Upgrades (Groom, Decay & Hardware RT Acoustics)

Coupled strand, weathering, and wave-acoustic subsystems share the same zero-artifact filtering, wait-free atomic, and spectral-conservation standards as OrraMetal's GPU fluids:

| Subsystem & Manual Cross-Link | Source Headers / Shaders | Verified Architectural Upgrade |
| :--- | :--- | :--- |
| **`GroomAndHairEngine`** ([FrontierBiomechanicalRigging.md](../../Rigging/FrontierBiomechanicalRigging.md)) | `Engine/Rigging/Groom/GroomAndHairEngine.{h,metal}` | **2×2 Bilinear FOM Footprint Splat & 2×2 Bilinear PCF Transmittance (`groomProjectToFomLightSpaceContinuous`, `.h:2102-2120`, `.metal:236`):** Splats Fourier Opacity Map harmonics across a 2×2 bilinear footprint using wait-free commutative `int32` fixed-point atomics and evaluates each of the 4 PCF shadow texels inside its own native `depthMin` phase frame before bilinear blending — eliminating pixelated shadow aliasing on wet and wind-blown hair strands. |
| **`DecayAndAgingDeformation`** ([SurfaceLiquidSeepageAgingAndSpectralOptics.md](SurfaceLiquidSeepageAgingAndSpectralOptics.md)) | `Engine/Physics/Fluids/Frontier/DecayAndAgingDeformation.{h,metal}` | **Separated `R8Unorm` Perforation Mask (`perfMaskTex`) & Decode-Before-Filter Legacy Sampler (`.h:1770`, `.metal:46, 113`):** Moves perforation alpha out of packed BRDF slots into a dedicated 1 B/texel `R8Unorm` `perfMaskTex` baked by `decayBakeSurfaceAtlasSeparatedKernel`, and provides a decode-before-filter bilinear sampler for legacy 3-texture `brdfTex` atlases — eliminating dark mip/filtering halos along corroded rust holes and torn fabric edges. |
| **`HardwareRtAcoustics` & `PartitionedConvolutionAndVocalSynth`** ([HardwareRtAcousticsConvolutionAndVocalSynth.md](../../Audio/Frontier/HardwareRtAcousticsConvolutionAndVocalSynth.md)) | `Engine/Audio/Frontier/HardwareRtAcoustics.{h,hpp,metal}`, `PartitionedConvolutionAndVocalSynth.hpp` | **Branchless Duff (2017) Orthonormal Basis (`.metal:17`)** eliminating the tangent flip at `|n.z| == 0.9`; **8-Band Spectrally Colored RIR (`125 Hz – 16 kHz`, `.hpp:790-841`)** combining discrete 8-band colored early reflection taps with an 8-band frequency-dependent late velvet-noise tail; and **PolyBLEP / PolyBLAMP Anti-Aliased Glottal Synthesis (`PartitionedConvolutionAndVocalSynth.hpp:1284-1365`)** smoothly applying 2-point quadratic PolyBLEP step and 2-point cubic PolyBLAMP slope residuals at period wrap, peak-flow inflection, and glottal closure. |
