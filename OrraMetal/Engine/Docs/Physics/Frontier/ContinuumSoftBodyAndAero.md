# OrraMetal Frontier Physics Reference Manual: Continuum MPM, 18-Core XPBD Soft Bodies & Vortex-Shockwave Aerodynamics

**Subsystem Scope:** `engine::physics::frontier` (`MpmContinuum`, `XpbdSoftBodyCloth`, `AeroVortexField`)  
**Target Architecture:** Apple Silicon Unified Memory Architecture — Apple M5 Max (40-Core Metal GPU + 18-Core CPU: 6 Super + 12 Performance Cores, ARM64 NEON, 128-byte cache lines)  
**Authoritative Live Sources:**
- `Engine/Physics/Frontier/MpmContinuum.{h,hpp,metal}` & `Engine/Config/Physics/Frontier/mpm_continuum_config.json`
- `Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp`, `Engine/Physics/Frontier/XpbdDistance.hpp` & `Engine/Config/Physics/Frontier/xpbd_soft_body_cloth_config.json`
- `Engine/Physics/Frontier/AeroVortexField.{h,hpp,metal}` & `Engine/Config/Physics/Frontier/aero_vortex_field_config.json`
- Verification & Benchmark Harness: `tests/FrontierPhysicsTest.mm`

---

## Table of Contents

1. [Architecture Overview & System Selection Decision Trees](#1-architecture-overview--system-selection-decision-trees)
2. [Chapter 1 — `MpmContinuum`: 40-Core GPU MLS-MPM Multi-Material Continuum Solver](#2-chapter-1--mpmcontinuum-40-core-gpu-mls-mpm-multi-material-continuum-solver)
3. [Chapter 2 — `XpbdSoftBodyCloth`: 18-Core Deterministic XPBD, Cosserat Rods & Hill Muscles](#3-chapter-2--xpbdsoftbodycloth-18-core-deterministic-xpbd-cosserat-rods--hill-muscles)
4. [Chapter 3 — `AeroVortexField`: Lagrangian Vortex-Particle Aerodynamics & Mach-343 Shockwaves](#4-chapter-3--aerovortexfield-lagrangian-vortex-particle-aerodynamics--mach-343-shockwaves)
5. [Chapter 4 — End-to-End Multi-Physics Coupling Recipes](#5-chapter-4--end-to-end-multi-physics-coupling-recipes)
6. [Chapter 5 — Apple M5 Max Performance Roofline, VRAM Budgets & UE 5.9 Comparison](#6-chapter-5--apple-m5-max-performance-roofline-vram-budgets--ue-59-comparison)
7. [Chapter 6 — Production Troubleshooting & Live Source-vs-Config Audit](#7-chapter-6--production-troubleshooting--live-source-vs-config-audit)

---

## 1. Architecture Overview & System Selection Decision Trees

OrraMetal's Frontier Physics suite unifies three distinct mathematical domains inside a single `8.11 MiB` total footprint (**23.4x leaner than equivalent Unreal Engine 5.9 Chaos/Niagara budgets of ~190 MiB**), engineered around zero steady-state heap allocations, bit-exact CPU-to-GPU shared headers (`#ifdef __METAL_VERSION__`), and Apple M5 Max hardware affinity:

| Subsystem | Physical Domain | Compute Target | Memory Layout | M5 Max Measured Throughput | Suite Footprint (vs UE 5.9) |
|---|---|---|---|---|---|
| **`MpmContinuum`** | Elastoplastic continua: hyperelastic solids, snow, Drucker-Prager mud/sand, brittle fracture, Tait liquids | 40-Core Metal GPU (`4` compute passes/substep) | `48 B/particle` (`3 x uint4` SoA) + `16 B/node` in-place grid | `0.115 ms/step` (65,536 multi-material particles, `64^3` grid) | `7.01 MiB` vs `140.0 MiB` (**20.0x** leaner) |
| **`XpbdSoftBodyCloth`** | Anisotropic woven textiles, wet mass/damping, tearing, Cosserat elastic rods (hair/cables), Hill muscles | 18-Core CPU + ARM64 NEON (`1T == 6T == 18T` bit-exact) | `44 B/particle` SoA + `20-24 B/constraint` + `48 B/muscle` | `~810 us/frame` (5,248 particles, 22k constraints, 8 substeps) | `0.72 MiB` vs `18.0 MiB` (**25.1x** leaner) |
| **`AeroVortexField`** | Divergence-free Biot-Savart wakes, Bridson curl turbulence, Mach-343 Friedlander blast shockwaves | 40-Core Metal GPU (TG-tiled) & 18-Core NEON CPU parity | `48 B/vortex` (double-buffered) + `48 B/shockwave` | `0.274 ms` (32,768 queries x 256 vortices on GPU) | `0.38 MiB` (`385.6 KiB`) vs `32.0 MiB` (**85.0x** leaner) |

### 1.1 Master Frontier Physics Selection Decision Tree

Use the following engineering decision tree to choose between Frontier continuum, soft-body, aerodynamic, and sibling fluid/deformation systems before authoring scene setup code:

```mermaid
flowchart TD
    Start["Physical Phenomenon to Simulate"] --> Q1{"What is the primary physical medium?"}

    Q1 -->|"Bulk 3D volume: mud, snow, sand, slurry, shattering chunks"| Q_MPM{"Need persistent world-scale terrain heightfield > 3.2 m?"}
    Q_MPM -->|"Yes: 1.5 cm boot/wheel tracks over 100 m world"| UseClipmap["Use NestedDeformationClipmap (see MultiScaleDeformationManual)"]
    Q_MPM -->|"No: volumetric 3D flow, splatter, chunk separation, 2-way reaction"| UseMPM["Use MpmContinuum (40C Metal GPU MLS-MPM, 48 B/particle)"]

    Q1 -->|"1D/2D thin structures or active biological fibers"| Q_XPBD{"What topology?"}
    Q_XPBD -->|"Woven cloth, cloaks, wet garments, tearable banners"| UseCloth["Use XpbdSoftBodyCloth::addAnisotropicTextileGrid"]
    Q_XPBD -->|"Hair strands, braids, ropes, chains, 200 GPa cables"| UseRod["Use XpbdSoftBodyCloth::addCosseratRod (Darboux bend+twist)"]
    Q_XPBD -->|"Contractile muscles with radial belly bulge"| UseMuscle["Use XpbdSoftBodyCloth::addHillMuscle (Millard 2013)"]

    Q1 -->|"Air wakes, blade vortices, turbulence, blast shockwaves"| Q_AERO{"Need visible smoke/fire density or force-field coupling?"}
    Q_AERO -->|"Visible buoyant smoke/fire plumes on 3D grid"| UseVDB["Use SparseFluidVdb (see FluidsThermoAndSparseVdb)"]
    Q_AERO -->|"Invisible divergence-free wind wakes, Magnus spin, Mach-343 blasts"| UseAero["Use AeroVortexField (GPU TG-tiled + 18C NEON CPU)"]

    Q1 -->|"Large free-surface liquid splashes or open ocean"| Q_FLUID{"Domain scale?"}
    Q_FLUID -->|"Local high-detail liquid with angular momentum"| UseAPIC["Use ApicFlipLiquid (see FluidsThermoAndSparseVdb)"]
    Q_FLUID -->|"Open ocean swells + polyhedral ship buoyancy"| UseOcean["Use OceanSpectrumCoupler (see FluidsThermoAndSparseVdb)"]

    UseAero -->|"Feed per-vertex extAccel (m/s^2)"| UseCloth
    UseAero -->|"Feed per-node extAccel (m/s^2)"| UseRod
    UseMPM -->|"Read MpmColliderFeedbackGpu impulse (N*s)"| RigidBridge["Feed upward reaction impulse into RigidBody / Character Controller"]
```

### 1.2 Choosing an MLS-MPM Constitutive Law

> **Important Live-Disk Terminology Clarification:** Early architectural shorthand sometimes refers to the four MPM laws as "Neo-Hookean / StVK Snow / Drucker-Prager / Von Mises clay-metal". The **exact live implementation** in `Engine/Physics/Frontier/MpmContinuum.h` (`enum MpmConstitutiveModel`, lines 34–39 and `mpmApplyPlasticityAndStress`, lines 665–827) provides **four enum values covering five physical regimes**:
> 1. `MpmModelElastic (0)` — **Fixed-Corotated hyperelastic** ($\boldsymbol{\tau} = 2\mu(\mathbf{F}-\mathbf{R})\mathbf{F}^T + \lambda(J-1)J\mathbf{I}$) plus optional **Kelvin-Voigt viscoelasticity** ($\frac{1}{2}\mu_v(\mathbf{C}+\mathbf{C}^T)$).
> 2. `MpmModelSnowGranular (1)` with `subModeFlags == 0` — **Stomakhin et al. (2013) Snow SVD singular-value clamping** + exponential volumetric hardening.
> 3. `MpmModelSnowGranular (1)` with `(subModeFlags & 1) || (flags & MpmParticleGranularDp)` — **Klár et al. (2016) Drucker-Prager Granular Mud/Sand** in Hencky log-strain space + **Cam-Clay porous volumetric compaction cap**.
> 4. `MpmModelBrittle (2)` — **Fixed-Corotated + von Mises / Rankine yield + irreversible quadratic phase-field damage softening** ($g(D) = (1-D)^2 + 10^{-4}$) preserving compressive contact resistance.
> 5. `MpmModelLiquid (3)` — **Weakly Compressible Tait Equation of State (EOS) liquid/slurry** + Newtonian viscous shear stress + zero-tension cavitation clamp.

```mermaid
flowchart TD
    Start["Select MpmMaterialGpu Constitutive Model"] --> Q1{"Does the material retain shear memory?"}
    Q1 -->|"No: flows freely, zero shear memory, splashes"| Liquid["MpmModelLiquid (3): Tait EOS + Newtonian Viscosity, tracks scalar J in jpOrDamage"]
    Q1 -->|"Yes: solid, granular, or elastoplastic"| Q2{"Does it yield plastically or fracture?"}

    Q2 -->|"No: pure bounce/rebound or viscoelastic soft tissue"| Elastic["MpmModelElastic (0): Fixed-Corotated + optional Kelvin-Voigt viscosityPaS > 0"]
    Q2 -->|"Yes: yields or cracks"| Q3{"Ductile/granular flow OR brittle cracking into shards?"}

    Q3 -->|"Brittle shattering: stone, ice, ceramic, dry mortar"| Brittle["MpmModelBrittle (2): von Mises + Rankine yield + phase-field damage D in [0,1]"]
    Q3 -->|"Plastic compaction / shear flow"| Q4{"Cohesive snowball packing OR frictional sand/mud cone?"}

    Q4 -->|"Packed snow, slush, wet snowballs"| Snow["MpmModelSnowGranular (1), subModeFlags=0: Stomakhin SVD clamp + exp hardening"]
    Q4 -->|"Sand, wet mud, loose soil, boot footprints"| Granular["MpmModelSnowGranular (1), subModeFlags=1 or MpmParticleGranularDp: Drucker-Prager + Cam-Clay cap"]
```

---

## 2. Chapter 1 — `MpmContinuum`: 40-Core GPU MLS-MPM Multi-Material Continuum Solver

### 2.1 Mathematical Foundation: Moving Least Squares MPM (Hu et al., SIGGRAPH 2018)

`MpmContinuum` implements the quadratic B-spline Moving Least Squares Material Point Method (MLS-MPM) on a uniform Cartesian Eulerian background grid of spacing $\Delta x = \text{dxM}$ (`0.05 m` default) and extents $(N_x \Delta x, N_y \Delta x, N_z \Delta x)$ (`64 x 64 x 64` = `3.2 m` cube default). Every particle $p$ carries mass $m_p = \rho_0 V_p^0$, position $\mathbf{x}_p$, velocity $\mathbf{v}_p$, deformation gradient $\mathbf{F}_p \in \mathbb{R}^{3\times 3}$, affine velocity gradient $\mathbf{C}_p \in \mathbb{R}^{3\times 3}$, and scalar history variable `jpOrDamage`.

#### Quadratic B-Spline Interpolation Kernel

For a particle at normalized grid coordinates $\mathbf{x}_{\text{grid}} = (\mathbf{x}_p - \mathbf{x}_{\text{origin}}) / \Delta x$, the lower corner of the $3 \times 3 \times 3$ stencil is:

$$\mathbf{b} = \mathrm{clamp}\!\left(\lfloor \mathbf{x}_{\text{grid}} - \tfrac{1}{2}\mathbf{1} \rfloor,\; \mathbf{0},\; \mathbf{N} - 3\mathbf{1}\right), \qquad \mathbf{f} = \mathbf{x}_{\text{grid}} - \mathbf{b} \in [0.5, 1.5]^3$$

Along each axis $a \in \{x, y, z\}$, the three quadratic B-spline weights satisfy $\sum_{k=0}^2 w_k(f_a) = 1$ and possess exact quadratic inertia tensor $\mathbf{D}_p = \frac{1}{4}\Delta x^2 \mathbf{I}$:

$$w_0(f) = \frac{1}{2}(1.5 - f)^2, \qquad w_1(f) = \frac{3}{4} - (f - 1)^2, \qquad w_2(f) = \frac{1}{2}(f - 0.5)^2$$

The trilinear node weight is $w_{ip} = w_{dx}(f_x)\,w_{dy}(f_y)\,w_{dz}(f_z)$, with physical offset $\Delta \mathbf{x}_{ip} = (\mathbf{i} - \mathbf{x}_{\text{grid}})\Delta x = ((\text{offset} - \mathbf{f})\Delta x)$.

#### Fused Stress + APIC Momentum Scatter (P2G)

Using $\mathbf{D}_p^{-1} = \frac{4}{\Delta x^2}\mathbf{I}$, MLS-MPM eliminates explicit B-spline gradient evaluations by fusing the internal stress divergence force directly with the APIC affine velocity matrix $\mathbf{C}_p$ into a single $3\times 3$ matrix $\mathbf{Q}_p$ (`MpmContinuum.metal` lines 72–76):

$$\mathbf{Q}_p = \left(-\Delta t\, V_p^0\, \frac{4}{\Delta x^2}\, g_{\text{gain}}\right)\boldsymbol{\tau}_p + m_p \mathbf{C}_p$$

where $\boldsymbol{\tau}_p = \mathbf{P}\mathbf{F}^T = J\boldsymbol{\sigma}$ is the Kirchhoff stress tensor and $g_{\text{gain}} = \text{stylizeSplashGain}$ when `constitutiveModel == MpmModelLiquid` (else `1.0`). Each of the 27 grid nodes receives:

$$m_i \mathrel{+}= w_{ip}\, m_p, \qquad (m\mathbf{v})_i \mathrel{+}= w_{ip}\left(m_p\mathbf{v}_p + \mathbf{Q}_p \Delta \mathbf{x}_{ip}\right)$$

#### Associative Fixed-Point `int32` Grid Atomics & Zero Double-Buffering

Standard FP32 atomic float-add loops (`atomic_compare_exchange_weak`) suffer severe contention and order-dependent floating-point non-associativity across 40 GPU cores. `MpmContinuum` eliminates both problems using **scale-invariant `int32` fixed-point atomics** (`makeMpmGridParams`, `MpmContinuum.hpp` lines 220–227):

$$V_p^0 = \frac{\Delta x^3}{\text{particlesPerCellRef}}, \qquad m_{\text{ref}} = \max\!\left(10^{-7},\; \rho_{\text{ref}} V_p^0\right)$$

$$S_m = \frac{65536}{m_{\text{ref}}}, \qquad S_p = \frac{4096}{m_{\text{ref}}}$$

Every reference particle contributes `65,536` mass quanta and `4,096` momentum quanta per $\text{m/s}$, clamped to $\pm 2.0\times 10^9$ before `atomic_fetch_add_explicit(..., memory_order_relaxed)`. Because integer addition is strictly commutative and associative, P2G accumulation is **100% thread-schedule invariant** (up to integer quantization of $\sim 1.5\times 10^{-5} m_{\text{ref}}$).

In Pass 2 (`mpmGridUpdate`), each active node converts `int4(m_q, px_q, py_q, pz_q)` to `float4(vx, vy, vz, mass)` and overwrites the **same 16-byte buffer slot in place** via `as_type<int4>(float4(vel, mass))` (`MpmContinuum.metal` line 253), cutting Eulerian grid VRAM in half (`4.00 MiB` instead of `8.00 MiB` for `64^3`).

---

### 2.2 Exact Signed 3x3 SVD (`mpmSvd3x3`)

All solid, snow, granular, and brittle models require an exact signed Singular Value Decomposition $\mathbf{F} = \mathbf{U}\,\mathrm{diag}(\sigma_0, \sigma_1, \sigma_2)\,\mathbf{V}^T$ with $\det(\mathbf{U}) = \det(\mathbf{V}) = +1$ (so inversion $\det(\mathbf{F}) < 0$ is captured exclusively in the sign of $\sigma_2$). `detail::mpmSvd3x3` (`MpmContinuum.h` lines 582–659) is bit-identical on CPU and Metal GPU:

1. **Symmetric Gram Matrix Formation:** Compute $\mathbf{A} = \mathbf{F}^T\mathbf{F}$ (6 unique upper-triangular entries $a_{00}, a_{11}, a_{22}, a_{01}, a_{02}, a_{12}$).
2. **6 Cyclic Jacobi Sweeps:** Initialize $\mathbf{V} = \mathbf{I}$ and execute 6 sweeps over the 3 pairs $(0,1)$, $(0,2)$, $(1,2)$ via `jacobiStep3`, using the numerically stable Rutishauser formula $\tau = (a_{qq} - a_{pp})/(2 a_{pq})$, $t = \mathrm{sgn}(\tau)/(|\tau| + \sqrt{1+\tau^2})$, $c = (1+t^2)^{-1/2}$, $s = tc$ with zero-skip threshold $|a_{pq}| \le 10^{-12}$.
3. **Descending Norm Column Sort Preserving $\det(\mathbf{V}) = +1$:** Form $\mathbf{B} = \mathbf{F}\mathbf{V}$ and sort columns by $\|\mathbf{b}_0\|^2 \ge \|\mathbf{b}_1\|^2 \ge \|\mathbf{b}_2\|^2$. Every column swap negates one swapped column in both $\mathbf{B}$ and $\mathbf{V}$ so the permutation remains a proper rotation in $SO(3)$.
4. **Givens QR Factorization on $\mathbf{B} = \mathbf{U}\,\mathrm{diag}(\boldsymbol{\sigma})$:** Three `qrGivensRows` rotations zero $r_{10}, r_{20}, r_{21}$, accumulating proper orthogonal rotations into $\mathbf{U}$. Finally, any negative $\sigma_0$ or $\sigma_1$ flips the sign of $(\sigma_k, \sigma_2)$ and columns $(\mathbf{u}_k, \mathbf{u}_2)$ together, maintaining $\det(\mathbf{U}) = +1$ and isolating any element inversion into $\sigma_2 < 0$.

Verified in `FrontierPhysicsTest.mm` (`testMpmContinuum` step 2a): reconstruction error $\|\mathbf{U}\,\mathrm{diag}(\boldsymbol{\sigma})\,\mathbf{V}^T - \mathbf{F}\|_F < 10^{-4}$ and $|\det(\mathbf{U})-1|, |\det(\mathbf{V})-1| < 10^{-4}$ across well-conditioned shear, near-singular, and inverted ($\det(\mathbf{F}) < 0$) matrices.

---

### 2.3 Unified 4-Law Constitutive Models (`mpmApplyPlasticityAndStress`)

All four constitutive models run concurrently on the same grid within a single `mpmP2G` dispatch, indexed per particle by `p.materialId` (`0..materialCount-1`).

#### Model 0 — `MpmModelElastic`: Fixed-Corotated Hyperelasticity + Optional Kelvin-Voigt Damping

With Lamé constants $\mu = \frac{E}{2(1+\nu)}$, $\lambda = \frac{E\nu}{(1+\nu)(1-2\nu)}$, polar rotation $\mathbf{R} = \mathbf{U}\mathbf{V}^T$, and clamped volume ratio $J = \mathrm{clamp}(\sigma_0\sigma_1\sigma_2,\; 0.1,\; 6.0)$ (`MpmContinuum.h` lines 779–785, 821–824):

$$\boldsymbol{\tau}_{\text{elastic}} = 2\mu(\mathbf{F} - \mathbf{R})\mathbf{F}^T + \lambda(J - 1)J\,\mathbf{I}$$

If `mat.viscosityPaS > 0.f`, symmetric Kelvin-Voigt rate damping is added for soft tissue, rubber, or damped gels:

$$\boldsymbol{\tau} = \boldsymbol{\tau}_{\text{elastic}} + \frac{1}{2}\mu_v\left(\mathbf{C} + \mathbf{C}^T\right)$$

#### Model 1a — `MpmModelSnowGranular` (`subModeFlags & 1 == 0`): Stomakhin et al. (2013) Snow Plasticity

Snow yields when principal stretches exceed critical compression $\theta_c$ (`critCompression`, default `0.025`) or critical stretch $\theta_s$ (`critStretch`, default `0.0075`) (`MpmContinuum.h` lines 713–730):

$$\sigma_k^{\text{new}} = \mathrm{clamp}\!\left(\max(0.05, \sigma_k),\; \max(0.1, 1 - \theta_c),\; 1 + \theta_s\right)$$

$$J_p^{\text{next}} = \mathrm{clamp}\!\left(J_p^{\text{prev}} \frac{\sigma_0^{\text{old}}\sigma_1^{\text{old}}\sigma_2^{\text{old}}}{\max(10^{-6},\, \sigma_0^{\text{new}}\sigma_1^{\text{new}}\sigma_2^{\text{new}})},\; 0.15,\; 12.0\right)$$

$$\mathbf{F} \leftarrow \mathbf{U}\,\mathrm{diag}(\boldsymbol{\sigma}^{\text{new}})\,\mathbf{V}^T, \qquad h = \mathrm{clamp}\!\left(e^{\xi(1 - J_p^{\text{next}})},\; 0.15,\; 8.0\right)$$

where $\xi = \text{hardeningOrFriction}$ (`10.0` default). Both $\mu$ and $\lambda$ are scaled by $h$ before evaluating the Fixed-Corotated stress tensor, causing compressed snow ($J_p < 1$) to pack harder into dense snowballs while stretched snow ($J_p > 1$) softens and fractures into powdery clumps.

#### Model 1b — `MpmModelSnowGranular` (`(subModeFlags & 1) || (flags & MpmParticleGranularDp)`): Klár et al. (2016) Drucker-Prager Granular Mud/Sand + Cam-Clay Cap

Granular media operate in Hencky logarithmic principal strain space $\boldsymbol{\epsilon} = \ln(\mathrm{clamp}(\boldsymbol{\sigma}, 0.05, 4.0))$ (`MpmContinuum.h` lines 731–774):

1. **Wetness-Modulated Cohesion & Friction Angle:**
   - Friction cone slope from friction angle $\phi \in [1^\circ, 70^\circ]$ (`druckerPragerAlpha`, `MpmContinuum.hpp` lines 115–119):
     $$\alpha_{\text{DP,dry}} = \sqrt{\frac{2}{3}}\,\frac{2\sin\phi}{\max(0.5,\; 3 - \sin\phi)}$$
   - Pore water saturation $w \in [0, 1]$ (`mat.wetness01`) increases capillary cohesion while lubricating intergranular friction:
     $$c_{\text{coh}} = c_0(1 + 0.6\,w), \qquad \alpha_{\text{DP}} = \alpha_{\text{DP,dry}}(1 - 0.55\,w)$$
2. **Three-Region Return Mapping:**
   - **Region I (Tensile Separation, $\mathrm{tr}(\boldsymbol{\epsilon}) > c_{\text{coh}}$):** Project onto the cone apex $\boldsymbol{\epsilon}^{\text{new}} = \frac{1}{3}c_{\text{coh}}(1, 1, 1)^T$, allowing dry sand to separate freely and wet mud to hold modest capillary clumping.
   - **Region II (Drucker-Prager Shear Yield Cone, $\mathrm{tr}(\boldsymbol{\epsilon}) \le c_{\text{coh}}$):** Decompose $\boldsymbol{\epsilon} = \bar{\epsilon}\mathbf{1} + \hat{\boldsymbol{\epsilon}}$ where $\bar{\epsilon} = \frac{1}{3}\mathrm{tr}(\boldsymbol{\epsilon})$. Compute plastic multiplier:
     $$\delta\gamma = \|\hat{\boldsymbol{\epsilon}}\|_2 + \frac{3\lambda + 2\mu}{\max(1,\; 2\mu)}\,\alpha_{\text{DP}}\left(\mathrm{tr}(\boldsymbol{\epsilon}) - c_{\text{coh}}\right)$$
     If $\delta\gamma > 0$ and $\|\hat{\boldsymbol{\epsilon}}\|_2 > 10^{-8}$, shrink the deviatoric strain back onto the cone: $\hat{\boldsymbol{\epsilon}} \leftarrow \max(0, 1 - \delta\gamma / \|\hat{\boldsymbol{\epsilon}}\|_2)\,\hat{\boldsymbol{\epsilon}}$.
   - **Region III (Cam-Clay Porous Volumetric Compaction Cap):** When `mat.critCompression > 1e-4f` (automatically enabled for wet mud with `wetness01 > 0.05f` by `makeMpmMaterialFromTraits`), if $\bar{\epsilon} < -\frac{1}{3}\theta_c$, collapse pore volume permanently:
     $$J_p^{\text{next}} = \mathrm{clamp}\!\left(J_p^{\text{prev}}\, e^{3(\bar{\epsilon} - \bar{\epsilon}_{\min})},\; 0.25,\; 4.0\right), \qquad \bar{\epsilon} \leftarrow \bar{\epsilon}_{\min}$$
3. **Hencky Kirchhoff Stress:** Reconstruct $\mathbf{F} = \mathbf{U}\,\mathrm{diag}(e^{\boldsymbol{\epsilon}^{\text{new}}})\,\mathbf{V}^T$ and return:
   $$\boldsymbol{\tau} = \mathbf{U}\,\mathrm{diag}\!\left(2\mu\boldsymbol{\epsilon}^{\text{new}} + \lambda\,\mathrm{tr}(\boldsymbol{\epsilon}^{\text{new}})\mathbf{1}\right)\mathbf{U}^T$$

#### Model 2 — `MpmModelBrittle`: von Mises / Rankine Yield + Phase-Field Damage Softening

After evaluating Fixed-Corotated $\boldsymbol{\tau}$ (`MpmContinuum.h` lines 788–818):

1. **Split Mean & Deviatoric Stress:** $\bar{\sigma} = \frac{1}{3}\mathrm{tr}(\boldsymbol{\tau})$, $\mathbf{s} = \boldsymbol{\tau} - \bar{\sigma}\mathbf{I}$.
2. **Combined von Mises / Rankine Equivalent Stress:**
   $$\sigma_{\text{vM}} = \sqrt{\tfrac{3}{2}\,\|\mathbf{s}\|_F^2}, \qquad \sigma_{\text{eq}} = \max\!\left(\sigma_{\text{vM}},\; 1.4\max(0, \bar{\sigma})\right)$$
   The `1.4x` tensile multiplier ensures brittle materials (concrete, glass, ceramic, ice) crack far more easily in tension than in compression.
3. **Irreversible Damage Evolution ($D \in [0, 1]$ stored in `jpOrDamage`):**
   If $\sigma_{\text{eq}} > \sigma_y$:
   $$D \leftarrow \mathrm{clamp}\!\left(D + \frac{\sigma_{\text{eq}} - \sigma_y}{\sigma_y}\, r_{\text{soft}}\, g_{\text{frac}}\,\max(0.05,\; 120\Delta t),\; D,\; 1.0\right)$$
   where $r_{\text{soft}} = \max(0.1, \text{cohesionOrSoftening})$ and $g_{\text{frac}} = \text{stylizeFractureGain}$.
4. **Quadratic Phase-Field Degradation with Compression Preservation:**
   For $D > 10^{-4}$, compute $g(D) = (1 - D)^2 + 10^{-4}$ and degrade shear and tensile mean stress while keeping compressive pressure ($\bar{\sigma} < 0$) intact so fractured shards still collide rather than collapsing through one another:
   $$\boldsymbol{\tau} \leftarrow g(D)\,\mathbf{s} + \begin{cases} \bar{\sigma}\,\mathbf{I} & \bar{\sigma} < 0 \\ g(D)\,\bar{\sigma}\,\mathbf{I} & \bar{\sigma} \ge 0 \end{cases}$$
   Simultaneously relax stored elastic distortion toward pure rotation $\mathbf{R}$ so broken chunks separate cleanly without snapping back:
   $$\mathbf{F} \leftarrow (1 - \alpha_{\text{rel}})\mathbf{F} + \alpha_{\text{rel}}\mathbf{R}, \qquad \alpha_{\text{rel}} = \mathrm{clamp}(0.35\,D,\; 0,\; 0.85)$$

> **Persistence Rule in `mpmP2G`:** Because `MpmModelSnowGranular` and `MpmModelBrittle` mutate $\mathbf{F}$ and `jpOrDamage` during P2G, `mpmP2G` (`MpmContinuum.metal` lines 62–70) immediately repacks `pStream0/1/2` for those two models before G2P reads them.

#### Model 3 — `MpmModelLiquid`: Weakly Compressible Tait EOS + Newtonian Viscosity

Liquid particles carry **zero shear memory** (`F = I` reset every G2P step) and store their scalar volume ratio $J \in [0.45, 2.2]$ directly in `jpOrDamage`, advected via $J_{n+1} = \mathrm{clamp}(J_n(1 + \Delta t\,\mathrm{tr}(\mathbf{C}_{n+1})),\; 0.45,\; 2.2)$ (`MpmContinuum.metal` lines 313–317). In `mpmApplyPlasticityAndStress` (`MpmContinuum.h` lines 675–697):

$$p = \max\!\left(0,\; \frac{K}{\gamma}\left(J^{-\gamma} - 1\right)\right), \qquad \boldsymbol{\tau} = \mu_v\left(\mathbf{C} + \mathbf{C}^T\right) - p\,\mathbf{I}$$

where $K = \max(100, \text{critCompression})$ (`25,000 Pa` default) and $\gamma = \mathrm{clamp}(\text{critStretch}, 1, 7)$ (`7.0` default, using an exact multiply chain `invJ4 * invJ2 * invJ` when $\gamma \ge 6.5$ to avoid `exp/log`). Clamping $p \ge 0$ enforces free-surface cavitation so liquid columns separate cleanly into droplets without artificial tensile clumping.

#### MLS-MPM Constitutive Lifecycle State Diagram

```mermaid
stateDiagram-v2
    [*] --> UnpackedRegister : "mpmP2G unpacks 48 B SoA (stream0, stream1, stream2)"

    state "Model 0: Fixed-Corotated Elastic" as ElasticState {
        [*] --> ElasticStress : "tau = 2*mu*(F-R)*F^T + lambda*(J-1)*J*I"
        ElasticStress --> ViscoElastic : "viscosityPaS > 0: add 0.5*mu_v*(C + C^T)"
    }

    state "Model 1: Snow / Drucker-Prager" as PlasticState {
        [*] --> SvdEval : "mpmSvd3x3(F) -> U, sigma, V"
        SvdEval --> SnowElastic : "subMode=0 and sigma in [1-theta_c, 1+theta_s]"
        SvdEval --> SnowYield : "subMode=0 and sigma clamped -> update Jp & exp hardening"
        SvdEval --> DpTensile : "subMode=1 and tr(eps) > cohCap -> apex projection"
        SvdEval --> DpCone : "subMode=1 and deltaGamma > 0 -> shrink dev strain"
        DpCone --> CamClayCap : "meanEps < -theta_c/3 -> permanent pore collapse Jp"
        SnowYield --> RepackP2G : "Persist modified F and Jp"
        DpTensile --> RepackP2G
        DpCone --> RepackP2G
        CamClayCap --> RepackP2G
    }

    state "Model 2: Brittle Solid" as BrittleState {
        [*] --> IntactBrittle : "D == 0, Fixed-Corotated stress"
        IntactBrittle --> YieldingDamage : "max(sigma_vM, 1.4*max(0, mean)) > yieldStressPa"
        YieldingDamage --> SofteningShard : "D grows in (0,1); g(D)=(1-D)^2+1e-4 degrades shear+tension"
        SofteningShard --> SeparatedShard : "F relaxes toward R (0.35*D); compression intact"
        SeparatedShard --> RepackBrittle : "Persist relaxed F and irreversible D"
    }

    state "Model 3: Tait EOS Liquid" as LiquidState {
        [*] --> CavitatedFreeSurface : "J >= 1 -> p = 0 (no tensile clumping)"
        [*] --> CompressedFluid : "J < 1 -> p = (K/gamma)*(J^-gamma - 1)"
        CavitatedFreeSurface --> ViscousTau : "tau = mu_v*(C + C^T) - p*I"
        CompressedFluid --> ViscousTau
    }

    UnpackedRegister --> ElasticState : "model == 0"
    UnpackedRegister --> PlasticState : "model == 1"
    UnpackedRegister --> BrittleState : "model == 2"
    UnpackedRegister --> LiquidState : "model == 3"

    ElasticState --> ScatterP2G : "Q = -dt*V0*(4/dx^2)*tau*gain + m*C"
    PlasticState --> ScatterP2G
    BrittleState --> ScatterP2G
    LiquidState --> ScatterP2G
    ScatterP2G --> GridUpdate : "3x3x3 int32 fixed-point atomics"
    GridUpdate --> GatherG2P : "In-place vel + 2-way collider + walls"
    GatherG2P --> [*] : "Advance pos, F=(I+dt*C)*F or J, repack 48 B"
```

---

### 2.4 Multi-Pass GPU Pipeline & Buffer Binding ABI

Each MLS-MPM substep executes **4 compute dispatches** inside one Metal command buffer (`MpmContinuum.metal` lines 29–329):

```mermaid
flowchart LR
    P0["Pass 0: mpmClearGrid\n1D max(N_nodes, N_col), TG 256\nZero int4 grid; zero feedback if stepIndex==0"]
    P1["Pass 1: mpmP2G\n1D particleCount, TG 256\nUnpack 48B -> SVD/Stress -> 3x3x3 int32 atomics"]
    P2["Pass 2: mpmGridUpdate\n3D dimX*Y*Z, TG 8x8x4\nint4->float4 in-place + Gravity + 2-Way Colliders + Walls"]
    P3["Pass 3: mpmG2P\n1D particleCount, TG 256\nGather B-spline vel & C -> Advect pos, F/J -> Repack 48B"]

    P0 -->|"buffer(0) int4 grid\nbuffer(1) feedback"| P1
    P1 -->|"buffer(3) gridAtomic"| P2
    P2 -->|"buffer(0) gridRaw -> float4(vel,mass)\nbuffer(2) feedbackAtomic (micro-N*s)"| P3
    P3 -->|"buffer(0..2) pStream0/1/2 (48 B/p)"| NextSub["Next Substep (stepIndex+1) or Host Readback"]
```

#### Complete Metal Kernel Binding Table (`MpmContinuum.metal`)

| Kernel | Dispatch Grid | Threadgroup | `[[buffer(0)]]` | `[[buffer(1)]]` | `[[buffer(2)]]` | `[[buffer(3)]]` | `[[buffer(4)]]` | `[[buffer(5)]]` |
|---|---|---|---|---|---|---|---|---|
| `mpmClearGrid` | `max(dimX*dimY*dimZ, colliderCount)` | `(256, 1, 1)` | `device int4* grid` | `device MpmColliderFeedbackGpu* feedback` | `constant MpmGridParams& g` | — | — | — |
| `mpmP2G` | `particleCount` | `(256, 1, 1)` | `device uint4* pStream0` | `device uint4* pStream1` | `device uint4* pStream2` | `device atomic_int* gridAtomic` | `const device MpmMaterialGpu* materials` | `constant MpmGridParams& g` |
| `mpmGridUpdate` | `(dimX, dimY, dimZ)` | `(8, 8, 4)` | `device int4* gridRaw` | `const device MpmColliderGpu* colliders` | `device atomic_int* feedbackAtomic` | `constant MpmGridParams& g` | — | — |
| `mpmG2P` | `particleCount` | `(256, 1, 1)` | `device uint4* pStream0` | `device uint4* pStream1` | `device uint4* pStream2` | `const device float4* gridVel` | `const device MpmMaterialGpu* materials` | `constant MpmGridParams& g` |

> **Substep Batch Feedback Accumulation Rule:** Pass `g.stepIndex = 0u` on the first substep of a frame and `stepIndex = 1, 2, ..., substepsPerFrame - 1` on subsequent substeps (`MpmContinuum.metal` line 34). `mpmClearGrid` zeros `feedback` **only** when `g.stepIndex == 0u`, so all 4 substeps accumulate total Newton's-3rd-law reaction impulse into `MpmColliderFeedbackGpu` in a single readback!

---

### 2.5 Exact Byte-Offset Data Layouts

#### 48-Byte Ultra-Lean Packed SoA Particle Layout (`3 x uint4` = 384 bits)

Rather than storing unpacked `MpmParticleUnpacked` (`120+ B`) or Unreal-style `192 B` particles, `MpmContinuum` packs every particle into **three 128-bit coalesced `uint4` streams** (`48.0 B/particle`), preserving FP16-equivalent accuracy on tiny elastic strains by encoding $\Delta\mathbf{F} = \mathbf{F} - \mathbf{I}$ in custom shared-exponent **11E6** (`3 x 11-bit` signed mantissas + `6-bit` exponent in $[-31, +31]$) and $\mathbf{C}$ in signed **RGB9E5** (`3 x 9-bit` signed mantissas + `5-bit` exponent in $[-15, +15]$):

```text
MpmParticleBatch — 3 Coalesced uint4 SoA Streams (EXACTLY 48 Bytes / Particle)
========================================================================================================
STREAM 0 (16 Bytes, 128-bit aligned uint4):
  Word .x [Byte 00..03]:  bits [00..23] posX_u24 (unorm24 in [originX, originX+extentX], 0.19 um @ 3.2m)
                          bits [24..31] matId8   (material table index 0..255)
  Word .y [Byte 04..07]:  bits [00..23] posY_u24 (unorm24 in [originY, originY+extentY])
                          bits [24..26] flags3   (bit0=Active, bit1=GranularDp, bit2=Sticky)
                          bits [27..31] e2[4:0]  (low 5 bits of dF row-2 6-bit shared exponent)
  Word .z [Byte 08..11]:  bits [00..23] posZ_u24 (unorm24 in [originZ, originZ+extentZ])
                          bits [24..31] jpH[7:0] (low byte of IEEE-754 FP16 jpOrDamage)
  Word .w [Byte 12..15]:  bits [00..23] velX_f24 (IEEE-754 FP32 top 24 bits, round-to-nearest)
                          bits [24..31] jpH[15:8](high byte of IEEE-754 FP16 jpOrDamage)

STREAM 1 (16 Bytes, 128-bit aligned uint4):
  Word .x [Byte 16..19]:  bits [00..23] velY_f24 (IEEE-754 FP32 top 24 bits)
                          bits [24..29] e0[5:0]  (dF row-0 6-bit shared exponent, bias +32)
                          bit  [30]     r0Hi     (bit 10 of dF row-0 component z, 11-bit signed)
                          bit  [31]     r2Hi     (bit 10 of dF row-2 component z, 11-bit signed)
  Word .y [Byte 20..23]:  bits [00..23] velZ_f24 (IEEE-754 FP32 top 24 bits)
                          bits [24..29] e1[5:0]  (dF row-1 6-bit shared exponent, bias +32)
                          bit  [30]     r1Hi     (bit 10 of dF row-1 component z, 11-bit signed)
                          bit  [31]     e2[5]    (bit 5 MSB of dF row-2 6-bit shared exponent)
  Word .z [Byte 24..27]:  bits [00..10] dF0.x (u11, +1024 bias) | [11..21] dF0.y | [22..31] dF0.z[9:0]
  Word .w [Byte 28..31]:  bits [00..10] dF1.x (u11, +1024 bias) | [11..21] dF1.y | [22..31] dF1.z[9:0]

STREAM 2 (16 Bytes, 128-bit aligned uint4):
  Word .x [Byte 32..35]:  bits [00..10] dF2.x (u11, +1024 bias) | [11..21] dF2.y | [22..31] dF2.z[9:0]
  Word .y [Byte 36..39]:  C row-0 RGB9E5: [0..8] C0.x (+256) | [9..17] C0.y | [18..26] C0.z | [27..31] e5
  Word .z [Byte 40..43]:  C row-1 RGB9E5: [0..8] C1.x (+256) | [9..17] C1.y | [18..26] C1.z | [27..31] e5
  Word .w [Byte 44..47]:  C row-2 RGB9E5: [0..8] C2.x (+256) | [9..17] C2.y | [18..26] C2.z | [27..31] e5
========================================================================================================
```

#### ABI Struct Byte Offsets (`MpmMaterialGpu`, `MpmColliderGpu`, `MpmColliderFeedbackGpu`, `MpmGridParams`)

```text
MpmMaterialGpu (64 Bytes, static_assert == 64)
+00: densityKgM3        +04: lameMuPa            +08: lameLambdaPa        +12: yieldStressPa
+16: viscosityPaS       +20: critCompression     +24: critStretch         +28: hardeningOrFriction
+32: cohesionOrSoftening+36: wetness01           +40: frictionCoeff       +44: restitution
+48: constitutiveModel  +52: subModeFlags        +56: damageThresholdStr* +60: pad0
  (*Note: damageThresholdStrain is stored in ABI at +56 but not currently read in mpmApplyPlasticityAndStress)

MpmColliderGpu (64 Bytes, static_assert == 64)
+00..+15: p0AndRadiusM  (float4: xyz = sphere center or capsule start [m], w = radius [m])
+16..+31: p1AndType     (float4: xyz = capsule end or unit plane normal, w = as_type<float>(MpmColliderType))
+32..+47: velAndFric    (float4: xyz = linear velocity [m/s], w = Coulomb friction coeff)
+48..+63: extra         (float4: x = restitution, y = planeOffsetD, z = active [>0], w = sticky [>0.5])

MpmColliderFeedbackGpu (16 Bytes, static_assert == 16)
+00: impulseMicroNsX    +04: impulseMicroNsY     +08: impulseMicroNsZ     +12: contactNodeCount (int32 atomics)

MpmGridParams (128 Bytes, static_assert == 128)
+00: dimX               +04: dimY                +08: dimZ                +12: particleCount
+16: colliderCount      +20: materialCount       +24: boundaryMargin      +28: stepIndex
+32: originX            +36: originY             +40: originZ             +44: dxM
+48: invDxM             +52: extentX             +56: extentY             +60: extentZ
+64: invExtentX         +68: invExtentY          +72: invExtentZ          +76: dtS
+80: gravityX           +84: gravityY            +88: gravityZ            +92: particleVol0
+96: massFixedScale     +100: invMassFixedScale  +104: momFixedScale      +108: invMomFixedScale
+112: boundaryFriction  +116: velocityDamping    +120: stylizeSplashGain  +124: stylizeFractureGain
```

---

### 2.6 Two-Way Rigid / Character Collider Coupling & Domain Walls

In `mpmGridUpdate` (`MpmContinuum.metal` lines 177–250), every active Eulerian grid node evaluates all active colliders (`MpmColliderSphere=0`, `MpmColliderCapsule=1`, `MpmColliderPlane=2`) at physical node position $\mathbf{x}_i$:

- When signed distance $\phi \le 0$ with outward normal $\hat{\mathbf{n}}$ and relative velocity $\mathbf{v}_{\text{rel}} = \mathbf{v}_i - \mathbf{v}_{\text{col}}$, $v_n = \mathbf{v}_{\text{rel}} \cdot \hat{\mathbf{n}}$:
  - **Sticky (`extra.w > 0.5`):** $\Delta\mathbf{v} = -\mathbf{v}_{\text{rel}}$ (no-slip adhesion, e.g., mud clinging to boots).
  - **Frictional Slip ($v_n < 0$):** Normal bounce $\Delta\mathbf{v}_n = -(1+e)v_n\hat{\mathbf{n}}$ (`e = clamp(extra.x, 0, 0.95)`) plus Coulomb tangential friction capped at $\mu_c |(1+e)v_n|$.
  - **Footprint Depenetration Push:** Computes $p_{\text{push}} = \min(-\phi \cdot 0.25/\Delta t,\; 2.5\text{ m/s})$; if $v_n < p_{\text{push}}$, adds $0.15(p_{\text{push}} - \max(v_n, 0))\hat{\mathbf{n}}$ to carve sharp 3D craters and boot prints cleanly out of wet mud or snow.
- **Newton's 3rd Law Reaction Impulse:** Whenever $\|\Delta\mathbf{v}\|^2 > 0$, the node accumulates $\mathbf{J}_{\text{react}} = -m_i \Delta\mathbf{v} \times 10^6\text{ }\mu\text{N}\cdot\text{s}$ (clamped to $\pm 10^8$ per node) into `feedbackAtomic[4*cIdx + 0..2]` and increments `contactNodeCount`. On CPU, `reactionImpulseNs(fb)` converts the integer micro-Newton-seconds back to exact `N*s`.
- **Boundary Walls:** All six domain faces within `boundaryMargin` cells enforce zero inward normal velocity plus Coulomb wall/floor friction `boundaryFriction` (`0.35` default).

---

### 2.7 `mpm_continuum_config.json` Strict Schema & `MaterialTraits` CFL Adapter

Loaded via `MpmContinuumConfig::loadDefaultConfig(registry)` (`Engine/Config/Physics/Frontier/mpm_continuum_config.json`, `schema_version = 1`):

| JSON Key | C++ Field | Default | Valid Range | Physical Role & Wiring Notes |
|---|---|---|---|---|
| `grid_dim_x/y/z` | `gridDimX/Y/Z` | `64, 64, 64` | `[8, 256]` | 3D Eulerian grid resolution (`64^3` = `4.00 MiB` in-place) |
| `grid_dx_m` | `gridDxM` | `0.05` | `[0.005, 2.0]` | Cell spacing $\Delta x$ in meters (`64 * 0.05 = 3.2 m` box) |
| `substep_dt_s` | `substepDtS` | `0.001` | `[1e-5, 0.02]` | Explicit MLS-MPM substep $\Delta t$ (seconds) |
| `substeps_per_frame` | `substepsPerFrame` | `4` | `[1, 32]` | Substeps per render/physics frame |
| `max_particles` | `maxParticles` | `65536` | `[64, 2097152]` | Particle capacity (`65536 * 48 B = 3.00 MiB`) |
| `max_colliders` | `maxColliders` | `32` | `[1, 256]` | Two-way SDF collider table capacity |
| `max_materials` | `maxMaterials` | `64` | `[1, 256]` | Simultaneous multi-material slot capacity |
| `gravity_mps2` | `gravityMps2` | `-9.80665` | `[-50, 50]` | World Z gravitational acceleration ($\text{m/s}^2$) |
| `boundary_margin_cells` | `boundaryMarginCells` | `2` | `[1, 8]` | Clamped boundary wall padding cells (must be $\ge 2$ for 3-wide B-spline) |
| `boundary_friction` | `boundaryFriction` | `0.35` | `[0.0, 2.0]` | Floor and side-wall Coulomb friction coefficient |
| `reference_density_kg_m3` | `referenceDensityKgM3` | `1000.0` | `[50, 20000]` | Reference $\rho_{\text{ref}}$ for fixed-point grid scaling |
| `particles_per_cell_ref` | `particlesPerCellRef` | `8.0` | `[1.0, 64.0]` | Rest particle volume divisor $V_p^0 = \Delta x^3 / n_{\text{ppc}}$ |
| `pic_flip_blend` | `picFlipBlend` | `0.0` | `[0.0, 1.0]` | **Audit Warning:** Parsed into config, **not wired** to `MpmGridParams` or `.metal` (solver is pure MLS-MPM/APIC) |
| `velocity_damping` | `velocityDamping` | `0.9995` | `[0.9, 1.0]` | Per-substep multiplicative grid velocity damping |
| `snow_critical_compression` | `snowCriticalCompression` | `0.025` | `[0.001, 0.5]` | Snow $\theta_c$ and wet Drucker-Prager Cam-Clay cap base |
| `snow_critical_stretch` | `snowCriticalStretch` | `0.0075` | `[0.0005, 0.5]` | Snow $\theta_s$ tensile fracture stretch limit |
| `snow_hardening` | `snowHardening` | `10.0` | `[0.0, 30.0]` | Exponential hardening exponent $\xi$ |
| `granular_friction_deg` | `granularFrictionDeg` | `32.0` | `[1.0, 65.0]` | Sand/mud internal friction angle $\phi$ (degrees) |
| `granular_cohesion_strain` | `granularCohesionStrain` | `0.004` | `[0.0, 0.1]` | Baseline Drucker-Prager tensile cohesion cap $c_0$ |
| `brittle_softening_rate` | `brittleSofteningRate` | `2.5` | `[0.05, 50.0]` | Damage growth rate $r_{\text{soft}}$ above yield stress |
| `liquid_bulk_modulus_pa` | `liquidBulkModulusPa` | `25000.0` | `[500, 2.5e9]` | Tait EOS bulk modulus $K$ (Pa), auto-capped at $0.45\,E_{\text{CFL}}$ |
| `liquid_tait_gamma` | `liquidTaitGamma` | `7.0` | `[1.0, 7.0]` | Tait EOS stiffness exponent $\gamma$ |
| `liquid_viscosity_pa_s` | `liquidViscosityPaS` | `0.08` | `[0.0, 100.0]` | Dynamic liquid/slurry viscosity $\mu_v$ ($\text{Pa}\cdot\text{s}$) |
| `stylize_splash_gain` | `stylizeSplashGain` | `1.0` | `[0.1, 5.0]` | Artistic multiplier on liquid stress transfer (`1.0` = physical) |
| `stylize_fracture_gain` | `stylizeFractureGain` | `1.0` | `[0.1, 5.0]` | Artistic multiplier on brittle damage rate (`1.0` = physical) |

#### CFL-Safe `MaterialTraits` Conversion (`makeMpmMaterialFromTraits` & `makeMpmMaterialFromStock`)

Explicit MLS-MPM becomes unstable if elastic P-wave speed $c_p = \sqrt{E/\rho}$ exceeds the grid CFL limit. `makeMpmMaterialFromTraits()` (`MpmContinuum.hpp` lines 123–173) automatically computes:

$$c_{\text{CFL}} = 0.32\,\frac{\Delta x}{\Delta t}, \qquad E_{\text{CFL}} = \rho\,c_{\text{CFL}}^2$$

For defaults ($\Delta x = 0.05\text{ m}$, $\Delta t = 0.001\text{ s}$, $\rho = 1000\text{ kg/m}^3$), $c_{\text{CFL}} = 16.0\text{ m/s}$ and $E_{\text{CFL}} = 256\text{ kPa}$ (and for `MpmModelLiquid`, `critCompression` is capped at `0.45 * cflMaxE = 115.2 kPa`). Wetness softens Young's modulus via $E = \mathrm{clamp}(E_{\text{mech}}(1 - 0.30 w), 500, E_{\text{cap}})$, clamps Poisson's ratio $\nu \in [0.05, 0.45]$, caps `yieldStressPa` at `0.35 * E`, and interpolates `frictionCoeff` between `mech.dryFriction` and `mech.wetFriction`.

---

### 2.8 Production Recipe: Simultaneous Multi-Material Mud + Snow + Brittle + Liquid Dispatch

```cpp
#include "Engine/Physics/Frontier/MpmContinuum.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

using namespace engine::physics::frontier;

// 1. Load validated strict config (64^3 grid, dx=0.05m, dt=1ms, 65536 max particles -> 7.01 MiB total)
const auto cfgRes = MpmContinuumConfig::loadDefaultConfig( configRegistry );
const MpmContinuumConfig& cfg = *cfgRes.value();

// 2. Build multi-material GPU table directly from MaterialLibrary / BulkTrait + MechanicalTrait
const auto& matLib = engine::materials::MaterialLibrary::defaultTable();
MpmMaterialGpu matSnow = makeMpmMaterialFromTraits(
    { 420.f, 1.e7f, 1.e6f, 100.f },
    { 1.4e5f, 0.20f, 1.2e4f, 10.f, 0.45f, 0.30f, 0.40f, 0.02f, 10.f, 1.e-5f, 1.e4f, 5.e3f },
    MpmModelSnowGranular, cfg, /*wetness01=*/0.15f, /*granularDruckerPrager=*/false );

MpmMaterialGpu matWetMud = makeMpmMaterialFromTraits(
    { 1650.f, 1.e7f, 1.e6f, 100.f },
    { 1.8e5f, 0.28f, 1.8e4f, 10.f, 0.65f, 0.35f, 0.55f, 0.02f, 10.f, 1.e-5f, 1.e4f, 5.e3f },
    MpmModelSnowGranular, cfg, /*wetness01=*/0.55f, /*granularDruckerPrager=*/true );

MpmMaterialGpu matCeramic = makeMpmMaterialFromStock( matLib, /*stockId=*/0u, MpmModelBrittle, cfg, 0.f );
matCeramic.yieldStressPa = 5500.f; // Crisp impact shatter threshold

MpmMaterialGpu matWater = makeMpmMaterialFromTraits(
    { 1000.f, 2.2e9f, 1.e6f, 100.f },
    { 5.e4f, 0.30f, 1.e4f, 10.f, 0.05f, 0.02f, 0.05f, 0.05f, 10.f, 1.e-5f, 1.e4f, 5.e3f },
    MpmModelLiquid, cfg, 1.f );
matWater.critCompression = 45000.f; // Bulk modulus K (Pa)
matWater.viscosityPaS = 0.02f;      // Low-viscosity splash water

// 3. Populate 48 B/particle SoA staging batch
MpmGridParams g = makeMpmGridParams( cfg, MpmVec3{ 0.f, 0.f, 0.f }, 0u, 1u, 4u );
MpmParticleBatch batch;
batch.reserve( cfg.maxParticles );
batch.addBlock( { 0.8f, 0.8f, 0.14f }, { 2.0f, 2.0f, 0.42f }, 0.03f,
                /*materialId=*/1u, { 0.f, 0.f, 0.f }, g, MpmParticleGranularDp, /*jp=*/1.f );
batch.addBlock( { 1.3f, 1.3f, 0.55f }, { 1.6f, 1.6f, 0.85f }, 0.025f,
                /*materialId=*/2u, { 0.f, 0.f, -8.5f }, g, 0u, /*initialDamage=*/0.f );
g.particleCount = static_cast<uint32_t>( batch.size() );

// 4. Stage character boot capsule collider and dispatch cfg.substepsPerFrame (4) substeps
//    inside ONE command buffer with stepIndex = 0..3 so feedback accumulates across all substeps!
MpmColliderGpu boot = makeCapsuleCollider(
    footHeelWorldM, footShinWorldM, /*radiusM=*/0.14f, footVelMps, /*friction=*/0.55f, /*rest=*/0.f );
// Upload stream0/1/2, materials, colliders -> encode mpmClearGrid -> mpmP2G -> mpmGridUpdate -> mpmG2P
// After command buffer completes, read Newton's 3rd law upward resistance impulse (N*s):
//   MpmVec3 bootReactionImpulseNs = reactionImpulseNs( feedbackPtr[0] );
//   // Apply reaction force F = bootReactionImpulseNs / (substepsPerFrame * cfg.substepDtS) to rig/rigid body
```

---

## 3. Chapter 2 — `XpbdSoftBodyCloth`: 18-Core Deterministic XPBD, Cosserat Rods & Hill Muscles

`Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp` implements a unified 18-core Apple Silicon CPU + ARM64 NEON Extended Position-Based Dynamics solver supporting four coupled physical mechanisms inside one zero-allocation stepping loop:

1. **Exact Physical Compliance Stretch & Tearing (`XpbdStretchConstraint`, 20 B):** Sub-stepped XPBD (Macklin et al. 2016/2019) with physical compliance $\alpha = L_0 / (E A)$ $[\text{m/N}]$, unconditionally stable from soft silk ($E \sim 1\text{ MPa}$) up to structural steel cables ($E = 200\text{ GPa}$, verified NaN-free with `< 2 cm` drift over 120 frames).
2. **Anisotropic Woven Textiles & Exact Dihedral Bending (`XpbdBendConstraint`, 24 B):** Driven directly by `engine::materials::TextileTrait` (distinct warp, weft, bias shear, bending rigidity, tear threshold, and wet mass uptake + wet damping + wet bending softening).
3. **Position- & Orientation-Based Cosserat Elastic Rods (`XpbdRodStretchShear` 24 B + `XpbdRodBendTwist` 24 B):** Full Kugelstadt & Schömer (SCA 2016) quaternion frame mechanics capturing coupled axial stretch, transverse shear, curvature bending ($EI$), and torsional twist ($GJ$) for hair strands, braids, ropes, chains, and weapon tassels.
4. **Active Hill-Type Biomechanical Muscle-Tendon Units (`XpbdHillMuscle`, 48 B):** Millard et al. (2013) Gaussian force-length, concentric/eccentric force-velocity, exponential passive collagen tension, pennation angle coupling, and volume-preserving radial soft-tissue belly bulge.

---

### 3.1 Exact Byte-Offset Data Layouts (`44 B/particle`, `20–24 B/constraint`)

Every particle resides in **11 contiguous Structure-of-Arrays (SoA) vectors** (`44.0 B/particle`, strictly `< 48 B/particle`) so ARM64 NEON loads 4 contiguous particles per 128-bit `vld1q_f32` instruction with zero AoS gather overhead:

```text
XpbdSoftBodyClothSolver — Particle SoA Layout (44 Bytes / Particle, 128B-Line Partitioned = 32 floats/block)
=============================================================================================================
Stream  0: posX_[i]          (4 B float)   Current sub-step world X (m)
Stream  1: posY_[i]          (4 B float)   Current sub-step world Y (m)
Stream  2: posZ_[i]          (4 B float)   Current sub-step world Z (m)
Stream  3: prevX_[i]         (4 B float)   Start-of-substep X (m) for velocity update v = (x - x_prev)/h
Stream  4: prevY_[i]         (4 B float)   Start-of-substep Y (m)
Stream  5: prevZ_[i]         (4 B float)   Start-of-substep Z (m)
Stream  6: velX_[i]          (4 B float)   Velocity X (m/s)
Stream  7: velY_[i]          (4 B float)   Velocity Y (m/s)
Stream  8: velZ_[i]          (4 B float)   Velocity Z (m/s)
Stream  9: invMass_[i]       (4 B float)   Effective wet inverse mass: w_eff = w_dry / (1 + w01 * uptakeRatio)
                                           (0.0f = pinned / kinematic anchor)
Stream 10: packedWetDry_[i]  (4 B uint32)  bits [00..15] wetness unorm16 (0..65535 -> [0.0, 1.0])
                                           bits [16..31] dry inverse mass (IEEE-754 FP16)
-------------------------------------------------------------------------------------------------------------
Cosserat Rod Orientation Element SoA (52 Bytes / Rod Element):
  rodQuat_[e]        (16 B simd_float4, xyzw)    Current orthonormal material frame quaternion
  rodPrevQuat_[e]    (16 B simd_float4, xyzw)    Previous substep quaternion
  rodAngVel_[e]      (16 B simd_float3, 16B pad) World angular velocity omega (rad/s)
  rodInvInertia_[e]  ( 4 B float)                1 / (m * (r^2/2 + L^2/12)); 0.0f = pinned root frame
=============================================================================================================
```

```text
Constraint Struct Byte Offsets (All static_assert Verified)
=============================================================================================================
XpbdStretchConstraint (20 Bytes, static_assert == 20):
+00: i0 (u32)           +04: i1 (u32)           +08: restLengthM (f32)   +12: compliance alpha (f32)
+16: tearStrainFp16(u16)+18: flagsAndDir (u16)
     flagsAndDir bit layout: [0]=active, [1..2]=XpbdStretchDirection (0=Warp,1=Weft,2=Shear,3=Structural),
                             [3..15]=groupId (13-bit mask 0..8191)

XpbdBendConstraint (24 Bytes, static_assert == 24):
+00: i0 hingeA (u32)    +04: i1 hingeB (u32)    +08: i2 tipA (u32)       +12: i3 tipB (u32)
+16: compliance (f32)   +20: restAngleSnorm(i16)+22: flags (u16, bit0=active)
     restAngleSnorm encodes [-pi, +pi] in [-32767, +32767]

XpbdRodStretchShear (24 Bytes, static_assert == 24):
+00: p0 (u32)           +04: p1 (u32)           +08: elemIdx (u32)       +12: restLengthM (f32)
+16: stretchCompliance  +20: shearCompliance

XpbdRodBendTwist (24 Bytes, static_assert == 24):
+00: e0 (u32)           +04: e1 (u32)           +08: bendCompliance(f32) +12: twistCompliance (f32)
+16: avgLengthFp16(u16) +18: restDarbouxX (u16) +20: restDarbouxY (u16)  +22: restDarbouxZ (u16)

XpbdHillMuscle (48 Bytes, static_assert == 48):
+00: i0 origin (u32)    +04: i1 insertion (u32) +08: bellyParticle (u32) +12: bellyAxisRef (u32)
+16: optimalLengthM     +20: tendonSlackM       +24: maxIsometricForceN  +28: maxShorteningVelMps
+32: pennationCos       +36: passiveStiffScale  +40: activation01        +44: restBellyRadiusM
=============================================================================================================
```

---

### 3.2 Constraint Mathematics & Physical Projections

With frame step $\Delta t_{\text{frame}}$ and $N_{\text{sub}} = \text{substepsPerFrame}$ (`8` default), each substep uses $h = \Delta t_{\text{frame}} / N_{\text{sub}}$ (`2.083 ms` at 60 Hz), $h^{-2} = \text{invH2}$, and time-scaled compliance $\tilde{\alpha} = \alpha / h^2$.

#### 1. Shared Unilateral/Bilateral Distance Kernel (`OrraMetal/Engine/Physics/Frontier/XpbdDistance.hpp`) & Stretch Tearing (`solveStretchOne`)

The core XPBD scalar multiplier and mass-weighted endpoint projection are factored out into the tiny, zero-dependency, SIMD-native header `OrraMetal/Engine/Physics/Frontier/XpbdDistance.hpp` (`namespace engine::physics::frontier`, `#include <simd/simd.h>`), included by `XpbdSoftBodyCloth.hpp:23` (`solveStretchOne`, line 614) and shared by both ordinary soft-body particles and articulated supports:

- **Why It Exists:** Isolates the exact XPBD compliance update and unilateral tension clamping from cloth topology, tearing, and rest-metric logic. Each caller retains ownership of its measured edge norm, constitutive compliance law, irreversible tear/damage checks, and changing rest length while sharing one verified Lagrange update.
- **`struct XpbdDistance` API & Invariants:**
  - `enum class Mode { Bilateral, Tension }`: `Bilateral` resists both elongation and compression (`gapM = lengthM - targetM == 0`); `Tension` enforces unilateral slack-seam/cable behavior by clamping the accumulated multiplier `next = std::min(0.f, old + delta)` so a slack seam can release a prior tensile load (`next - old`) within a substep without ever pushing endpoints apart.
  - `static float multiplier(float gapM, float inverseKg, float scaledCompliance, float* history, Mode mode = Mode::Bilateral) noexcept`: Expects signed distance error `gapM` in metres, combined inverse mass `inverseKg = a + b` in $\text{kg}^{-1}$, and time-scaled compliance `scaledCompliance` $= \alpha / h^2$. Guards `inverseKg <= 0.f || !std::isfinite(scaledCompliance)` (zeroing `*history` if non-null and returning `0.f`). Evaluates $\Delta\lambda = (-g - \tilde{\alpha}\lambda_{\text{old}}) / (w_{\text{sum}} + \tilde{\alpha})$, clamps `next <= 0` when `mode == Mode::Tension`, persists `*history = next` when `history != nullptr` (passing `nullptr` when `solverIterations == 1` preserves the zero-lambda-allocation fast path!), and returns `mode == Mode::Tension ? next - old : delta`.
  - `struct Correction { simd_float3 first{}, second{}; }` and `static Correction project(simd_float3 span, float lengthM, float targetM, float a, float b, float scaledCompliance, float* history, Mode mode = Mode::Bilateral) noexcept`: Guards degenerate segments (`lengthM <= 1.e-8f || a + b <= 0.f`), calls `multiplier(lengthM - targetM, a + b, scaledCompliance, history, mode)`, normalizes `axis = span * (1.f / lengthM)`, and returns mass-weighted endpoint corrections `{ axis * (-a * dl), axis * (b * dl) }`.

In `XpbdSoftBodyCloth.hpp` (`solveStretchOne`), for edge $(i_0, i_1)$ with displacement $\mathbf{d} = \mathbf{x}_1 - \mathbf{x}_0$ and length $L = \|\mathbf{d}\|_2$:

1. **Irreversible Tear Check:** If `tearStrainFp16 != 0u`, evaluate tensile strain $\varepsilon = (L - L_0) / \max(10^{-5}, L_0)$. If $\varepsilon > \varepsilon_{\text{tear}}$, clear bit 0 of `flagsAndDir` (`c.flagsAndDir &= ~1u`) and return immediately—the cloth rips permanently with zero structural oscillation.
2. **XPBD Lagrange Update & Position Correction (via `XpbdDistance::project`):**
   $$C = L - L_0, \qquad \Delta\lambda = \frac{-C - \tilde{\alpha}\,\lambda_{\text{prev}}}{w_0 + w_1 + \tilde{\alpha}}$$
   When `solverIterations == 1` (the sub-stepped default), `history = nullptr` ($\lambda_{\text{prev}} = 0$) and **zero Lagrange multiplier scratch arrays are allocated** (`stretchLambda_` and `bendLambda_` stay empty!). When `solverIterations > 1`, `lambdaArr[idx]` accumulates $\lambda \leftarrow \lambda + \Delta\lambda$ across iterations within each substep. With $\hat{\mathbf{n}} = \mathbf{d}/L$, `XpbdDistance::project` applies:
   $$\mathbf{x}_0 \mathrel{+}= (-w_0 \Delta\lambda)\,\hat{\mathbf{n}}, \qquad \mathbf{x}_1 \mathrel{+}= (+w_1 \Delta\lambda)\,\hat{\mathbf{n}}$$

For anisotropic textiles constructed via `addAnisotropicTextileGrid()` (lines 939–997), `TextileTrait` maps directly into physical compliances:
- $k_{\text{warp}} = \max(1,\; K_{\text{warp}}\cdot\Delta v / \Delta u)$, $\alpha_{\text{warp}} = 1 / k_{\text{warp}}$
- $k_{\text{weft}} = \max(1,\; K_{\text{weft}}\cdot\Delta u / \Delta v)$, $\alpha_{\text{weft}} = 1 / k_{\text{weft}}$
- $\alpha_{\text{shear}} = 1 / \max(1, K_{\text{bias}})$ (both quad diagonals, tear strain scaled by `1.25x`)
- $\alpha_{\text{bend}} = 1 / \max(10^{-4}, B_{\text{rigidity}})$
- Derived tear strain (when `tearStrainOverride < 0`): $\varepsilon_{\text{tear}} = \mathrm{clamp}\!\left(\sqrt{2\,G_{\text{tear}} / \max(1, K_{\text{warp}})},\; 0.08,\; 2.0\right)$.

#### 2. Bridson / Müller Dihedral Bending with Wetness Softening (`solveBendOne`, lines 529–624)

For hinge edge $\mathbf{e} = \mathbf{p}_1 - \mathbf{p}_0$ with adjacent triangle tips $\mathbf{p}_2, \mathbf{p}_3$, triangle normals $\mathbf{n}_1 = \mathbf{e} \times (\mathbf{p}_2 - \mathbf{p}_0)$, $\mathbf{n}_2 = (\mathbf{p}_3 - \mathbf{p}_0) \times \mathbf{e}$, and signed dihedral angle $\theta = \mathrm{atan2}((\hat{\mathbf{n}}_2 \times \hat{\mathbf{n}}_1)\cdot\hat{\mathbf{e}},\; \hat{\mathbf{n}}_1\cdot\hat{\mathbf{n}}_2)$:

- Constraint $C = \mathrm{wrap}_{[-\pi,\pi]}(\theta - \theta_0)$.
- Exact linear- and angular-momentum-conserving gradients:
  $$\mathbf{g}_2 = \frac{\|\mathbf{e}\|}{\|\mathbf{n}_1\|^2}\mathbf{n}_1, \quad \mathbf{g}_3 = \frac{\|\mathbf{e}\|}{\|\mathbf{n}_2\|^2}\mathbf{n}_2, \quad b_k = \frac{(\mathbf{p}_{k+1} - \mathbf{p}_0)\cdot\hat{\mathbf{e}}}{\|\mathbf{e}\|}$$
  $$\mathbf{g}_1 = -(b_1\mathbf{g}_2 + b_2\mathbf{g}_3), \qquad \mathbf{g}_0 = -((1 - b_1)\mathbf{g}_2 + (1 - b_2)\mathbf{g}_3)$$
- **Wetness Softening:** The mean wetness $\bar{w} = \frac{1}{4}\sum_{k=0}^3 w(i_k)$ scales bending compliance:
  $$\alpha_{\text{eff}} = \alpha_{\text{dry}}\left(1 + g_{\text{wetBend}}\,\bar{w}\right)$$
  Combined with per-particle wet mass $m_{\text{wet}} = m_{\text{dry}}(1 + w\,\text{wetMassUptakeRatio})$ and wet damping $1 - \gamma_{\text{damp}} h (1 + g_{\text{wetDamp}} w)$, rain-soaked garments automatically hang heavier, crease softer, and flutter less than dry fabric.

#### 3. Cosserat Elastic Rods: Stretch-Shear & Darboux Bend-Twist (Kugelstadt & Schömer 2016)

Each rod segment $j$ owns an orthonormal frame quaternion $q_j = (x, y, z, w)$ whose third material director is $\mathbf{d}_3(q_j) = \mathbf{R}(q_j)\mathbf{e}_3 = (2(xz+wy),\; 2(yz-wx),\; 1-2(x^2+y^2))^T$ (`quatRotateZ`), and rotational inertia $I_{\text{rot}} = m_{\text{seg}}(\frac{1}{2}r^2 + \frac{1}{12}L^2)$.

- **Stretch + Shear Projection (`solveRodStretchShearOne`, lines 627–673):**
  Decomposes constraint $\mathbf{C} = \frac{\mathbf{p}_1 - \mathbf{p}_0}{L_0} - \mathbf{d}_3$ into axial stretch $c_\parallel = \mathbf{C}\cdot\mathbf{d}_3$ and transverse shear $\mathbf{c}_\perp = \mathbf{C} - c_\parallel\mathbf{d}_3$:
  $$\Delta\lambda_\parallel = \frac{-c_\parallel}{w_{\text{pos}} + \tilde{\alpha}_{\text{stretch}}}, \qquad \Delta\boldsymbol{\lambda}_\perp = \frac{-\mathbf{c}_\perp}{w_{\text{pos}} + w_q + \tilde{\alpha}_{\text{shear}}}, \qquad w_{\text{pos}} = \frac{w_0 + w_1}{L_0^2}$$
  with $\Delta\boldsymbol{\lambda} = \Delta\lambda_\parallel\mathbf{d}_3 + \Delta\boldsymbol{\lambda}_\perp$, position updates $\Delta\mathbf{p}_0 = -\frac{w_0}{L_0}\Delta\boldsymbol{\lambda}$, $\Delta\mathbf{p}_1 = +\frac{w_1}{L_0}\Delta\boldsymbol{\lambda}$, and infinitesimal orientation correction $\Delta\boldsymbol{\theta} = -w_q(\mathbf{d}_3 \times \Delta\boldsymbol{\lambda}_\perp)$, $q \leftarrow \mathrm{normalize}(q + \frac{1}{2}(\Delta\boldsymbol{\theta}, 0)\otimes q)$.

- **Darboux Bend + Torsional Twist Projection (`solveRodBendTwistOne`, lines 676–727):**
  Between adjacent rod elements $(e_0, e_1)$ with average length $\bar{L}$:
  $$q_{\text{rel}} = q_0^* \otimes q_1 \quad (\text{canonicalized to } q_{\text{rel}}.w \ge 0), \qquad \boldsymbol{\Omega} = \frac{2}{\bar{L}}\,\mathrm{Im}(q_{\text{rel}})$$
  Selects the shorter hemisphere sign of $\pm\boldsymbol{\Omega} - \boldsymbol{\Omega}_0$ to avoid antipodal jump artifacts across large curls, then solves component-wise:
  - Components $0, 1$ (material curvature bending, stiffness $EI = E\cdot\frac{\pi}{4}r^4$): $\alpha_{\text{bend}} = \frac{1}{E I \bar{L}}$.
  - Component $2$ (torsional twist, stiffness $GJ = G\cdot\frac{\pi}{2}r^4$): $\alpha_{\text{twist}} = \frac{1}{G J \bar{L}}$.
  With $w_{\text{diag}} = (w_{q0} + w_{q1}) / \bar{L}^2$ and $\mathbf{u} = \Delta\boldsymbol{\lambda} / \bar{L}$:
  $$q_0 \leftarrow \mathrm{normalize}\!\left(q_0 - \tfrac{1}{2}w_{q0}\,q_0\otimes(\mathbf{u}, 0)\right), \qquad q_1 \leftarrow \mathrm{normalize}\!\left(q_1 + \tfrac{1}{2}w_{q1}\,q_1\otimes(\mathbf{u}, 0)\right)$$
  Because both bending and twist act through a single coupled quaternion frame, twisting one end of a Cosserat cable or hair braid physically buckles into 3D plectoneme loops (verified in Proof 2d of `FrontierPhysicsTest.mm`).

#### 4. Active Hill-Type Biomechanical Muscles & Radial Bulge (`solveHillMuscleOne`, lines 730–792)

For muscle-tendon unit $m$ spanning $(\mathbf{p}_0, \mathbf{p}_1)$ of length $L$, axial lengthening speed $v_{\text{len}} = (\mathbf{v}_1 - \mathbf{v}_0)\cdot\hat{\mathbf{d}}$, normalized fiber length $\tilde{L} = \max(0.1,\; (L - L_t) / (L_0 \cos\phi_p))$, and normalized velocity $\tilde{v} = v_{\text{len}} / v_{\max}$:

1. **Active Force-Length Gaussian Curve (`evalHillForceLength`):**
   $$f_L(\tilde{L}) = \exp\!\left(-\left(\frac{\tilde{L} - 1}{w_{\text{FL}}}\right)^2\right)$$
2. **Active Force-Velocity Curve (`evalHillForceVelocity`):**
   $$f_V(\tilde{v}) = \begin{cases} 0 & \tilde{v} \le -1 \\ \dfrac{1 + \tilde{v}}{1 - \tilde{v} / k_{\text{short}}} & -1 < \tilde{v} \le 0 \quad (\text{concentric shortening}) \\[8pt] \dfrac{1 + f_{\text{ecc,max}}\,(\tilde{v} / k_{\text{ecc}})}{1 + (\tilde{v} / k_{\text{ecc}})} & \tilde{v} > 0 \quad (\text{eccentric enhancement} \to 1.4\times) \end{cases}$$
3. **Passive Exponential Collagen/Titin Tension (`evalHillPassiveElastic`):**
   For $\tilde{L} > 1$ with $s = \min(\tilde{L} - 1,\; 2.5\,\varepsilon_{\text{max}})$:
   $$f_{\text{PE}}(\tilde{L}) = s_{\text{passive}}\,\frac{e^{k_{\text{exp}} s} - 1}{e^{k_{\text{exp}}\varepsilon_{\text{max}}} - 1}$$
4. **Total Force & Position-Level Contraction:**
   $$F_{\text{MTU}} = F_{\max}\left(a\,f_L(\tilde{L})\,f_V(\tilde{v}) + f_{\text{PE}}(\tilde{L})\right)\cos\phi_p$$
   Contraction impulse $\Delta L_{\text{raw}} = F_{\text{MTU}}\,h^2 (w_0 + w_1)$ is safely clamped to $\max(0,\; L - (L_t + 0.45 L_0))$ so sarcomeres never invert past physiological minimum shortening.
5. **Volume-Preserving Radial Soft-Tissue Bulge:** When `bellyParticle` and `bellyAxisRef` are valid indices, constant muscle volume $A\cdot L = \text{const}$ yields target transverse radius:
   $$r_{\text{target}} = r_0 \left(1 + \left(\tilde{L}_{\text{clamped}}^{-1/2} - 1\right) g_{\text{bulge}}\right), \qquad \tilde{L}_{\text{clamped}} \in [0.55, 1.5]$$
   applying a smooth `0.35` radial projection along $\hat{\mathbf{r}} = (\mathbf{p}_{\text{belly}} - \mathbf{p}_{\text{axis}}) / \|\mathbf{p}_{\text{belly}} - \mathbf{p}_{\text{axis}}\|$.

---

### 3.3 Dual-Path 18-Core Bitwise-Deterministic Scheduler (`1T == 6T == 18T`)

`finalizeTopology()` (lines 1101–1368) analyzes the connected-component graph across all particles and rod elements (`nP + nE` nodes) using path-compressed Union-Find and automatically selects the optimal deterministic parallel path:

```mermaid
stateDiagram-v2
    [*] --> TopologyDirty : "addParticle / addStretch / addBend / addCosseratRod / addHillMuscle"
    TopologyDirty --> UnionFindAnalyze : "finalizeTopology() called automatically on first step()"

    UnionFindAnalyze --> PathA_MultiIsland : "nonEmptyIslands >= 2 AND maxIslandWork <= 55% * sumWork"
    UnionFindAnalyze --> PathB_GraphColored : "Single dominant island OR maxIslandWork > 55% * sumWork"

    state "Path A: Barrier-Free LPT Multi-Island (18C)" as PathA_MultiIsland {
        [*] --> SortLPT : "Sort islands descending by workScore (zero straggler tail)"
        SortLPT --> ReorderContiguous : "Pack particles, elements, constraints, muscles per island"
        ReorderContiguous --> ExecIsland : "AllCoreTeam::parallelForDeterministic runs ALL substeps with 0 barriers in private L1/L2"
    }

    state "Path B: Single-Launch Fused Graph-Colored GS" as PathB_GraphColored {
        [*] --> Color64 : "O(1) uint64_t bitmask coloring (kMaxColorWaves=64) per constraint type"
        Color64 --> AutoThreads : "Auto(0): <2048 ops -> 1T | <40960 ops -> 6T Super L2 | >=40960 -> 18T"
        AutoThreads --> FusedRun : "ONE AllCoreTeam::run + FutexBarrier(nw, 80) across all substeps & waves"
        FusedRun --> NeonSlices : "128B cache-line-aligned particle slices (32 floats/block, 0 false sharing)"
    }

    PathA_MultiIsland --> SteadyStateStep : "0 heap allocations, bitwise 1T == 6T == 18T"
    PathB_GraphColored --> SteadyStateStep : "0 heap allocations, bitwise 1T == 6T == 18T"
    SteadyStateStep --> TextileTearCheck : "stretch strain > tearStrain -> clear active bit0"
    TextileTearCheck --> SteadyStateStep : "Torn edge skipped in subsequent substeps (no re-finalize needed)"
```

#### Single-Launch Fused Wave Execution Sequence (Path B)

Notice that Path B spawns workers **once per frame** (not once per substep or per color wave!), eliminating 80+ thread park/wake round-trips per frame (`XpbdSoftBodyCloth.hpp` lines 1543–1779):

```mermaid
sequenceDiagram
    participant Host as "Caller Thread (step)"
    participant Team as "AllCoreTeam (6 Super or 18 Cores)"
    participant Barrier as "FutexBarrier(nw, spin=80)"
    participant SoA as "Particle & Rod SoA (128B Aligned)"

    Host->>Team: "team.run(nw) — SINGLE launch for all 8 substeps"
    loop "sub = 0 .. substepsPerFrame - 1 (default 8)"
        Team->>SoA: "Predict particles (4-wide ARM64 NEON, 32-float cache-line slices) + Rod Quats + Zero Lambdas"
        Team->>Barrier: "syncWave()"
        loop "it = 0 .. solverIterations - 1 (default 1)"
            Team->>SoA: "muscleColors wave 0..K-1 (serial if count<64, else static split)"
            Team->>Barrier: "syncWave() after each color wave"
            Team->>SoA: "stretchColors wave 0..K-1 (disjoint endpoints -> zero data race)"
            Team->>Barrier: "syncWave()"
            Team->>SoA: "bendColors wave 0..K-1 (disjoint 4-tuples)"
            Team->>Barrier: "syncWave()"
            Team->>SoA: "rodSSColors wave 0..K-1 (disjoint p0, p1, elemIdx)"
            Team->>Barrier: "syncWave()"
            Team->>SoA: "rodBTColors wave 0..K-1 (disjoint e0, e1)"
            Team->>Barrier: "syncWave()"
        end
        Team->>SoA: "Floor + Sphere Colliders (4-wide NEON if no spheres) + v=(x-x_prev)/h + Rod angVel"
        Team->>Barrier: "syncWave() (if sub + 1 < substeps)"
    end
    Team-->>Host: "Return -> cheap serial recount of tornEdgeCount_ (0 allocs)"
```

> **Why `1T == 6T == 18T` Is Bitwise Identical (`std::memcmp == 0`):**
> - **Path A:** Each island is completely disconnected from every other island and executes sequentially in its deterministic island order; `parallelForDeterministic` only varies which core runs which island.
> - **Path B:** Within every color wave, no two constraints share a vertex or rod element (`nodeUsedMask` invariant), so every particle write inside a wave is touched at most once. Predict and velocity update iterate strictly per particle `i` with identical scalar/NEON instruction sequences regardless of slice boundaries (`pStart` and `pEnd` are multiples of `32`, which is a multiple of `4` for NEON!).

---

### 3.4 `xpbd_soft_body_cloth_config.json` Strict Schema & Public API

Loaded via `XpbdSoftBodyClothConfig::loadDefaultConfig(registry)` (`Engine/Config/Physics/Frontier/xpbd_soft_body_cloth_config.json`, `schema_version = 1`):

| JSON Key | C++ Field | Default | Valid Range | Physical Role & Wiring Notes |
|---|---|---|---|---|
| `substeps_per_frame` | `substepsPerFrame` | `8` | `[1, 64]` | Small-step XPBD substeps ($h = \Delta t / 8$ boosts stiffness $64\times$) |
| `solver_iterations` | `solverIterations` | `1` | `[1, 16]` | Constraint passes per substep (`1` = zero lambda scratch allocation) |
| `gravity_mps2` | `gravityMps2` | `-9.80665` | `[-50, 50]` | World Z gravity ($\text{m/s}^2$) |
| `global_damping_per_s` | `globalDampingPerS` | `0.35` | `[0.0, 20.0]` | Linear velocity damping rate ($\text{s}^{-1}$) |
| `angular_damping_per_s` | `angularDampingPerS` | `0.65` | `[0.0, 30.0]` | Cosserat rod angular velocity damping rate ($\text{s}^{-1}$) |
| `floor_z_m` | `floorZM` | `0.0` | `[-1000, 1000]` | World horizontal ground plane height (m) |
| `floor_friction` | `floorFriction` | `0.55` | `[0.0, 2.0]` | Clamped to `[0, 1]` tangential slip reduction on floor contact |
| `wet_damping_gain` | `wetDampingGain` | `2.4` | `[0.0, 20.0]` | Multiplier on linear damping when particle `wetness01 = 1.0` |
| `wet_bending_soften_gain` | `wetBendingSoftenGain` | `0.45` | `[0.0, 5.0]` | Multiplier increasing bend compliance when wet |
| `default_tear_strain` | `defaultTearStrain` | `0.35` | `[0.0, 10.0]` | **Audit Warning:** Parsed in config, **not read** by `addAnisotropicTextileGrid()` or `addStretchConstraint()` |
| `max_particles` | `maxParticles` | `32768` | `[16, 524288]` | Pre-reservation capacity for particle SoA vectors |
| `max_stretch_constraints` | `maxStretchConstraints` | `98304` | `[16, 2097152]` | Pre-reservation capacity for `stretch_` |
| `max_bend_constraints` | `maxBendConstraints` | `49152` | `[0, 1048576]` | Pre-reservation capacity for `bend_` |
| `max_rod_elements` | `maxRodElements` | `16384` | `[0, 262144]` | Pre-reservation capacity for Cosserat rod frames & constraints |
| `max_hill_muscles` | `maxHillMuscles` | `1024` | `[0, 32768]` | Pre-reservation capacity for Hill muscle units |
| `hill_force_length_width` | `hillForceLengthWidth` | `0.45` | `[0.1, 2.0]` | Gaussian force-length width $w_{\text{FL}}$ |
| `hill_shortening_shape` | `hillShorteningShape` | `0.25` | `[0.05, 2.0]` | Concentric Hill hyperbola shape factor $k_{\text{short}}$ |
| `hill_eccentric_max_scale` | `hillEccentricMaxScale` | `1.4` | `[1.0, 2.5]` | Asymptotic eccentric force multiplier $f_{\text{ecc,max}}$ |
| `hill_eccentric_shape` | `hillEccentricShape` | `0.15` | `[0.02, 2.0]` | Eccentric ramp shape factor $k_{\text{ecc}}$ |
| `hill_passive_exp_shape` | `hillPassiveExpShape` | `4.0` | `[0.5, 12.0]` | Exponential passive stiffness exponent $k_{\text{exp}}$ |
| `hill_passive_max_strain` | `hillPassiveMaxStrain` | `0.6` | `[0.1, 2.0]` | Reference strain $\varepsilon_{\text{max}}$ where passive force equals $F_{\max}$ |
| `stylize_cloth_flutter_gain` | `stylizeClothFlutterGain` | `1.0` | `[0.0, 5.0]` | Scales `extAccel` aerodynamic forces injected into `step()` |
| `stylize_muscle_bulge_gain` | `stylizeMuscleBulgeGain` | `1.0` | `[0.0, 5.0]` | Scales radial belly bulge amplitude (`1.0` = volume-preserving) |

#### Complete `XpbdSoftBodyClothSolver` Public API Reference

| Method Signature | Semantics & Determinism / Allocation Guarantees |
|---|---|
| `void reserve(const XpbdSoftBodyClothConfig& cfg)` | Pre-allocates all 11 particle SoA vectors, rod arrays, constraints, and 64 colliders. |
| `void clear() noexcept` | Resets all geometry, color partitions, islands, and `tornEdgeCount_ = 0` without releasing capacity. |
| `uint32_t addParticle(XpbdVec3 posM, float massKg, XpbdVec3 velMps={}, float wetness01=0.f)` | Appends particle (`massKg <= 0` pins particle with `invMass = 0`). Invalidates `topologyFinalized_`. |
| `void setWetMassUptakeRatio(float ratio) noexcept` | Sets water-absorption mass ratio (default `1.65f`; overwritten by `addAnisotropicTextileGrid`). |
| `void setParticleWetness(uint32_t i, float wetness01) noexcept` / `setAllWetness(float)` | Updates packed wetness `unorm16` and live wet `invMass_[i]` in O(1) without re-finalizing topology! |
| `void addStretchConstraint(i0, i1, restLengthM, compliance, dir=Structural, tearStrain=0.f, groupId=0)` | Adds 20 B axial constraint (`compliance = xpbdAxialCompliance(E, A, L0)`). |
| `void addBendConstraint(i0, i1, i2, i3, restAngleRad, compliance)` | Adds 24 B exact dihedral hinge constraint (`i0-i1` hinge, `i2/i3` wing tips). |
| `uint32_t addAnisotropicTextileGrid(rows, cols, spacingUM, spacingVM, originM, textile, pinTopEdge=true, wetness01=0.f, tearStrainOverride=-1.f)` | Builds complete warp/weft/bias/dihedral woven sheet from `TextileTrait`. Returns base particle ID. |
| `std::pair<uint32_t, uint32_t> addCosseratRod(positionsM, radiusM, densityKgM3, E, nu, pinRoot=true, restDarboux={0,0,0})` | Builds centerline particles + rod frames + stretch-shear + Darboux bend-twist. Returns `{firstP, firstE}`. |
| `uint32_t addHillMuscle(const XpbdHillMuscle& muscle)` | Appends active muscle unit; returns stable `muscleId` preserved across topology reordering! |
| `void setMuscleActivation(uint32_t muscleId, float activation01) noexcept` | Remaps `muscleId` through `muscleIdToSlot_` and clamps neural drive to `[0, 1]`. Safe mid-frame! |
| `void setColliders(std::span<const XpbdColliderSphere> cols)` | Updates collision sphere list (`centerM`, `radiusM`, `friction`); 0 allocs within reserved 64 slots. |
| `void finalizeTopology()` | Runs Union-Find island detection (Path A) or 64-color greedy partitioning (Path B). Call once after editing topology. |
| `void step(float frameDtS, std::span<const XpbdVec3> extAccel={}, uint32_t requestedThreads=0u)` | Advances full frame with 0 steady-state heap allocs and bit-exact `1T == 6T == 18T`. |
| `setPosition / setVelocity / setRodOrientation / pinRodOrientation` | Kinematic attachment updates (e.g., pinning cloak collar or hair roots to animated character skeleton). |
| `posXSpan() .. velZSpan()`, `position(i)`, `velocity(i)`, `rodOrientation(e)`, `tornEdgeCount()`, `memoryFootprint()` | Zero-copy SoA spans and telemetry accessors for rendering, AeroVortex query staging, and CI checks. |

---

### 3.5 Production Recipe: Character Cloak + 64 Cosserat Hair Strands + Active Hill Muscles

```cpp
#include "Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

using namespace engine::physics::frontier;

const auto cfgRes = XpbdSoftBodyClothConfig::loadDefaultConfig( configRegistry );
XpbdSoftBodyClothSolver solver( *cfgRes.value() );

// 1. Anisotropic woven coat/cloak from MaterialLibrary TextileTrait (64x64 = 4,096 particles)
const auto& matLib = engine::materials::MaterialLibrary::defaultTable();
const auto& fabric = matLib.textileTable()[0];
const uint32_t cloakBase = solver.addAnisotropicTextileGrid(
    64u, 64u, /*spacingUM=*/0.025f, /*spacingVM=*/0.025f,
    XpbdVec3{ -0.8f, -0.8f, 1.8f }, fabric,
    /*pinTopEdge=*/true, /*wetness01=*/0.25f, /*tearStrainOverride=*/0.f );

// 2. 64 Cosserat hair strands x 16 segments with natural curl (restDarboux = {1.5, 0, 0.5} rad/m)
std::vector<XpbdVec3> strandPts( 17u );
std::vector<uint32_t> hairRoots;
hairRoots.reserve( 64u );
for ( uint32_t h = 0u; h < 64u; ++h ) {
    const float ang = ( 6.2831853f * float( h ) ) / 64.f;
    for ( uint32_t k = 0u; k < 17u; ++k ) {
        strandPts[k] = XpbdVec3{ 0.09f * std::cos( ang ), 0.09f * std::sin( ang ), 1.75f - float( k ) * 0.03f };
    }
    auto [firstP, firstE] = solver.addCosseratRod(
        strandPts, /*radiusM=*/0.0015f, /*density=*/1320.f, /*E=*/3.e8f, /*nu=*/0.35f,
        /*pinRoot=*/true, XpbdVec3{ 1.5f, 0.f, 0.5f } );
    hairRoots.push_back( firstP );
}

// 3. Active Hill biceps muscle with volume-preserving radial soft-tissue belly bulge
const uint32_t shoulderAnchor = solver.addParticle( { 0.18f, 0.f, 1.45f }, 0.f );
const uint32_t forearmInsert  = solver.addParticle( { 0.18f, 0.f, 1.15f }, 0.8f );
const uint32_t humerusAxis    = solver.addParticle( { 0.18f, 0.f, 1.30f }, 0.f );
const uint32_t bellyNode      = solver.addParticle( { 0.18f, 0.045f, 1.30f }, 0.15f );
XpbdHillMuscle biceps{};
biceps.i0 = shoulderAnchor;
biceps.i1 = forearmInsert;
biceps.bellyParticle = bellyNode;
biceps.bellyAxisRef = humerusAxis;
biceps.optimalLengthM = 0.25f;
biceps.tendonSlackM = 0.05f;
biceps.maxIsometricForceN = 450.f;
biceps.restBellyRadiusM = 0.045f;
const uint32_t bicepsId = solver.addHillMuscle( biceps );

// 4. Finalize topology ONCE (builds Union-Find islands or 64-color waves -> 0 allocs in step!)
solver.finalizeTopology();

// 5. Per-frame runtime loop (0 steady-state heap allocations!)
solver.setMuscleActivation( bicepsId, characterEffort01 );
solver.setColliders( characterBodySpheres );
solver.step( /*frameDtS=*/1.f / 60.f, /*extAccel from AeroVortexField=*/aeroAccelSpan, /*auto=*/0u );
```

---

## 4. Chapter 3 — `AeroVortexField`: Lagrangian Vortex-Particle Aerodynamics & Mach-343 Shockwaves

Traditional game engines approximate wind wakes and blast waves using dense 3D Eulerian velocity/pressure volumes (`128 x 128 x 64` FP32 = `~32 MiB`), which waste VRAM on empty air, clip wakes at volume borders, and suffer numerical dissipation. `AeroVortexField` (`Engine/Physics/Frontier/AeroVortexField.{h,hpp,metal}`) replaces dense air grids with a **Lagrangian regularized vortex-particle field + analytical Bridson curl-noise + exact causal Mach-343 radial Friedlander shockwaves** in **`385.6 KiB` (`0.38 MiB`)** total GPU VRAM (**85.0x leaner than UE 5.9**), with bit-verified Metal GPU (`0.274 ms` for 32,768 queries x 256 vortices) and 18-core ARM64 NEON CPU parity (`maxErr < 2e-3`).

---

### 4.1 Analytical Governing Equations (Shared CPU & Metal GPU)

All five analytical building blocks live in `namespace engine::physics::frontier::aero_detail` inside `AeroVortexField.h` and compile identically under C++20 and MSL:

#### 1. Rosenhead-Moore Regularized Biot-Savart Kernel (`biotSavartVelocity`, lines 165–171)

Each active vortex particle $j$ carries world position $\mathbf{x}_j$, smoothing core radius $\sigma_j \ge \sigma_{\min}$, and integrated vorticity strength $\boldsymbol{\alpha}_j = \boldsymbol{\omega}_j V_j$ $[\text{m}^3/\text{s}]$. At any query point $\mathbf{x} \in \mathbb{R}^3$ with $\mathbf{r} = \mathbf{x} - \mathbf{x}_j$:

$$\mathbf{u}_j(\mathbf{x}) = \frac{1}{4\pi}\,\frac{\boldsymbol{\alpha}_j \times \mathbf{r}}{\left(\|\mathbf{r}\|_2^2 + \sigma_j^2\right)^{3/2}}$$

**Analytic Incompressibility Guarantee:** Because $\mathbf{u}_j = \nabla \times \left(\frac{1}{4\pi}\frac{\boldsymbol{\alpha}_j}{\sqrt{\|\mathbf{r}\|^2 + \sigma_j^2}}\right)$, $\nabla \cdot \mathbf{u}_j \equiv 0$ everywhere in $\mathbb{R}^3$ without ever solving a 3D Poisson pressure system! Verified by central differences in Proof 3a (`|div u| / |u| < 1e-3`).

#### 2. Analytic Vortex Stretching & Lamb-Oseen Viscous Diffusion (`biotSavartStretch` & `aeroStepVortices`)

When stepping vortices forward in time (`aeroStepVortices` / `stepCpu`), each active vortex $i$ experiences mutual Biot-Savart advection plus exact analytic 3D vortex stretching $(\boldsymbol{\alpha}_i \cdot \nabla)\mathbf{u}_j(\mathbf{x}_i)$ (`AeroVortexField.h` lines 175–184):

$$(\boldsymbol{\alpha}_i \cdot \nabla)\mathbf{u}_j(\mathbf{x}_i) = \frac{1}{4\pi}\left[\frac{\boldsymbol{\alpha}_j \times \boldsymbol{\alpha}_i}{s^3} - \frac{3\,(\boldsymbol{\alpha}_i \cdot \mathbf{r})(\boldsymbol{\alpha}_j \times \mathbf{r})}{s^5}\right], \qquad s = \sqrt{\|\mathbf{r}\|^2 + \sigma_j^2}$$

Per substep $\Delta t$, each vortex evolves through three coupled physical laws:
- **Lamb-Oseen Viscous Core Expansion:** $\sigma_{n+1} = \min\!\left(\sigma_{\max},\; \sqrt{\sigma_n^2 + 4\,\nu_{\text{eff}}\,\Delta t}\right)$ where $\nu_{\text{eff}} = \nu_{\text{air}} + \nu_{\text{eddy}}$ (`1.5e-5 + 0.008 = 0.008015 m^2/s` default).
- **Stretched Strength + Exponential Circulation Decay + Growth Guard:**
  $$\boldsymbol{\alpha}_{n+1} = \left(\boldsymbol{\alpha}_n + \Delta t\, s_{\text{stretch}} \sum_{j \ne i}(\boldsymbol{\alpha}_i \cdot \nabla)\mathbf{u}_j\right) e^{-\gamma_{\text{decay}}\Delta t}$$
  clamped so $\|\boldsymbol{\alpha}_{n+1}\| \le 1.5\,\max(10^{-5}, \|\boldsymbol{\alpha}_n\|)$ to guarantee unconditional numerical stability during close vortex-vortex encounters.
- **Advection & Lifetime Retirement:** $\mathbf{x}_{n+1} = \mathbf{x}_n + (\mathbf{u}_{\text{ambient}} + \mathbf{u}_{\text{induced}} + \mathbf{u}_{\text{curl}})\Delta t$. When `age + dtS >= lifetimeS`, the slot zeros out (`velAndLifetimeS.w = 0.f`).

#### 3. 2-Octave Analytical Bridson Curl-Noise (`bridsonCurlNoise`, lines 188–219)

To provide continuous small-scale atmospheric turbulence everywhere in the world at zero memory cost, `bridsonCurlNoise` evaluates the exact analytical curl $\mathbf{u}_{\text{curl}} = \nabla \times \boldsymbol{\Psi}(\mathbf{x}, t)$ of a $C^\infty$ 2-octave trigonometric vector potential with irrational octave ratios ($k_2 = 2.07\,k_1$, $t_2 = 1.63\,t_1$, amplitude ratio `0.45`, normalized by `ampMps / max(1e-4, 1.45 * k1)`):

$$\mathbf{u}_{\text{curl}} = \frac{A_{\text{curl}}}{\max(10^{-4},\; 1.45\,k_1)}\begin{pmatrix} \partial_y\Psi_z - \partial_z\Psi_y \\ \partial_z\Psi_x - \partial_x\Psi_z \\ \partial_x\Psi_y - \partial_y\Psi_x \end{pmatrix}$$

Because derivatives are evaluated analytically rather than via finite differences, $\nabla \cdot \mathbf{u}_{\text{curl}} = 0$ holds to FP32 machine precision with zero sampling bias.

#### 4. Compressible Radial Friedlander Blast Shockwaves (`evalFriedlanderShockwave`, lines 224–266)

Explosions, artillery impacts, and sonic booms propagate causally at acoustic Mach speed $c_{\text{shock}}$ (`343.0 m/s` default, configurable via `machMultiplier`). For a shockwave born at $(\mathbf{x}_0, t_0)$ with reference radius $r_{\text{ref}}$, peak overpressure $p_0$, positive-phase duration $t_+$, Friedlander decay exponent $b$ (`1.6` default), and range cutoff $r_{\max}$:

- **Causal Arrival Time:** $r = \|\mathbf{x} - \mathbf{x}_0\|_2$, $\tau = (t - t_0) - r / c_{\text{shock}}$. Returns `0` strictly for $\tau < 0$ (ahead of Mach front), $r > r_{\max}$, or dimensionless phase $u = \tau / t_+ > 12$.
- **Geometric $1/r$ Peak Decay & Friedlander Waveform:**
  $$p_s(r) = p_0\,\frac{r_{\text{ref}}}{\max(r, r_{\text{ref}})}\,s_{\text{shock}}\,s_{\text{global}}, \qquad \Delta p(r, \tau) = p_s(r)\,(1 - u)\,e^{-b u}$$
  - For $0 \le u < 1$: sharp **positive overpressure blast front** pushing cloth, hair, foliage, and debris radially outward.
  - For $u > 1$: physical **negative rarefaction suction phase** ($\Delta p < 0$) pulling lightweight garments, dust, and sparks briefly back toward the detonation core!
- **Acoustic Blast Particle Velocity & Direct Overpressure Force:**
  Using acoustic impedance $Z = \max(1,\; \rho_{\text{air}} c_{\text{shock}}) \approx 420.175\text{ Pa}\cdot\text{s/m}$:
  $$\mathbf{u}_{\text{blast}} = \frac{\Delta p}{Z}\,\hat{\mathbf{r}}, \qquad \mathbf{F}_{\text{blast}} = (\Delta p\, A)\,\hat{\mathbf{r}}$$

#### 5. Complete Four-Component Force Synthesis (`computeAeroForces`, lines 269–309)

Given total local air velocity $\mathbf{u}_{\text{air}} = \mathbf{u}_{\text{ambient}} + g_{\text{vortex}}\mathbf{u}_{\text{swirl}} + \mathbf{u}_{\text{curl}} + \mathbf{u}_{\text{blast}}$, relative air velocity $\mathbf{v}_{\text{rel}} = \mathbf{u}_{\text{air}} - \mathbf{v}_{\text{target}}$, and dynamic factor $q_A = \frac{1}{2}\rho_{\text{air}} A$:

1. **Quadratic Aerodynamic Drag:** $\mathbf{F}_{\text{drag}} = q_A\,C_D\,\|\mathbf{v}_{\text{rel}}\|\,\mathbf{v}_{\text{rel}}$
2. **Thin-Plate / Kutta-Joukowski Lift** (for cloth panels, cloaks, feathers, blades when $C_L > 0$):
   $$\mathbf{F}_{\text{lift}} = q_A\,C_L\,(\mathbf{v}_{\text{rel}}\cdot\hat{\mathbf{n}})\,\|\mathbf{v}_{\text{rel}}\|\,\left(\hat{\mathbf{n}} - (\hat{\mathbf{n}}\cdot\hat{\mathbf{v}}_{\text{rel}})\hat{\mathbf{v}}_{\text{rel}}\right)$$
3. **Magnus Spin Force** (for spinning projectiles, tumbling shards, thrown weapons when $C_M r \ne 0$):
   $$\mathbf{F}_{\text{Magnus}} = q_A\,(C_M r)\,(\boldsymbol{\omega}_{\text{spin}} \times \mathbf{v}_{\text{rel}})$$
4. **Direct Compressible Blast Force:** $\mathbf{F}_{\text{total}} = \mathbf{F}_{\text{drag}} + \mathbf{F}_{\text{lift}} + \mathbf{F}_{\text{Magnus}} + \mathbf{F}_{\text{blast}}$.

---

### 4.2 Exact Byte-Offset ABI Layouts & Metal Threadgroup-Tiled Pipeline

```text
AeroVortexField Shared CPU <-> Metal ABI Structs (All static_assert Verified)
=============================================================================================================
AeroVortexParticle (48 Bytes, static_assert == 48):
+00..+15: posAndCoreRadiusM   (float4: xyz = world pos [m], w = smoothing core radius sigma [m])
+16..+31: strengthAndAgeS     (float4: xyz = circulation strength alpha = omega*V [m^3/s], w = age [s])
+32..+47: velAndLifetimeS     (float4: xyz = advected velocity [m/s], w = max lifetime [s]; <=0 inactive)

AeroShockwave (48 Bytes, static_assert == 48):
+00..+15: originAndBirthTimeS (float4: xyz = epicenter [m], w = birth simTimeS [s])
+16..+31: peakPressureAndTim  (float4: x = p0 [Pa] @ r_ref, y = t_+ [s], z = decay b, w = c_shock [m/s])
+32..+47: radiiAndActive      (float4: x = r_ref [m], y = maxRange [m], z = active [>0], w = perShockExag)

AeroQueryPoint (64 Bytes, static_assert == 64):
+00..+15: posAndAreaM2        (float4: xyz = query pos [m], w = panel / cross-sectional area A [m^2])
+16..+31: velAndDragCoeff     (float4: xyz = target vel [m/s], w = drag coefficient C_D)
+32..+47: normalAndLiftCoeff  (float4: xyz = unit surface normal, w = lift coefficient C_L)
+48..+63: spinAndMagnusRad    (float4: xyz = angular spin omega [rad/s], w = C_M * bodyRadius [m])

AeroSampleResult (32 Bytes, static_assert == 32):
+00..+15: airVelAndOverpresPa (float4: xyz = total local air velocity u(x) [m/s], w = shock overpressure [Pa])
+16..+31: totalForceNAndSwirl (float4: xyz = drag+lift+Magnus+blast force [N], w = |u_swirl| [m/s])

AeroFieldParams (96 Bytes, static_assert == 96):
+00: vortexCount         +04: shockwaveCount      +08: queryCount            +12: flags
+16: simTimeS            +20: dtS                 +24: airDensityKgM3        +28: speedOfSoundMps
+32: effectiveViscosity  +36: minCoreRadiusM      +40: maxCoreRadiusM        +44: vortexStretchingScale
+48: vortexDecayRatePerS +52: curlNoiseAmpMps     +56: curlNoiseFreqInvM     +60: curlNoiseTimeScale
+64: stylizeVortexGain   +68: stylizeShockExag    +72: stylizeCurlScale      +76: pad0
+80..+95: ambientWindAndPad (float4: xyz = ambient wind [m/s], w = pad)
=============================================================================================================
```

#### GPU Threadgroup SRAM Tiling vs 18-Core ARM64 NEON SoA Parity

```mermaid
flowchart LR
    Shed["Gameplay Wake Shedders\nshedSwordWake / shedBodyWake / triggerShockwave"] --> Pool["Vortex Ring Buffer (4096 x 48 B)\nShockwave Ring Buffer (32 x 48 B)"]

    Pool -->|"GPU Path (40C M5 Max)"| GpuEval["aeroEvaluateField (TG 128)\nLoad 64 vortices -> 3.0 KiB TG SRAM tile\n64x DRAM read reduction"]
    Pool -->|"GPU Path (Ping-Pong)"| GpuStep["aeroStepVortices (TG 64)\n3.0 KiB TG SRAM tile -> Advect + Stretch + Lamb-Oseen"]

    Pool -->|"CPU Path (18C NEON)"| SoaBuild["rebuildNeonSoa()\nCompact active vortices into 7 FP32 SoA arrays"]
    SoaBuild --> CpuEval["evaluateBatchCpu (AllCoreTeam dynamic chunks=64)\n4-wide ARM64 NEON vfmaq_f32/vfmsq_f32 Biot-Savart"]

    GpuEval -->|"AeroSampleResult (32 B/query)"| Consumers["Cloth / Hair / Rain / Foliage / Rigid Debris"]
    CpuEval -->|"AeroSampleResult (maxErr < 2e-3 vs GPU)"| Consumers
```

#### Metal Kernel Buffer Binding Table (`AeroVortexField.metal`)

| Kernel | Dispatch Grid | Threadgroup | TG SRAM | `[[buffer(0)]]` | `[[buffer(1)]]` | `[[buffer(2)]]` | `[[buffer(3)]]` | `[[buffer(4)]]` |
|---|---|---|---|---|---|---|---|---|
| `aeroEvaluateField` | `queryCount` | `(128, 1, 1)` | `3,072 B` (`64 x 48 B`) | `const device AeroVortexParticle* vortices` | `const device AeroShockwave* shockwaves` | `const device AeroQueryPoint* queries` | `device AeroSampleResult* results` | `constant AeroFieldParams& p` |
| `aeroStepVortices` | `vortexCount` | `(64, 1, 1)` | `3,072 B` (`64 x 48 B`) | `const device AeroVortexParticle* srcVortices` | `device AeroVortexParticle* dstVortices` | `constant AeroFieldParams& p` | — | — |

---

### 4.3 Wake Shedding Helpers & `aero_vortex_field_config.json` Schema

#### Built-in Zero-Allocation Ring-Buffer Emitters (`AeroVortexFieldSolver`)

| Method | Shedding Physics & Thresholds |
|---|---|
| `emitVortex(posM, strengthM3S, coreRadiusM, lifetimeS)` | Ring-wraps `writeCursor_ % maxVortexParticles`; clamps core radius to `[minCoreRadiusM, maxCoreRadiusM]`; marks `soaDirty_ = true`. |
| `emitVortexRing(centerM, axisHat, ringRadiusM, circulationM2S, segments=16, coreRadiusM=0.08f, lifetimeS=4.f)` | Places `max(4, segments)` tangent vortex particles around circle of radius `R` with $\boldsymbol{\alpha} = \Gamma\,\Delta\ell\,\hat{\mathbf{t}}$. |
| `shedSwordWake(tipPrevM, tipCurrM, hiltCurrM, dtS, bladeWidthM=0.045f, lifetimeS=1.6f)` | Active when tip speed $\ge 1.5\text{ m/s}$ and blade-sweep cross product $\ge 10^{-4}$. Computes $\Gamma = C_{\text{sword}} v_{\text{tip}} w_{\text{blade}}$ and sheds **3 vortices**: 1 tip vortex spinning around `sweepDir` (`0.55 * Gamma * L`) + 2 counter-rotating Karman shear vortices offset $\pm 0.5 w_{\text{blade}}$ along `wakeNormal` (`±0.45 * Gamma * L`). |
| `shedBodyWake(bodyPosM, bodyVelMps, bodyRadiusM, lifetimeS=2.0f)` | Active when speed $\ge 1.0\text{ m/s}$. Computes $\Gamma = C_{\text{body}} v r$, places **2 counter-rotating vortices** `1.2 * r` behind body and $\pm 0.7 r$ laterally with core radius `max(minCore, 0.5 * r)`. |
| `triggerShockwave(originM, peakOverpressurePa, positivePhaseDurationS, maxRangeM=80.f, machMultiplier=1.f, perShockExag=1.f)` | Ring-wraps `shockCursor_ % maxShockwaves`; records `simTimeS_` as birth time and `speedOfSoundMps * max(0.25, machMultiplier)` as front speed. |

#### `aero_vortex_field_config.json` Strict Schema (`schema_version = 1`)

| JSON Key | C++ Field | Default | Valid Range | Physical Role |
|---|---|---|---|---|
| `max_vortex_particles` | `maxVortexParticles` | `4096` | `[16, 65536]` | Ring-buffer capacity (`2 * 4096 * 48 B = 384 KiB` GPU ping-pong) |
| `max_shockwaves` | `maxShockwaves` | `32` | `[1, 256]` | Active Friedlander shockwave slot cap (`32 * 48 B = 1.5 KiB`) |
| `air_density_kg_m3` | `airDensityKgM3` | `1.225` | `[0.05, 20.0]` | Sea-level dry air density $\rho_{\text{air}}$ ($\text{kg/m}^3$) |
| `air_kinematic_viscosity_m2_s` | `airKinematicViscosityM2S` | `0.000015` | `[1e-7, 1.0]` | Molecular air kinematic viscosity $\nu_{\text{air}}$ ($\text{m}^2/\text{s}$) |
| `eddy_viscosity_m2_s` | `eddyViscosityM2S` | `0.008` | `[0.0, 2.0]` | Subgrid turbulent eddy viscosity $\nu_{\text{eddy}}$ ($\text{m}^2/\text{s}$) |
| `speed_of_sound_mps` | `speedOfSoundMps` | `343.0` | `[50.0, 2000.0]` | Acoustic Mach 1 speed $c$ ($\text{m/s}$) |
| `min_core_radius_m` | `minCoreRadiusM` | `0.04` | `[0.005, 1.0]` | Minimum Biot-Savart smoothing radius $\sigma_{\min}$ (prevents $1/r^2$ spikes) |
| `max_core_radius_m` | `maxCoreRadiusM` | `2.5` | `[0.05, 25.0]` | Upper cap on Lamb-Oseen viscous core spreading $\sigma_{\max}$ |
| `vortex_stretching_scale` | `vortexStretchingScale` | `1.0` | `[0.0, 5.0]` | Multiplier on $(\boldsymbol{\alpha}_i \cdot \nabla)\mathbf{u}_j$ energy cascade |
| `vortex_decay_rate_per_s` | `vortexDecayRatePerS` | `0.18` | `[0.0, 10.0]` | Exponential circulation dissipation rate $\gamma_{\text{decay}}$ ($\text{s}^{-1}$) |
| `curl_noise_amplitude_mps` | `curlNoiseAmplitudeMps` | `0.35` | `[0.0, 30.0]` | Ambient Bridson curl turbulence peak speed ($\text{m/s}$) |
| `curl_noise_frequency_inv_m` | `curlNoiseFrequencyInvM` | `0.85` | `[0.01, 20.0]` | Fundamental spatial wavenumber $k_1$ ($\text{m}^{-1}$) |
| `curl_noise_time_scale` | `curlNoiseTimeScale` | `0.6` | `[0.0, 10.0]` | Temporal swirl evolution rate |
| `friedlander_decay_b` | `friedlanderDecayB` | `1.6` | `[0.1, 10.0]` | Friedlander exponential tail decay exponent $b$ |
| `shock_reference_radius_m` | `shockReferenceRadiusM` | `1.0` | `[0.05, 20.0]` | Reference distance $r_{\text{ref}}$ where peak pressure equals $p_0$ |
| `sword_shed_circulation_coeff` | `swordShedCirculationCoeff` | `0.42` | `[0.0, 5.0]` | Blade wake shedding circulation coefficient $C_{\text{sword}}$ |
| `body_shed_circulation_coeff` | `bodyShedCirculationCoeff` | `0.28` | `[0.0, 5.0]` | Body/debris wake shedding circulation coefficient $C_{\text{body}}$ |
| `stylize_vortex_gain` | `stylizeVortexGain` | `1.0` | `[0.0, 10.0]` | Artistic gain on vortex swirl during query evaluation (`1.0` = physical) |
| `stylize_shockwave_exaggeration` | `stylizeShockwaveExaggeration` | `1.0` | `[0.0, 10.0]` | Global multiplier on Friedlander peak overpressure |
| `stylize_curl_turbulence_scale` | `stylizeCurlTurbulenceScale` | `1.0` | `[0.0, 10.0]` | Global multiplier on curl-noise velocity amplitude |

---

## 5. Chapter 4 — End-to-End Multi-Physics Coupling Recipes

### 5.1 Unified Combat Frame: Sword Wake + Mach-343 Shockwave -> XPBD Garment/Hair + MPM Wet Mud Footstep

```mermaid
sequenceDiagram
    participant Game as "Character & Combat Controller"
    participant Aero as "AeroVortexField (18C NEON / 40C GPU)"
    participant XPBD as "XpbdSoftBodyCloth (18C NEON)"
    participant MPM as "MpmContinuum (40C Metal GPU)"

    Game->>Aero: "shedSwordWake(tipPrev, tipCurr, hiltCurr, dt) + shedBodyWake(torsoPos, torsoVel, 0.3m)"
    opt "Explosion / Impact Event"
        Game->>Aero: "triggerShockwave(blastOrigin, 15000 Pa, tPos=0.020s, maxRange=100m)"
    end
    Game->>Aero: "Build AeroQueryPoint[] for XPBD cloth & hair particles (pre-allocated buffer)"
    Aero->>Aero: "evaluateBatchCpu(queries, samples, 0) [0 allocs, 4-wide NEON]"
    Aero-->>XPBD: "extAccel[i] = samples[i].totalForceNAndSwirl.xyz * xpbd.invMass(i)"

    par "CPU 18-Core XPBD + GPU 40-Core MPM Concurrency"
        XPBD->>XPBD: "step(1/60s, extAccel, 0) [8 substeps, 1T==18T bit-exact]"
        Aero->>Aero: "stepCpu(1/60s, 0) [or GPU aeroStepVortices ping-pong]"
    and
        Game->>MPM: "Upload boot capsule colliders (stepIndex 0..3)"
        MPM->>MPM: "4x (mpmClearGrid -> mpmP2G -> mpmGridUpdate -> mpmG2P)"
        MPM-->>Game: "Read MpmColliderFeedbackGpu -> reactionImpulseNs() -> foot sinking resistance"
    end
```

```cpp
// Zero-allocation per-frame coupled combat update (pre-allocate queries/samples/extAccel once at init!)
void stepCoupledFrontierFrame(
    AeroVortexFieldSolver& aero,
    XpbdSoftBodyClothSolver& xpbd,
    std::vector<AeroQueryPoint>& queries,
    std::vector<AeroSampleResult>& samples,
    std::vector<XpbdVec3>& extAccel,
    const AeroVec3& swordTipPrev, const AeroVec3& swordTipCurr, const AeroVec3& swordHiltCurr,
    float dtS ) noexcept {

    // 1. Shed sword Karman & tip wake vortices (3 vortices/frame when tip speed >= 1.5 m/s)
    aero.shedSwordWake( swordTipPrev, swordTipCurr, swordHiltCurr, dtS, /*bladeWidth=*/0.05f, /*life=*/1.8f );

    // 2. Pack cloth/hair query points with area, drag C_D, normal & lift C_L (zero heap allocations)
    const size_t nP = xpbd.particleCount();
    for ( uint32_t i = 0u; i < nP; ++i ) {
        const XpbdVec3 p = xpbd.position( i );
        const XpbdVec3 v = xpbd.velocity( i );
        queries[i].posAndAreaM2       = AeroVec4{ p.x, p.y, p.z, 0.0025f };
        queries[i].velAndDragCoeff    = AeroVec4{ v.x, v.y, v.z, 1.15f };
        queries[i].normalAndLiftCoeff = AeroVec4{ 0.f, 1.f, 0.f, 0.75f }; // Replace with vertex normal
        queries[i].spinAndMagnusRad   = AeroVec4{ 0.f, 0.f, 0.f, 0.f };
    }

    // 3. Evaluate Biot-Savart + Bridson curl + Friedlander shockwaves on 18C ARM64 NEON
    aero.evaluateBatchCpu( queries, samples, /*autoThreads=*/0u );

    // 4. Convert forces (N) -> per-particle accelerations (m/s^2) via live wet invMass
    for ( uint32_t i = 0u; i < nP; ++i ) {
        const float invM = xpbd.invMass( i );
        const AeroVec4 f = samples[i].totalForceNAndSwirl;
        extAccel[i] = XpbdVec3{ f.x, f.y, f.z } * invM;
    }

    // 5. Advance 8-substep deterministic XPBD + advance Lagrangian vortex field
    xpbd.step( dtS, extAccel, /*autoThreads=*/0u );
    aero.stepCpu( dtS, /*autoThreads=*/0u );
}
```

> **Rain-Soaked Wetness Bridge:** When `FluidsThermoAndSparseVdb` or weather rainfall wets a character's garment, call `xpbd.setParticleWetness(i, rainWetness01)` directly per frame—no `finalizeTopology()` is required. `invMass_[i]` updates in O(1), automatically increasing garment gravity hang, scaling linear damping by `1 + 2.4 * wet01`, softening dihedral crease stiffness by `1 + 0.45 * wet01`, and attenuating sword-wake aerodynamic acceleration `f * invM` proportionally to absorbed water mass!

---

## 6. Chapter 5 — Apple M5 Max Performance Roofline, VRAM Budgets & UE 5.9 Comparison

All figures below come verbatim from `tests/FrontierPhysicsTest.mm` (lines 1342–1388) verified on Apple Silicon M5 Max (18-Core CPU: 6 Super + 12 Performance Cores; 40-Core Metal GPU).

### 6.1 Memory Footprint vs. Unreal Engine 5.9 Chaos / Niagara

```mermaid
xychart-beta
    title "Frontier Physics Memory Footprint (MiB): OrraMetal vs UE 5.9 Chaos/Niagara (Lower is Better)"
    x-axis ["MLS-MPM (65k, 64^3)", "XPBD (5.2k p, 22k c)", "AeroVortex (4k v, 32 sw)", "TOTAL SUITE"]
    y-axis "Memory Footprint (MiB)" 0 --> 200
    bar [7.01, 0.72, 0.38, 8.11]
    bar [140.0, 18.0, 32.0, 190.0]
```

*(First series = OrraMetal Frontier Physics; Second series = UE 5.9 Chaos/Niagara equivalent workload estimates documented in `FrontierPhysicsTest.mm` lines 1345–1355.)*

| Subsystem | OrraMetal Breakdown | OrraMetal Total | UE 5.9 Equivalent | Ratio |
|---|---|---|---|---|
| **1. `MpmContinuum`** | `65,536 x 48 B` (`3.00 MiB`) + `64^3 x 16 B` (`4.00 MiB`) + `64 x 64 B` mats + `32 x 80 B` colliders + `128 B` params (`6.6 KiB`) | **`7.01 MiB`** | `140.0 MiB` (Niagara Grid3D + 192 B/particle) | **`20.0x` leaner** |
| **2. `XpbdSoftBodyCloth`** | `5,248 x 44 B` (`225.5 KiB`) + `~16k x 20 B` stretch + `~4k x 24 B` bend + `1,024 x 52 B` rods + `~2k x 24 B` rod constraints + `32 x 48 B` muscles + partition metadata | **`0.72 MiB`** | `18.0 MiB` (Chaos Cloth + Groom + ControlRig) | **`25.1x` leaner** |
| **3. `AeroVortexField`** | `2 x 4,096 x 48 B` ping-pong (`384.0 KiB`) + `32 x 48 B` shockwaves (`1.5 KiB`) + `96 B` params | **`0.38 MiB`** (`385.6 KiB`) | `32.0 MiB` (`128x128x64` FP32 Eulerian wind volume) | **`85.0x` leaner** |
| **TOTAL SUITE** | Unified continuum + cloth/hair/muscle + aero/shockwave suite | **`8.11 MiB`** | **`190.0 MiB`** | **`23.4x` leaner** |

### 6.2 Apple M5 Max Measured Frame Latency & CI Verification Gates

```mermaid
xychart-beta
    title "Apple M5 Max Measured Execution Time (ms) per Subsystem Workload"
    x-axis ["MPM 65k Step (40C GPU)", "Aero 32k x 256v (40C GPU)", "XPBD 1-Char 8-Sub (CPU)", "MPM CI Gate (ms)"]
    y-axis "Latency (ms)" 0 --> 1.0
    bar [0.115, 0.274, 0.810, 0.600]
```

| Test Proof (`FrontierPhysicsTest.mm`) | Workload & Metric | Hard CI Assertion Gate |
|---|---|---|
| **1a. MPM Elastic Free-Fall** | 40 substeps, zero damping, `v0=(0.8, -0.4, 0)` | `|meanVx - 0.8| < 0.015`, `|meanVy + 0.4| < 0.015`, `|meanVz - g*t| < 0.02`, 0 NaN |
| **1b. MPM Drucker-Prager Footprint** | Capsule boot (`r=0.16 m`) driven at `-1.6 m/s` into wet mud + 40 settle substeps | Permanent crater depth `> 6.0 cm`, 2-way upward impulse `> +0.05 N*s`, `> 20` contacts |
| **1c. MPM Tait Liquid Spreading** | Liquid column collapsed over 320 substeps | Radial RMS spread `rFinal > 1.45 * rInit` |
| **1d. MPM Brittle Fracture** | Brittle block slammed at `-9.0 m/s` onto floor | `maxDamage > 0.5`, `crackedParticles (D > 0.25) > 50`, 0 NaN |
| **1e. MPM 65,536-Particle GPU Bench** | 4 simultaneous materials (`16,384` each) + 4 colliders on 40C GPU | p50 **`0.115 ms/step`** (gate `< 0.60 ms/substep`), `48 B/particle`, `<= 8 MiB` VRAM |
| **2a. XPBD 200 GPa Steel Cable** | 10-segment structural steel cable over 120 frames | 0 NaN, `< 2 cm` drift |
| **2b–2f. XPBD Physics Proofs** | Anisotropic warp/weft, wet mass/damping/softening, tearing, Cosserat twist buckling, Hill force-length/velocity + belly bulge | All physical inequalities verified (`F_conc < F_iso < F_ecc`, radial bulge expansion, permanent edge rip) |
| **2g. XPBD Determinism & Scaling** | 1-Char (`5,248 p, 22k c`) & 4-Char (`20,992 p, 88k c`), 8 substeps | `std::memcmp == 0` for `1T == Auto == 18T`, `0` steady-state allocs, 1-Char **`~810 us`** (`> 1.8x`), 4-Char `> 3.3x`, `< 48 B/p`, `< 24 B/c` |
| **3a. Aero Biot-Savart + Curl Div-Free** | Z-filament analytical match + vortex ring + Bridson curl central difference | Tangential error `< 1e-4 m/s`, `|div u| / |u| < 1e-3` |
| **3b. Sword Wake -> XPBD Cloth + Magnus** | `13.2 m/s` horizontal sword slash past silk ribbon + `50 rad/s` Magnus spin | Peak swirl `> 0.35 m/s`, hem deflection `> 0.4 cm`, pure orthogonal Magnus `F_y > 1 N` |
| **3c. Mach-343 Friedlander Shockwave** | Probe at `r = 34.3 m` (`t_arrival = 0.1000 s`) | `t=0.095 s`: strictly `0 Pa`; `t=0.101 s`: `dp > +350 Pa`; `t=0.130 s`: suction `dp < -10 Pa` |
| **3d. Aero GPU vs 18C NEON Parity** | `32,768` queries x `256` vortices (16 vortex rings + shockwave) | GPU p50 **`0.274 ms`**, GPU vs CPU `maxErr < 2e-3`, `0` steady-state CPU allocs, `48 B/vortex` |

---

## 7. Chapter 6 — Production Troubleshooting & Live Source-vs-Config Audit

### 7.1 Production Troubleshooting Matrix

| Symptom | Root Cause | Concrete Fix |
|---|---|---|
| **MPM particles explode or turn NaN after editing `MpmMaterialGpu` manually** | Bypassed `makeMpmMaterialFromTraits()` CFL cap ($c_p = \sqrt{E/\rho} > 0.32\,\Delta x / \Delta t$). | Construct materials through `makeMpmMaterialFromTraits()` or reduce `substep_dt_s` so $\Delta t \le 0.32\,\Delta x / \sqrt{E/\rho}$. |
| **MPM collider `reactionImpulseNs()` reads `0` or resets every substep** | Dispatched every substep with `g.stepIndex = 0u`, causing `mpmClearGrid` to wipe `feedback` before the final substep. | Set `g.stepIndex = sub` (`0, 1, 2, 3`) across the substep batch inside the command buffer and read `feedback` once at batch end. |
| **MPM mud footprints spring back instead of staying indented** | Forgot `granularDruckerPrager = true` on `makeMpmMaterialFromTraits()` (leaving `subModeFlags == 0`, snow mode) or left `wetness01 < 0.05` (disabling the Cam-Clay compaction cap). | Pass `MpmModelSnowGranular`, `granularDruckerPrager = true`, and `wetness01 >= 0.25` (or set `MpmParticleGranularDp` on particles). |
| **MPM brittle block fractures too slowly or never shatters** | `makeMpmMaterialFromTraits()` caps `yieldStressPa <= 0.35 * E` (after CFL cap) or `initialJpOrDamage` was left at `1.0f` instead of `0.0f`! | **Critical:** Always pass `initialJpOrDamage = 0.f` in `addBlock()` for `MpmModelBrittle`! Passing default `1.0f` spawns pre-destroyed (`D = 1`) dust! |
| **XPBD `step()` causes unexpected heap allocations or stalls on frame 1** | Topology modified mid-simulation without calling `finalizeTopology()`, or `reserve(cfg)` was not called before adding geometry. | Call `reserve(cfg)` before spawning and `finalizeTopology()` once after topology edits. Use `setParticleWetness()` / `setMuscleActivation()` for zero-alloc runtime changes. |
| **XPBD single massive cloak with `> 64` edges per hub vertex exhibits subtle 18T nondeterminism** | `colorAndReorder` caps colors at `kMaxColorWaves = 64u`; hub vertex degree $\ge 64$ overflows into wave `63`. | Keep vertex valence `< 64` (standard triangulated/quad cloth has valence `6–8`) or split extreme star hubs into welded kinematic anchors. |
| **XPBD `setMuscleActivation()` activates the wrong muscle after `finalizeTopology()`** | Cached raw index into `muscles_` vector instead of the ID returned by `addHillMuscle()`. | Always store the `uint32_t` ID returned by `addHillMuscle()` and pass it to `setMuscleActivation(id, a)`, which remaps through `muscleIdToSlot_`. |
| **AeroVortex shockwave never arrives at probe** | `simTimeS` was not advanced (forgot `stepCpu(dt)` or `setSimTime()`), or probe distance exceeds `maxRangeM` (`80 m` default). | Advance `stepCpu(dt)` or update `AeroFieldParams::simTimeS` monotonically each frame; check `r <= maxRangeM`. |
| **AeroVortex `stepCpu()` slows down when `maxVortexParticles = 4096` but only `30` vortices are active** | `stepCpu()` loops `j` over full `cap = vortices_.size()` instead of compacted `activeVortexCount_`. | Size `max_vortex_particles` to the real scene budget (e.g., `256–1024` for CPU stepping) or run `aeroStepVortices` on the 40-core Metal GPU. |

---

### 7.2 Live Source-vs-Config & Implementation Discrepancy Audit Log

Every finding below was verified directly against live disk files during manual authorship (no engine files were modified):

1. **`MpmContinuum` — Unwired `pic_flip_blend` Config Key:**
   - `Engine/Config/Physics/Frontier/mpm_continuum_config.json` (line 17) and `MpmContinuumConfig::fromConfig()` (`MpmContinuum.hpp` line 67) strictly require and parse `pic_flip_blend` (`default = 0.0`, range `[0.0, 1.0]`).
   - However, `MpmGridParams` (`MpmContinuum.h` lines 97–131) contains no `picFlipBlend` field and `mpmG2P` (`MpmContinuum.metal` lines 256–329) performs pure MLS-MPM/APIC transfer exclusively. Setting `pic_flip_blend > 0` in JSON currently has **zero runtime effect**.
2. **`MpmContinuum` — Unused `MpmMaterialGpu::damageThresholdStrain` Field:**
   - `MpmMaterialGpu` (`MpmContinuum.h` line 72) reserves 4 bytes at offset `+56` for `float damageThresholdStrain`, initialized to `0.01f` in `makeMpmMaterialFromTraits()` (`MpmContinuum.hpp` line 152).
   - `mpmApplyPlasticityAndStress()` (`MpmContinuum.h` lines 788–818) never reads `mat.damageThresholdStrain`; brittle damage triggers exclusively when `eqStress > yieldStressPa`.
3. **`MpmContinuum` — CFL Constant Comment vs. Code (`0.35` vs `0.32`):**
   - `MpmContinuum.hpp` line 128 comment states `c_p = sqrt(E/rho) <= 0.35 * dx / dt`, while line 130 computes `const float cflSpeed = 0.32f * cfg.gridDxM / std::max(1.e-5f, cfg.substepDtS)`. The tighter `0.32f` value is live.
4. **`MpmContinuum` — Constitutive Terminology vs. Shorthand:**
   - Model `0` (`MpmModelElastic`) implements **Fixed-Corotated** hyperelasticity (not Neo-Hookean). Model `1` (`MpmModelSnowGranular`) multiplexes **Stomakhin Snow** and **Klár Drucker-Prager + Cam-Clay**. Model `2` (`MpmModelBrittle`) implements **von Mises/Rankine yield + quadratic phase-field damage** (brittle fracture rather than ductile clay/metal plasticity). Model `3` (`MpmModelLiquid`) implements **Tait EOS weakly compressible liquid**.
5. **`XpbdSoftBodyCloth` — Unwired `default_tear_strain` Config Key:**
   - `Engine/Config/Physics/Frontier/xpbd_soft_body_cloth_config.json` (line 12) and `XpbdSoftBodyClothConfig::fromConfig()` (`XpbdSoftBodyCloth.hpp` line 82) strictly parse `default_tear_strain` (`default = 0.35`, range `[0.0, 10.0]`).
   - Neither `addStretchConstraint()` (default `tearStrain = 0.f`) nor `addAnisotropicTextileGrid()` (lines 967–972, deriving tear strain from `sqrt(2 * tearThresholdJm2 / warpStiffnessNm)`) reads `cfg_.defaultTearStrain`.
6. **`XpbdSoftBodyCloth` — `XpbdRodBendTwist` Comment vs. Implementation Formula:**
   - Struct field comments (`XpbdSoftBodyCloth.hpp` lines 152–153) write `alpha_bend = L_bar / (E * I)` and `alpha_twist = L_bar / (G * J)`.
   - Live `addCosseratRod()` (lines 1062–1064) computes `1.f / (youngsModulusPa * inertiaI * avgL)` and `1.f / (shearG * polarJ * avgL)`, which is dimensionally consistent with the discrete Darboux energy $U = \frac{1}{2}(EI\,\bar{L})\|\boldsymbol{\Omega}-\boldsymbol{\Omega}_0\|^2$ and `solveRodBendTwistOne()` (`wDiag = wqSum / avgL^2`).
7. **`XpbdSoftBodyCloth` — Header Comment vs. Live Parallel Primitive:**
   - Header banner (`XpbdSoftBodyCloth.hpp` line 15) references `AllCoreTeam::dispatchWaves()`, whereas live `step()` uses `AllCoreTeam::parallelForDeterministic()` (Path A) and single-launch `AllCoreTeam::run()` + `FutexBarrier(nw, 80)` (Path B).
8. **`XpbdSoftBodyCloth` — Path B Hill Muscle `bellyAxisRef` Coloring Edge Case:**
   - Path A Union-Find (`XpbdSoftBodyCloth.hpp` lines 1156–1162) unions `i0`, `i1`, `bellyParticle`, and `bellyAxisRef`. Path B `colorAndReorder` (lines 1337–1345) colors only `i0`, `i1`, and `bellyParticle`. If a dynamic particle that is written as `i0`/`i1` by muscle B is simultaneously referenced as `bellyAxisRef` by muscle A in the same color wave under Path B, muscle A could read a concurrently updated `bellyAxisRef` position. Using pinned skeleton bone particles (`invMass == 0`) for `bellyAxisRef` avoids this completely.
9. **`AeroVortexField` — `stylizeVortexGain` Applied in Evaluation Only & `stepCpu()` Scan Scope:**
   - Both `aeroEvaluateField` (`AeroVortexField.metal` line 65) and `evaluatePointCpu()` (`AeroVortexField.hpp` line 353) multiply query swirl by `stylizeVortexGain`, whereas `aeroStepVortices` and `stepCpu()` deliberately omit `stylizeVortexGain` from vortex-to-vortex mutual advection so artistic force exaggeration does not destabilize vortex trajectories.
   - `AeroVortexFieldSolver::stepCpu()` (`AeroVortexField.hpp` line 435) iterates inner loop `j` over full `cap = vortices_.size()` in AoS layout rather than the compacted `activeVortexCount_` SoA arrays built by `rebuildNeonSoa()`.

---

## Appendix A — `MpmContinuum` 48-Byte Bit-Packing Precision Proofs & Worked Constitutive Walkthroughs

### A.1 Quantization Error Bounds of the 48-Byte SoA Representation (`packParticle48` / `unpackParticle48`)

`MpmContinuum.h` (lines 356–508) shrinks an unpacked `MpmParticleUnpacked` (`120 B`) down to **48.0 bytes** (`3 x uint4`) without sacrificing elastic precision or rotational invariance. Every encoder uses explicit rounding (`mRound`) and shared-exponent scaling:

| Field | Unpacked Type | Packed Format | Dynamic Range | Worst-Case Step / Error | Verified CI Tolerance (`FrontierPhysicsTest.mm` lines 380–385) |
|---|---|---|---|---|---|
| `pos.x/y/z` | `3 x float32` (12 B) | `3 x unorm24` in `[origin, origin+extent]` | `0 .. extent` (`3.2 m` default) | `extent / 16,777,215 = 0.191 um` (`0.095 um` max err) | `< 1.0e-5 m` (`10 um`) |
| `vel.x/y/z` | `3 x float32` (12 B) | `3 x float24` (IEEE-754 FP32 top 24 bits, round-to-nearest) | `±3.4e38` (full FP32 exponent, 15-bit mantissa) | `2^-16 ≈ 1.53e-5` relative | `< 1.0e-3 m/s` (at `12.8 m/s` norm) |
| `dF = F - I` | `9 x float32` (36 B) | `3 x Row11E6`: 3x 11-bit signed (`[-1023..+1023]`) + 6-bit shared exp (`[-31..+31]`) | `1e-9 .. 2^31` per row | `~4.88e-4` relative to row max (`~10-bit` FP16 equiv.) | Frobenius `< 5.0e-3` |
| `C` (APIC) | `9 x float32` (36 B) | `3 x Row9E5`: 3x 9-bit signed (`[-255..+255]`) + 5-bit shared exp (`[-15..+15]`) | `1e-6 .. 2^15` per row | `~1.96e-3` relative to row max | Frobenius `< 5.0e-2` |
| `jpOrDamage` | `float32` (4 B) | IEEE-754 binary16 (`f32ToHalfBits`, split lo/hi bytes across `s0.z/w`) | `±65,504`, subnormal `6e-8` | `2^-11 ≈ 4.88e-4` relative | `< 2.0e-3` |
| `materialId` | `uint32_t` (4 B) | `uint8_t` in `s0.x[31:24]` | `0 .. 255` | Exact (`0` error) | Exact equality |
| `flags` | `uint32_t` (4 B) | `uint3` in `s0.y[26:24]` | `0 .. 7` (`Active`, `GranularDp`, `Sticky`) | Exact (`0` error) | Exact equality |

**Why Storing $\Delta\mathbf{F} = \mathbf{F} - \mathbf{I}$ Matters:** Under small elastic strains ($\|\mathbf{F} - \mathbf{I}\| \sim 10^{-4}$), packing $\mathbf{F}$ directly wastes all 10 mantissa bits encoding the diagonal `1.0`, truncating $10^{-4}$ strains to zero (`0.00097` step). Subtracting $\mathbf{I}$ first shifts the shared 6-bit row exponent down to $e = -13$, preserving `10` full bits of elastic strain precision all the way down to $10^{-9}$—eliminating "elastic locking" on stiff low-strain blocks!

**Bit-Exact CPU-to-GPU Half Conversion:** On Metal (`__METAL_VERSION__`), `f32ToHalfBits` uses hardware `as_type<uint16_t>(half(x))`. On CPU, lines 249–282 implement exact IEEE-754 binary16 round-to-nearest conversion with overflow clamping to `0x7BFF` (`65504.0`, never promoting large values to `Inf`) and full subnormal support (`std::ldexp(mant, -24)`).

### A.2 Worked Numerical Constitutive Walkthroughs

#### Example 1 — Drucker-Prager Wet Mud Return Map (`matWetMud`, $\phi = 32^\circ$, $w = 0.65$, $c_0 = 0.002$)
1. **Material Setup:** $\alpha_{\text{DP,dry}} = \sqrt{2/3}\cdot\frac{2\sin 32^\circ}{3 - \sin 32^\circ} = 0.8165 \cdot \frac{1.0598}{2.4701} = 0.3503$. With wetness $w = 0.65$:
   - Lubricated friction slope: $\alpha_{\text{DP}} = 0.3503 \cdot (1 - 0.55 \times 0.65) = 0.2251$.
   - Capillary cohesion cap: $c_{\text{coh}} = 0.002 \cdot (1 + 0.6 \times 0.65) = 0.00278$.
   - Cam-Clay pore-collapse cap (`makeMpmMaterialFromTraits` line 161): $\theta_c = 0.025 \cdot (0.5 + 0.5 \times 0.65) = 0.020625$, giving $\bar{\epsilon}_{\min} = -0.020625 / 3 = -0.006875$.
2. **Boot Compression Step:** Suppose a boot compresses a mud particle vertically to singular values $\boldsymbol{\sigma} = (1.03, 1.03, 0.91)^T$:
   - Hencky log strain: $\boldsymbol{\epsilon} = (+0.02956, +0.02956, -0.09431)^T$, $\mathrm{tr}(\boldsymbol{\epsilon}) = -0.03519 \le c_{\text{coh}}$ (compressive regime).
   - Mean & deviatoric split: $\bar{\epsilon} = -0.01173$, $\hat{\boldsymbol{\epsilon}} = (+0.04129, +0.04129, -0.08258)^T$, $\|\hat{\boldsymbol{\epsilon}}\|_2 = 0.10114$.
   - Yield cone multiplier (with $\mu = 1.8\times 10^4$, $\lambda = 2.4\times 10^4$, so $(3\lambda+2\mu)/(2\mu) = 3.0$):
     $$\delta\gamma = 0.10114 + 3.0 \times 0.2251 \times (-0.03519 - 0.00278) = 0.10114 - 0.02564 = +0.07550 > 0$$
   - Deviatoric projection shrinks shear back onto the yield cone by factor $1 - 0.07550 / 0.10114 = 0.2535$: $\hat{\boldsymbol{\epsilon}}_{\text{new}} = (+0.01047, +0.01047, -0.02094)^T$.
   - Cam-Clay cap check: $\bar{\epsilon} = -0.01173 < \bar{\epsilon}_{\min} = -0.006875$ triggers permanent pore collapse: $J_p \leftarrow J_p\,e^{3(-0.01173 + 0.006875)} = 0.9855\,J_p$, clamping $\bar{\epsilon} \leftarrow -0.006875$.
   - Reconstructed $\mathbf{F}$ holds the permanent indentation permanently once the boot lifts!

#### Example 2 — Brittle Impact Damage Evolution (`matBrittle`, $\sigma_y = 3,500\text{ Pa}$, $r_{\text{soft}} = 4.5$)
- During `-9.0 m/s` floor impact, shear + tensile stress reaches $\sigma_{\text{eq}} = 14,000\text{ Pa}$ (`over = (14000 - 3500)/3500 = 3.0`).
- At $\Delta t = 0.001\text{ s}$, `max(0.05, dtS * 120.0) = 0.12`, so a single substep increases damage by $\Delta D = 3.0 \times 4.5 \times 1.0 \times 0.12 = 1.62 \to D = 1.0$ (instantaneous fracture!).
- Quadratic degradation drops shear and tensile stress to $g(1.0) = 10^{-4}$ while keeping compressive mean stress $\bar{\sigma} < 0$ at `100%`, and relaxes $\mathbf{F} \leftarrow 0.65\mathbf{F} + 0.35\mathbf{R}$ per substep so cracked rubble separates cleanly without imploding!

---

## Appendix B — `MpmContinuum` Apple M5 Max Roofline & Production Metal Command-Buffer Blueprint

### B.1 Substep Bandwidth & Arithmetic Intensity Breakdown (`65,536` Particles, `64^3` Grid)

| Pass | Kernel | Global Memory Read | Global Memory Write | Total Traffic / Substep | Bottleneck Class |
|---|---|---|---|---|---|
| **Pass 0** | `mpmClearGrid` | `0 B` | `262,144 x 16 B` (`4.00 MiB`) + `512 B` feedback | `4.00 MiB` | Memory write bandwidth |
| **Pass 1** | `mpmP2G` | `65,536 x 48 B` (`3.00 MiB`) + `64 B` mat cache | `~32k x 48 B` repack (`1.5 MiB`) + `27 x 65k` L2 atomics | `~4.5 MiB` DRAM + L2 atomic hits | L2 atomic coalescing + SVD ALU |
| **Pass 2** | `mpmGridUpdate` | `4.00 MiB` `int4` grid (in-place) + `256 B` colliders | `4.00 MiB` `float4` grid (same buffer!) | `8.00 MiB` | Memory bandwidth (in-place halves footprint) |
| **Pass 3** | `mpmG2P` | `3.00 MiB` particles + cached `float4` grid reads (`~4 MiB` L2) | `3.00 MiB` repacked particles | `~6.0 MiB` DRAM | Memory bandwidth |
| **TOTAL** | **1 Full Substep** | — | — | **`~22.5 MiB` effective DRAM** | **`0.115 ms`** on M5 Max (`~195 GB/s` eff., well below peak `>500 GB/s`) |

Notice why `bufGrid` MUST be allocated with **`MTLResourceStorageModePrivate`** (`FrontierPhysicsTest.mm` line 199): the CPU never touches the `4.00 MiB` Eulerian grid, so `Private` storage unlocks Apple Silicon GPU-internal compression and optimal SLC caching! Meanwhile `bufS0/S1/S2`, `bufMats`, `bufCols`, and `bufFeedback` use `MTLResourceStorageModeShared` for zero-copy UMA staging and instant `reactionImpulseNs()` readback after `waitUntilCompleted`.

### B.2 Production Metal Substep-Batch Encoding Blueprint

```objc
// Encode N substeps inside ONE MTLCommandBuffer with zero inter-substep CPU synchronization!
// Mirrors MpmGpuRunner::runSubsteps() in tests/FrontierPhysicsTest.mm (lines 246..303).
void encodeMpmSubstepBatch( id<MTLCommandBuffer> cmd,
                            id<MTLComputePipelineState> pClear,
                            id<MTLComputePipelineState> pP2G,
                            id<MTLComputePipelineState> pGrid,
                            id<MTLComputePipelineState> pG2P,
                            id<MTLBuffer> bufS0, id<MTLBuffer> bufS1, id<MTLBuffer> bufS2,
                            id<MTLBuffer> bufGridPrivate,
                            id<MTLBuffer> bufMats, id<MTLBuffer> bufCols, id<MTLBuffer> bufFeedback,
                            MpmGridParams g, uint32_t substeps ) {
    id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
    const NSUInteger totalNodes = NSUInteger( g.dimX ) * g.dimY * g.dimZ;
    const NSUInteger clearThreads = std::max<NSUInteger>( totalNodes, g.colliderCount );
    const MTLSize tg1d = MTLSizeMake( 256, 1, 1 );
    const MTLSize tg3d = MTLSizeMake( 8, 8, 4 );

    for ( uint32_t s = 0u; s < substeps; ++s ) {
        g.stepIndex = s; // 0 clears feedback; 1..substeps-1 accumulates Newton's-3rd-law impulse!

        [enc setComputePipelineState:pClear];
        [enc setBuffer:bufGridPrivate offset:0 atIndex:0];
        [enc setBuffer:bufFeedback    offset:0 atIndex:1];
        [enc setBytes:&g length:sizeof( g ) atIndex:2];
        [enc dispatchThreads:MTLSizeMake( clearThreads, 1, 1 ) threadsPerThreadgroup:tg1d];

        if ( g.particleCount > 0u ) {
            [enc setComputePipelineState:pP2G];
            [enc setBuffer:bufS0          offset:0 atIndex:0];
            [enc setBuffer:bufS1          offset:0 atIndex:1];
            [enc setBuffer:bufS2          offset:0 atIndex:2];
            [enc setBuffer:bufGridPrivate offset:0 atIndex:3];
            [enc setBuffer:bufMats        offset:0 atIndex:4];
            [enc setBytes:&g length:sizeof( g ) atIndex:5];
            [enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 ) threadsPerThreadgroup:tg1d];
        }

        [enc setComputePipelineState:pGrid];
        [enc setBuffer:bufGridPrivate offset:0 atIndex:0];
        [enc setBuffer:bufCols        offset:0 atIndex:1];
        [enc setBuffer:bufFeedback    offset:0 atIndex:2];
        [enc setBytes:&g length:sizeof( g ) atIndex:3];
        [enc dispatchThreads:MTLSizeMake( g.dimX, g.dimY, g.dimZ ) threadsPerThreadgroup:tg3d];

        if ( g.particleCount > 0u ) {
            [enc setComputePipelineState:pG2P];
            [enc setBuffer:bufS0          offset:0 atIndex:0];
            [enc setBuffer:bufS1          offset:0 atIndex:1];
            [enc setBuffer:bufS2          offset:0 atIndex:2];
            [enc setBuffer:bufGridPrivate offset:0 atIndex:3];
            [enc setBuffer:bufMats        offset:0 atIndex:4];
            [enc setBytes:&g length:sizeof( g ) atIndex:5];
            [enc dispatchThreads:MTLSizeMake( g.particleCount, 1, 1 ) threadsPerThreadgroup:tg1d];
        }
    }
    [enc endEncoding];
}
```

---

## Appendix C — `XpbdSoftBodyCloth` ARM64 NEON Kernel Dissection & Material Calibration Reference

### C.1 128-Byte Cache-Line Slicing & ARM64 NEON Vector Loops (`XpbdSoftBodyCloth.hpp` lines 1551–1733)

Apple Silicon CPU cores use **128-byte L1D/L2 cache lines** (`32 x float32`). In Path B (`step()`), particle work is divided across `active` workers strictly in multiples of `32` floats:

```cpp
const size_t pBlocks = ( nP + 31u ) >> 5u;
const size_t pStart  = std::min( nP, ( ( pBlocks * workerId ) / active ) << 5u );
const size_t pEnd    = std::min( nP, ( ( pBlocks * ( workerId + 1u ) ) / active ) << 5u );
```

This guarantees:
1. **Zero False Sharing:** No two cores ever write to the same 128-byte cache line during `predict` or `velUpdate`.
2. **Exact NEON-Width Alignment:** Because `32` is an exact multiple of `4`, every non-trailing worker processes `100%` of its slice inside the 4-wide ARM64 NEON loop without diverging into scalar tail instructions, preserving exact `1T == 6T == 18T` IEEE-754 rounding (`vfmaq_f32` fused multiply-add runs identically on the exact same particle indices regardless of `active`!).

| NEON Fast Path | Activation Condition | Core Vector Intrinsics Used | Fallback Path |
|---|---|---|---|
| **Predict Loop** (lines 1591–1633) | `#if defined(__aarch64__) && !hasExt` | `vld1q_f32`, `vcgtq_f32` (dynamic mask `invMass > 0`), `vandq_u32` (unpack wetness `unorm16`), `vcvtq_f32_u32`, `vfmaq_f32` (wet damp + gravity + pos predict), `vbslq_f32` (branchless pinned-node mask) | Scalar loop when `extAccel` span is provided (adds `extAccel[i] * flutterGain`) |
| **Floor + Velocity Update Loop** (lines 1702–1732) | `#if defined(__aarch64__) && !hasSpheres` | `vcltq_f32` (`pz < floorZ`), `vandq_u32`, `vbslq_f32` (branchless floor clamp + tangential friction slip `ox + (px-ox)*(1-fric)`), `vmulq_f32` (`(p - prev) * invH`) | Scalar loop when sphere colliders are present (`!colliders_.empty()`) |

### C.2 Physical Material Calibration Reference Table (Textiles, Cosserat Rods & Hill Muscles)

All values below are verified against `MaterialTraits.hpp` and `tests/FrontierPhysicsTest.mm` (Proofs 2a–2g):

| Archetype | Subsystem Call | Physical Parameters | Resulting Compliance / Behavior |
|---|---|---|---|
| **Silk Ribbon / Cape** | `addAnisotropicTextileGrid` | `arealMass=0.09–0.10 kg/m^2`, `warp=weft=600–900 N/m`, `bias=250–300 N/m`, `bend=0.008–0.01 N*m`, `wetUptake=1.2` | Crisp flutter under sword wakes; clean tearing at `12%` strain |
| **Heavy Wool Coat** | `addAnisotropicTextileGrid` | `arealMass=0.45 kg/m^2`, `warp=18 N/m`, `weft=16 N/m`, `bias=10 N/m`, `bend=0.02 N*m`, `wetUptake=2.0` | Soaked mass triples (`1 + 2.0 = 3x`), wet sag increases markedly, `3.4x` wet damping |
| **Anisotropic Linen / Canvas** | `addAnisotropicTextileGrid` | `arealMass=0.25 kg/m^2`, `warp=5000 N/m`, `weft=250 N/m`, `bias=400 N/m`, `bend=0.05 N*m` | Weft elongates `> 3x` more than warp under equal tension |
| **Human Hair Strand (Curly)** | `addCosseratRod` | `r=0.0015 m`, `rho=1320 kg/m^3`, `E=3e8 Pa`, `nu=0.35`, `restDarboux={1.5, 0, 0.5} rad/m` | Natural 3D curl recovery + bend-twist bounce under wind wakes |
| **Thick Hemp Rope / Braid** | `addCosseratRod` | `r=0.004 m`, `rho=1300 kg/m^3`, `E=2.5e7 Pa`, `nu=0.35`, `restDarboux={0,0,0}` | Linear torsional twist propagation (`90 deg` tip -> `~49 deg` mid-rod) |
| **Structural Steel Cable** | `addStretchConstraint` + `xpbdAxialCompliance` | `r=0.002 m` (`A=1.257e-5 m^2`), `E=200e9 Pa`, `L0=0.10 m` -> `alpha = 3.98e-8 m/N` | Unconditionally stable (`0` NaN, `< 2 cm` drift over 120 frames at `8` substeps) |
| **Skeletal Biceps / Deltoid** | `addHillMuscle` | `L0=0.25 m`, `Lt=0.05 m`, `F_max=280–500 N`, `v_max=2.5 m/s`, `cosPhi=1.0`, `restBellyR=0.04 m` | Peaks at `L0`; concentric weakens, eccentric enhances `-> 1.4x`; radial belly expands `> 8%` |

---

## Appendix D — `AeroVortexField` Roofline Analysis & Mach-343 Friedlander Blast Table

### D.1 GPU Threadgroup Tiling vs. 18-Core ARM64 NEON SoA Arithmetic Analysis

For the benchmark workload (`Q = 32,768` queries x `V = 256` active vortices = `8,388,608` Biot-Savart pair interactions):
- **Without TG SRAM Tiling:** Each thread reads `256 x 48 B = 12 KiB` -> `384 MiB` total DRAM reads per dispatch!
- **With `kAeroTileSize = 64` TG SRAM Tiling (`AeroVortexField.metal` lines 26–60):** Each `128`-thread threadgroup loads `64 x 48 B = 3,072 B` once per tile (`4` tiles total = `12 KiB` per TG across `256` TGs = **`3.0 MiB`** total vortex reads = **`128x` DRAM read reduction** across a 128-thread TG, or `64x` per 64-thread step TG!).
- **FLOPs & Compute Utilization:** Each Biot-Savart pair executes `~22 FLOPs` (`3 sub + 3 fma + rsqrt + 2 mul + 6 cross + 3 fma`), totaling `184.5 MFLOPs` + `32k` Bridson curl & shock evaluations (`~20 MFLOPs`) = **`~205 MFLOPs`** in `0.274 ms` (`~0.75 TFLOP/s` sustained including full `AeroQueryPoint` 64 B reads and `AeroSampleResult` 32 B writes = `3.0 MiB` query/result traffic).
- **18-Core ARM64 NEON CPU Path (`evaluatePointCpu` lines 311–343):** Packs active vortices into 7 contiguous `float` SoA arrays (`28 B/vortex`, `7.0 KiB` total for 256 vortices — fits **100% inside each core's private L1D cache!**), processing 4 vortices per NEON iteration using `vfmaq_f32` / `vfmsq_f32` / `vsqrtq_f32` + single horizontal `vaddvq_f32` reduction at loop exit.

### D.2 Worked Mach-343 Friedlander Shockwave Propagation Reference (`p0 = 15,000 Pa`, `r_ref = 1.0 m`, `t_+ = 0.020 s`, `b = 1.6`, `c = 343 m/s`)

Exact analytical values produced by `evalFriedlanderShockwave()` (`AeroVortexField.h` lines 224–266, `rho = 1.225 kg/m^3`, acoustic impedance $Z = \rho c = 420.175\text{ Pa}\cdot\text{s/m}$):

| Distance $r$ | Causal Arrival $t_a = r/c$ | Peak Overpressure $p_s(r)$ | Peak Blast Wind $u_{\text{peak}} = p_s / Z$ | Zero Crossing ($u = 1$) | Peak Suction ($u = 1 + 1/b = 1.625$) | Expiry ($u = 12$) |
|---|---|---|---|---|---|---|
| `1.0 m` (`r_ref`) | `2.92 ms` | `+15,000 Pa` | `+35.70 m/s` | `22.92 ms` | `-696.7 Pa` (`-1.66 m/s`) | `242.9 ms` |
| `5.0 m` | `14.58 ms` | `+3,000 Pa` | `+7.14 m/s` | `34.58 ms` | `-139.3 Pa` (`-0.33 m/s`) | `254.6 ms` |
| `15.0 m` | `43.73 ms` | `+1,000 Pa` | `+2.38 m/s` | `63.73 ms` | `-46.4 Pa` (`-0.11 m/s`) | `283.7 ms` |
| `34.3 m` (Proof 3c) | `100.00 ms` | `+437.3 Pa` | `+1.04 m/s` | `120.00 ms` | `-20.3 Pa` (`-0.048 m/s`) | `340.0 ms` |
| `80.0 m` (Default `maxRange`) | `233.24 ms` | `+187.5 Pa` | `+0.45 m/s` | `253.24 ms` | `-8.7 Pa` (`-0.021 m/s`) | `473.2 ms` |

---

## Appendix E — Complete Verification Suite Cross-Reference (`tests/FrontierPhysicsTest.mm`)

Use this index when modifying any Frontier physics header, shader, or JSON config to verify zero regressions:

| Suite ID | Target Subsystem | Exact Line Range (`FrontierPhysicsTest.mm`) | Key Invariant Verified |
|---|---|---|---|
| **0** | All 3 Config Schemas | Lines `309–328` | Strict load of all 3 `*_config.json` + loud rejection of unknown `typo_key` |
| **1a** | `MpmContinuum` SVD & Elastic | Lines `343–459` | 3x3 SVD (`err < 1e-4`, `det U = det V = +1`), 48 B pack roundtrip, elastic ballistic momentum |
| **1b** | `MpmContinuum` Drucker-Prager | Lines `461–522` | Wet mud permanent 3D boot crater `> 6 cm` + 2-way reaction impulse `> +0.05 N*s` |
| **1c** | `MpmContinuum` Tait Liquid | Lines `524–551` | Liquid column radial spreading `rFinal > 1.45 * rInit` over 320 substeps |
| **1d** | `MpmContinuum` Brittle Damage | Lines `553–578` | `-9 m/s` floor slam fractures `> 50` particles (`maxDamage > 0.5`, 0 NaN) |
| **1e** | `MpmContinuum` 40C GPU Bench | Lines `580–636` | `65,536` 4-material particles + 4 colliders: p50 `< 0.60 ms` (`0.115 ms`), `7.01 MiB` |
| **2a–2d** | `XpbdSoftBodyCloth` Textiles | Lines `653–753` | `200 GPa` steel stability (`< 2 cm` drift), `> 3x` weft/warp ratio, wet sag, permanent tearing |
| **2e–2f** | `XpbdSoftBodyCloth` Rods & Hill | Lines `755–853` | Cosserat `90 deg` twist propagation + unit quats; Hill $f_L$ peak, $f_V$ asymmetry, `> 8%` bulge |
| **2g** | `XpbdSoftBodyCloth` 18C Scaling | Lines `855–1010` | `1T == Auto == 18T` `memcmp == 0`, `0` steady-state allocs, 1-Char `> 1.8x`, 4-Char `> 3.3x` |
| **3a–3c** | `AeroVortexField` Physics | Lines `1026–1191` | Analytical Biot-Savart + `|div u|/|u| < 1e-3`, sword wake -> XPBD cloth + Magnus, Mach-343 Friedlander |
| **3d** | `AeroVortexField` GPU/CPU Parity | Lines `1193–1315` | `32k x 256v` GPU p50 `0.274 ms`, GPU vs 18C NEON `maxErr < 2e-3`, `0` CPU allocs, `385.6 KiB` |
| **Scorecard** | Full Suite vs UE 5.9 | Lines `1342–1388` | Total `8.11 MiB` vs UE 5.9 `190.0 MiB` (`23.4x` leaner, hard gate `>= 10.0x`) |

---

## Appendix F — Complete API & Shared Kernel Symbol Cross-Reference

### F.1 Unified Frontier Physics Architecture Class & ABI Map

```mermaid
classDiagram
    class MpmParticleBatch {
        +vector~MpmUint4~ stream0
        +vector~MpmUint4~ stream1
        +vector~MpmUint4~ stream2
        +reserve(cap) void
        +resize(count) void
        +clear() void
        +size() size_t
        +byteSize() size_t
        +pushParticle(p, g) void
        +unpack(i, g) MpmParticleUnpacked
        +addBlock(minM, maxM, spacingM, matId, vel, g, flags, jp) void
    }

    class MpmGridParams {
        +uint32_t dimX, dimY, dimZ
        +uint32_t particleCount, colliderCount, materialCount
        +uint32_t boundaryMargin, stepIndex
        +float originX, originY, originZ, dxM, dtS
        +float massFixedScale, momFixedScale
        +float stylizeSplashGain, stylizeFractureGain
    }

    class XpbdSoftBodyClothSolver {
        +reserve(cfg) void
        +clear() void
        +addParticle(posM, massKg, velMps, wetness01) uint32_t
        +setParticleWetness(i, wetness01) void
        +addAnisotropicTextileGrid(...) uint32_t
        +addCosseratRod(...) pair~uint32_t,uint32_t~
        +addHillMuscle(muscle) uint32_t
        +setMuscleActivation(muscleId, activation01) void
        +setColliders(cols) void
        +finalizeTopology() void
        +step(frameDtS, extAccel, requestedThreads) void
        +memoryFootprint() XpbdMemoryFootprint
    }

    class AeroVortexFieldSolver {
        +init(cfg) void
        +clear() void
        +setAmbientWind(windMps) void
        +emitVortex(posM, strengthM3S, coreRadiusM, lifetimeS) uint32_t
        +emitVortexRing(...) void
        +shedSwordWake(tipPrev, tipCurr, hiltCurr, dtS, width, life) void
        +shedBodyWake(posM, velMps, radiusM, life) void
        +triggerShockwave(originM, p0Pa, tPosS, maxRange, machMult, exag) uint32_t
        +makeGpuParams(dtS, queryCount) AeroFieldParams
        +evaluatePointCpu(q) AeroSampleResult
        +evaluateBatchCpu(queries, results, threads) void
        +stepCpu(dtS, threads) void
        +memoryFootprint() AeroMemoryFootprint
    }

    MpmParticleBatch ..> MpmGridParams : "bit-exact 48B pack/unpack"
    AeroVortexFieldSolver ..> XpbdSoftBodyClothSolver : "feeds AeroSampleResult forces -> extAccel"
```

### F.2 Exhaustive Symbol Reference — `MpmContinuum.{h,hpp}`

| Symbol (`engine::physics::frontier` / `::detail`) | Location | Targets | Purpose & Signature Notes |
|---|---|---|---|
| `MpmConstitutiveModel` | `MpmContinuum.h:34` | CPU & MSL | `MpmModelElastic=0`, `MpmModelSnowGranular=1`, `MpmModelBrittle=2`, `MpmModelLiquid=3` |
| `MpmColliderType` | `MpmContinuum.h:41` | CPU & MSL | `MpmColliderSphere=0`, `MpmColliderCapsule=1`, `MpmColliderPlane=2` |
| `MpmParticleFlagBits` | `MpmContinuum.h:48` | CPU & MSL | `Inactive=0`, `Active=1<<0`, `GranularDp=1<<1`, `Sticky=1<<2` |
| `mpmIdentity / mpmZero / mpmMatRow / mpmFromRows` | `MpmContinuum.h:286–304` | CPU & MSL | Column-major 3x3 matrix constructors and row accessors |
| `mpmMulVec / mpmMul / mpmTranspose / mpmAdd / mpmSub / mpmScale / mpmOuter` | `MpmContinuum.h:306–333` | CPU & MSL | Portable 3x3 linear algebra primitives |
| `mpmTrace / mpmDet / mpmFrobNormSq` | `MpmContinuum.h:335–346` | CPU & MSL | Scalar invariants (`tr(M)`, `det(M)`, `||M||_F^2`) |
| `packFloat24 / unpackFloat24` | `MpmContinuum.h:356–365` | CPU & MSL | IEEE-754 FP32 top-24-bit round-to-nearest encoder/decoder |
| `packPos24 / unpackPos24` | `MpmContinuum.h:367–374` | CPU & MSL | Domain-normalized 24-bit position quantization (`0..16,777,215`) |
| `packRow11E6 / unpackRow11E6` | `MpmContinuum.h:377–415` | CPU & MSL | Shared 6-bit exponent + 3x11-bit signed mantissas for `dF = F - I` |
| `packRow9E5 / unpackRow9E5` | `MpmContinuum.h:418–446` | CPU & MSL | Signed RGB9E5 32-bit encoder/decoder for APIC `C` rows |
| `packParticle48 / unpackParticle48` | `MpmContinuum.h:448–508` | CPU & MSL | Complete 48-byte `3 x uint4` bit-exact particle codec |
| `jacobiStep3 / qrGivensRows / mpmSvd3x3` | `MpmContinuum.h:521–659` | CPU & MSL | 6-sweep Jacobi + sorted Givens QR signed 3x3 SVD (`det U = det V = +1`) |
| `mpmApplyPlasticityAndStress` | `MpmContinuum.h:665–827` | CPU & MSL | Unified 4-law stress tensor & plasticity/damage return map |
| `computeMpmMemoryFootprint(cfg)` | `MpmContinuum.hpp:100` | CPU | Computes exact `particleBytes`, `gridBytes`, `colliderAndMaterialBytes`, `totalGpuBytes` |
| `druckerPragerAlpha(frictionAngleDeg)` | `MpmContinuum.hpp:115` | CPU | Computes $\alpha_{\text{DP}} = \sqrt{2/3}\cdot 2\sin\phi / \max(0.5, 3-\sin\phi)$ |
| `makeMpmMaterialFromTraits(...)` | `MpmContinuum.hpp:124` | CPU | Converts `BulkTrait` + `MechanicalTrait` to CFL-capped `MpmMaterialGpu` |
| `makeMpmMaterialFromStock(...)` | `MpmContinuum.hpp:176` | CPU | Pulls traits from `MaterialLibrary::findByFabricStockId()` with safe fallback |
| `makeMpmGridParams(...)` | `MpmContinuum.hpp:192` | CPU | Builds `128 B` `MpmGridParams` with scale-invariant `65536/refMass` & `4096/refMass` |
| `makeSphereCollider / makeCapsuleCollider` | `MpmContinuum.hpp:235–256` | CPU | Packs `64 B` `MpmColliderGpu` with `bitsToF32(type)` |
| `reactionImpulseNs(fb)` | `MpmContinuum.hpp:258` | CPU | Decodes atomic `int32` micro-Newton-seconds to `MpmVec3` in `N*s` |

### F.3 Exhaustive Symbol Reference — `XpbdSoftBodyCloth.hpp` & `AeroVortexField.{h,hpp}`

| Symbol | Location | Targets | Purpose & Notes |
|---|---|---|---|
| `xpbd_detail::f32ToHalf / halfToF32` | `XpbdSoftBodyCloth.hpp:199–237` | CPU | IEEE-754 binary16 packing for `dryInvMass`, `tearStrainFp16`, `avgLengthFp16`, `restDarboux` |
| `xpbd_detail::quatMul / quatConj / quatNormalize / quatRotateZ / quatFromDirZ` | `XpbdSoftBodyCloth.hpp:239–281` | CPU | Hamilton `(x,y,z,w)` Cosserat quaternion frame algebra |
| `xpbd_detail::evalHillForceLength / evalHillForceVelocity / evalHillPassiveElastic` | `XpbdSoftBodyCloth.hpp:283–307` | CPU | Millard 2013 active Gaussian $f_L$, hyperbolic/eccentric $f_V$, passive exponential $f_{\text{PE}}$ |
| `xpbdAxialCompliance(E, A, L0)` | `XpbdSoftBodyCloth.hpp:312` | CPU | Exact physical compliance $\alpha = L_0 / (E A)$ $[\text{m/N}]$ |
| `evaluateHillMuscleForceN(m, len, vLen, cfg)` | `XpbdSoftBodyCloth.hpp:319` | CPU | Standalone Newton force evaluator for telemetry & unit tests |
| `aero_detail::biotSavartVelocity` | `AeroVortexField.h:165` | CPU & MSL | Regularized Rosenhead-Moore divergence-free swirl velocity |
| `aero_detail::biotSavartStretch` | `AeroVortexField.h:175` | CPU & MSL | Analytic 3D vortex stretching $(\boldsymbol{\alpha}_i\cdot\nabla)\mathbf{u}_j$ |
| `aero_detail::bridsonCurlNoise` | `AeroVortexField.h:188` | CPU & MSL | Analytical 2-octave curl of $C^\infty$ 3D vector potential (`div == 0`) |
| `aero_detail::evalFriedlanderShockwave` | `AeroVortexField.h:224` | CPU & MSL | Causal Mach-343 Friedlander blast overpressure + suction rarefaction |
| `aero_detail::computeAeroForces` | `AeroVortexField.h:269` | CPU & MSL | Combines quadratic drag, Kutta-Joukowski lift, Magnus spin, and blast force |

---

## Appendix G — Determinism, Multi-Character Scaling & Dispatch Selection Guide

### G.1 Choosing CPU 18-Core NEON vs. GPU 40-Core Metal for `AeroVortexField`

```mermaid
flowchart TD
    Start["AeroVortexField Dispatch Target Selection"] --> Q1{"Where do the target consumers reside?"}

    Q1 -->|"GPU consumers: MPM particles, SparseFluidVdb, Niagara/GPU rain, foliage shaders"| GpuDirect["Run aeroEvaluateField + aeroStepVortices on 40C Metal GPU (zero UMA copy)"]
    Q1 -->|"CPU consumers: XpbdSoftBodyCloth garments, Cosserat hair, rigid bodies"| Q2{"How many total query points Q x active vortices V?"}

    Q2 -->|"Q * V <= 4,000,000 (e.g. 1-4 characters, 5k-20k cloth verts x <=200 vortices)"| CpuNeon["Run evaluateBatchCpu() on 18C ARM64 NEON (0 allocs, < 0.2 ms, zero GPU fence latency)"]
    Q2 -->|"Q * V > 4,000,000 (e.g. 32k+ queries x 256+ vortices or 4,096 vortices)"| GpuAsync["Dispatch aeroEvaluateField on 40C Metal GPU (0.274 ms @ 32k x 256v) -> read UMA Shared buffer"]
```

### G.2 Multi-Character XPBD Scaling Thresholds on Apple M5 Max (6 Super + 12 Performance Cores)

Understanding exactly when `XpbdSoftBodyClothSolver` switches between **1T**, **6T Super-Cluster**, **18T Graph-Colored (Path B)**, and **18T Barrier-Free Multi-Island (Path A)** prevents unexpected latency spikes when designing character rosters:

| Scene Composition | `nonEmptyIslands` | `maxIslandWork / sumWork` | `totalOps` | Active Scheduler Path (`requestedThreads = 0`) | Expected Latency (M5 Max) |
|---|---|---|---|---|---|
| Single ribbon / test cable (`< 500` edges) | `1` | `100%` | `< 2,048` | Path B (`1T` single-thread, zero barrier overhead) | `< 30 us` |
| **1 Hero Character** (`64x64` cloak + `64` hair strands + `32` muscles = `5,248 p, 22k c`) | `97` (`1` cloak + `64` strands + `32` muscles) | Cloak `~85%` (`> 55%`!) | `~26,000` (`< 40,960`) | **Path B (`6T` Super Cluster in shared 16 MiB L2)** — cloak dominates one island, so Super-cluster L2 locality beats cross-cluster barriers! | **`~810 us/frame`** (`> 1.8x` vs 1T) |
| **2 Hero Characters** (`10,496 p, 44k c`) | `194` | `~42.5%` (`<= 55%`!) | `~52,000` | **Path A (Barrier-Free LPT Multi-Island across all 18 cores)** — zero barriers across all 8 substeps! | `~950 us/frame` |
| **4 Hero Characters** (`20,992 p, 88k c`) | `388` | `~21.3%` (`<= 55%`!) | `~104,000` | **Path A (Barrier-Free LPT Multi-Island, 18 cores)** — verified `> 3.3x` faster than 1T, `0` allocs, bit-exact `1T == 18T`! | `~1.8 ms/frame` |
| Single giant `128x128` sail (`16,384 p, 80k c`) | `1` | `100%` | `> 40,960` | **Path B (18T Single-Launch Fused Graph-Colored Gauss-Seidel)** | `~1.4 ms/frame` |

> **Pro Tip for Hero Character Authoring:** If a single hero character wears **two independent garment layers** (e.g., an outer split cloak + inner skirt/tunic, neither exceeding `55%` of total character constraint work), Union-Find automatically splits the character into `>= 2` balanced islands and activates **Path A (zero inter-substep barriers!)**, gaining extra speedup on single-character boss fights!

### G.3 Bit-Exact Deterministic Replay & Snapshot Checklist

To reproduce any physics frame identically across runs or network lockstep checkpoints:
1. **`MpmContinuum`:** Serialize `MpmParticleBatch::stream0/1/2` (`48 B * particleCount`), `materials[0..materialCount-1]`, `MpmGridParams`, and the exact `MpmColliderGpu` stream per substep. Because P2G uses associative `int32` fixed-point atomics (`65536/refMass`, `4096/refMass`), identical input streams produce deterministic grid sums across GPU schedules.
2. **`XpbdSoftBodyCloth`:** Serialize the 11 particle SoA arrays (`posX..invMass`, `packedWetDry`), rod arrays (`rodQuat_`, `rodAngVel_`, `rodInvInertia_`), and **only the active bit (bit 0) of `stretch_[k].flagsAndDir`** (capturing all ripped cloth edges!). Restore topology in identical insertion order and call `finalizeTopology()` before stepping. Guaranteed `std::memcmp == 0` across `1T`, `6T`, and `18T`.
3. **`AeroVortexField`:** Serialize `vortices_`, `shockwaves_`, `writeCursor_`, `shockCursor_`, `simTimeS_`, and `ambientWindMps_`, then mark `soaDirty_ = true` (handled automatically if re-emitted or restored via `init()`). Note GPU vs CPU NEON parity stays within `maxErr < 2e-3` (minor FMA rounding difference between Metal `rsqrt` and NEON `vdivq_f32(1, vsqrtq_f32)`).

---

## Appendix H — Production Config Override Profiles & 60 fps M5 Max Frame Schedule

Every JSON override below strictly satisfies `schema_version = 1` and every `requireUint` / `requireFloat` range bound enforced by `MpmContinuumConfig::fromConfig()`, `XpbdSoftBodyClothConfig::fromConfig()`, and `AeroVortexFieldConfig::fromConfig()`.

### H.1 Profile 1 — Close-Up Hero Mud / Snow / Brittle Arena (`mpm_continuum_config.json` Override)

Tightening `grid_dx_m` from `0.05 m` to `0.03 m` (`64^3` -> `1.92 m` hero duel pit, `131,072` particles) requires halving `substep_dt_s` to `0.0005 s` and increasing `substeps_per_frame` to `6` so explicit CFL wave speed stays crisp ($c_{\text{CFL}} = 0.32 \times 0.03 / 0.0005 = 19.2\text{ m/s}$, $E_{\text{CFL}} = 368.6\text{ kPa}$ at $\rho = 1000\text{ kg/m}^3$):

```json
{
  "schema_version": 1,
  "grid_dim_x": 64,
  "grid_dim_y": 64,
  "grid_dim_z": 64,
  "grid_dx_m": 0.03,
  "substep_dt_s": 0.0005,
  "substeps_per_frame": 6,
  "max_particles": 131072,
  "max_colliders": 32,
  "max_materials": 64,
  "gravity_mps2": -9.80665,
  "boundary_margin_cells": 2,
  "boundary_friction": 0.42,
  "reference_density_kg_m3": 1000.0,
  "particles_per_cell_ref": 8.0,
  "pic_flip_blend": 0.0,
  "velocity_damping": 0.9996,
  "snow_critical_compression": 0.025,
  "snow_critical_stretch": 0.0075,
  "snow_hardening": 12.0,
  "granular_friction_deg": 34.0,
  "granular_cohesion_strain": 0.005,
  "brittle_softening_rate": 3.5,
  "liquid_bulk_modulus_pa": 38000.0,
  "liquid_tait_gamma": 7.0,
  "liquid_viscosity_pa_s": 0.04,
  "stylize_splash_gain": 1.15,
  "stylize_fracture_gain": 1.25
}
```

- **Exact Computed VRAM (`computeMpmMemoryFootprint`):** `131,072 x 48 B` (`6.00 MiB`) + `64^3 x 16 B` (`4.00 MiB`) + `6.6 KiB` metadata = **`10.01 MiB` total** (`14.0x` leaner than UE 5.9).

### H.2 Profile 2 — Hero Storm-Soaked Garment, Curly Hair & Athletic Muscles (`xpbd_soft_body_cloth_config.json` Override)

Increasing `substeps_per_frame` from `8` to `10` raises effective physical compliance stiffness by `(10/8)^2 = 1.56x` with `solver_iterations = 1` (preserving zero Lagrange multiplier scratch allocations):

```json
{
  "schema_version": 1,
  "substeps_per_frame": 10,
  "solver_iterations": 1,
  "gravity_mps2": -9.80665,
  "global_damping_per_s": 0.30,
  "angular_damping_per_s": 0.55,
  "floor_z_m": 0.0,
  "floor_friction": 0.60,
  "wet_damping_gain": 3.0,
  "wet_bending_soften_gain": 0.55,
  "default_tear_strain": 0.35,
  "max_particles": 32768,
  "max_stretch_constraints": 98304,
  "max_bend_constraints": 49152,
  "max_rod_elements": 16384,
  "max_hill_muscles": 1024,
  "hill_force_length_width": 0.45,
  "hill_shortening_shape": 0.25,
  "hill_eccentric_max_scale": 1.4,
  "hill_eccentric_shape": 0.15,
  "hill_passive_exp_shape": 4.0,
  "hill_passive_max_strain": 0.6,
  "stylize_cloth_flutter_gain": 1.15,
  "stylize_muscle_bulge_gain": 1.10
}
```

### H.3 Profile 3 — Sword-Duel & Siege Blast Aerodynamics (`aero_vortex_field_config.json` Override)

Sizing `max_vortex_particles = 1024` keeps CPU `stepCpu()` fast when stepping on CPU while doubling `max_shockwaves` to `64` for simultaneous artillery salvos (`2 x 1024 x 48 B + 64 x 48 B + 96 B = 99.1 KiB` total GPU VRAM!):

```json
{
  "schema_version": 1,
  "max_vortex_particles": 1024,
  "max_shockwaves": 64,
  "air_density_kg_m3": 1.225,
  "air_kinematic_viscosity_m2_s": 0.000015,
  "eddy_viscosity_m2_s": 0.006,
  "speed_of_sound_mps": 343.0,
  "min_core_radius_m": 0.04,
  "max_core_radius_m": 2.2,
  "vortex_stretching_scale": 1.0,
  "vortex_decay_rate_per_s": 0.22,
  "curl_noise_amplitude_mps": 0.45,
  "curl_noise_frequency_inv_m": 0.90,
  "curl_noise_time_scale": 0.75,
  "friedlander_decay_b": 1.4,
  "shock_reference_radius_m": 1.0,
  "sword_shed_circulation_coeff": 0.52,
  "body_shed_circulation_coeff": 0.32,
  "stylize_vortex_gain": 1.15,
  "stylize_shockwave_exaggeration": 1.0,
  "stylize_curl_turbulence_scale": 1.0
}
```

### H.4 Apple M5 Max 60 fps (`16.67 ms`) Overlapping CPU/GPU Physics Frame Schedule

Because `MpmContinuum` executes on the 40-Core Metal GPU while `XpbdSoftBodyCloth` executes on the 18-Core CPU, both run **concurrently** within the first millisecond of each 60 fps frame:

| Timeline Window | 18-Core CPU (6 Super + 12 Perf) | 40-Core Metal GPU | Cumulative Wall-Clock |
|---|---|---|---|
| `0.00 – 0.08 ms` | Emit sword/body wakes + pack `AeroQueryPoint[]` + stage `MpmColliderGpu[]` | Idle / previous frame present | `0.08 ms` |
| `0.08 – 0.25 ms` | `AeroVortexField::evaluateBatchCpu()` (NEON, 1–4 chars) + encode MPM batch | **MPM Substeps 0..3** (`4 x 0.115 ms = 0.460 ms`, 1 command buffer) | `0.25 ms` |
| `0.25 – 1.06 ms` | **`XpbdSoftBodyCloth::step()`** (`0.810 ms` 1-char / `~1.8 ms` 4-char, 8 substeps, 0 allocs) + `aero.stepCpu()` | MPM completes at `0.54 ms`; optional **GPU `aeroEvaluateField`** (`0.274 ms` for 32k foliage/rain queries) finishes at `0.81 ms` | **`1.06 ms` (`6.4%` of `16.67 ms` frame!)** |
| `1.06 – 1.10 ms` | Read `MpmColliderFeedbackGpu::reactionImpulseNs()` from UMA Shared buffer -> apply to character rig / rigid solver | Free for rendering (`15.5+ ms` GPU headroom remaining!) | `1.10 ms` |

```mermaid
xychart-beta
    title "60 fps Frame Budget Utilization on Apple M5 Max (ms out of 16.67 ms Budget)"
    x-axis ["MPM 4x65k (GPU)", "Aero 32k (GPU)", "XPBD 1-Char (CPU)", "Overlapped Wall-Clock", "60 fps Frame Cap"]
    y-axis "Milliseconds (ms)" 0 --> 17
    bar [0.46, 0.27, 0.81, 1.06, 16.67]
```
