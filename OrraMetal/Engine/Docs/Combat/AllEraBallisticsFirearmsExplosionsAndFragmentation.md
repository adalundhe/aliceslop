# All-Era Ballistics, Firearms, Explosions & Fragmentation

**Audience:** Combat systems engineers, ballistics/weapon designers, physics & audio programmers, and technical artists implementing realistic ranged weaponry, armor perforation, wound/blood splatter, blast waves, cratering, and Mott shrapnel.  
**Scope:** Wave B Combat Ballistics & Ordnance subsystem across C++20 CPU and Metal 3.1 GPU:
- [`BallisticsAndFirearms.h`](../../Combat/Ballistics/BallisticsAndFirearms.h) / [`.hpp`](../../Combat/Ballistics/BallisticsAndFirearms.hpp) / [`.metal`](../../Combat/Ballistics/BallisticsAndFirearms.metal) + [`ballistics_and_firearms_config.json`](../../Config/Combat/Ballistics/ballistics_and_firearms_config.json)
- [`ExplosionsAndFragmentation.h`](../../Combat/Ballistics/ExplosionsAndFragmentation.h) / [`.hpp`](../../Combat/Ballistics/ExplosionsAndFragmentation.hpp) / [`.metal`](../../Combat/Ballistics/ExplosionsAndFragmentation.metal) + [`explosions_and_fragmentation_config.json`](../../Config/Combat/Ballistics/explosions_and_fragmentation_config.json)

**Cross-References:**
- [`SurfaceLiquidSeepageAgingAndSpectralOptics.md`](../Physics/Fluids/SurfaceLiquidSeepageAgingAndSpectralOptics.md) — `PhysicalFieldBus`, `LiquidSpecies` (arterial/venous blood & flammable oils), and `SurfaceLiquidField` deposits.
- [`PressureBlastParticlesAnd48ModeDecay.md`](../Physics/Frontier/PressureBlastParticlesAnd48ModeDecay.md) — `CompressibleBlastField` 3D Euler shock grid, `AeroVortexField`, and `DecayAndAgingDeformation` coating breach coupling.

---

## 1. Architecture, Zero-Allocation Runtime & GPU/CPU Shared POD ABI

**Namespace:** `engine::combat::ballistics`

Both `BallisticsEngine` and `ExplosionEngine` are designed for **zero steady-state heap allocations** across firing, 6-DOF integration, swept CCD, stratified penetration, backface spall spawning, blast evaluation, Mott shrapnel dispersion, and sympathetic cook-off chains. Every simulation POD is shared verbatim between C++20 and Metal 3.1 (`static_assert` size & alignment enforced):

| Struct | Exact Size | Align | Purpose |
|---|---:|---:|---|
| `ProjectileStateGpu` | **64 B** | 16 B | 2 per 128 B Apple Silicon cache line: position, age, velocity, mass, BC, diameter, spin, yaw, packed `(ammo, drag, class, flags)`, burn time, target/source ID, monotonic ID |
| `BallisticStepParamsGpu` | **64 B** | 16 B | Fixed $\Delta t$, gravity, ISA air density, speed of sound, wind vector, Coriolis $(\sin\phi, \cos\phi)$, Magnus $C_L$, max yaw drag multiplier, counts & step flags |
| `BallisticColliderGpu` | **64 B** | 16 B | Analytical swept-segment CCD primitive (`kColliderBoxAabb=0`, `kColliderPlaneSlab=1`, `kColliderSphere=2`, `kColliderCapsule=3`), thickness, material kind, stratified profile index |
| `ProjectileHitGpu` | **48 B** | 16 B | Continuous swept-segment impact position, fraction $t \in [0,1]$, outward normal, impact speed, obliquity angle, collider ID, material, hit flag |
| `AcousticListenerQueryGpu` | **48 B** | 16 B | Muzzle position, fire time, listener position, muzzle SPL @ 1 m, suppressor attenuation dB, speed of sound, projectile length |
| `AcousticArrivalResultGpu` | **32 B** | 16 B | Separated muzzle-blast arrival time & SPL vs supersonic Mach-cone N-wave crack arrival time, Whitham overpressure (Pa), crack SPL (dB), miss distance, local Mach |
| `ExplosiveRegimePropsGpu` | **64 B** | 16 B | Calibrated physics for 1 of 12 explosive regimes (TNT RE, $D_{\text{det}}$, Gurney $\sqrt{2E}$, $\Delta H_{\text{det}}$, positive/negative phase scales, fireball $T$, candela/kg, HEAT jet speed) |
| `ExplosionEventGpu` | **64 B** | 16 B | Live expanding blast wave (position, charge mass, axis, casing mass, cone half-angle, age, HOB/depth, ambient pressure, regime, casing geometry, crater medium) |
| `BlastQueryPointGpu` | **32 B** | 16 B | Evaluation query point `(x, y, z, queryTimeSec)`, surface normal, and incidence-weighting flag (`queryFlags & 1`) |
| `BlastSampleGpu` | **48 B** | 16 B | Incident & Rankine–Hugoniot reflected overpressure, dynamic blast wind $q_s$, $t_+$, $t_{\text{arr}}$, specific impulse $I_+$, instantaneous Friedlander $p(t)$, thermal flux, SPL, vacuum suction, Cole bubble period |
| `ShrapnelSpawnParamsGpu` | **64 B** | 16 B | Deterministic Mott (1947) GPU/CPU fragment generator descriptor (origin, Gurney speed, dispersion axis/cone, $\mu_{\text{Mott}}$, mass normalization scale, casing density, seed) |
| `CraterResult` | **24 B** | 4 B | Cube-root blast crater apparent radius, apparent depth, ejecta radius ($3.2 R$), paraboloid volume ($\frac{1}{2}\pi R^2 D$), medium kind, explosion ID |

### Metal 3.1 Compute Kernels & Runners

| Metal Shader & Kernel | Host Runner Class | Role |
|---|---|---|
| [`BallisticsAndFirearms.metal`](../../Combat/Ballistics/BallisticsAndFirearms.metal): `stepBallisticsBatchGpu` | `BallisticsMetalGpuBatch::dispatchStep()` | Batched Strang-split analytic quadratic-drag RK2 6-DOF integration + zero-tunneling swept-segment CCD against `BallisticColliderGpu[]` |
| [`BallisticsAndFirearms.metal`](../../Combat/Ballistics/BallisticsAndFirearms.metal): `evaluateAcousticMachConeBatchGpu` | Shared `evalAcousticArrival()` | Parallel Mach-cone N-wave crack vs spherical muzzle-blast separation |
| [`ExplosionsAndFragmentation.metal`](../../Combat/Ballistics/ExplosionsAndFragmentation.metal): `generateMottShrapnelGpu` | `ExplosionsMetalGpuBatch::dispatchGenerateMottShrapnel()` | Deterministic GPU Mott (1947) shrapnel dispersion directly into `ProjectileStateGpu[]` |
| [`ExplosionsAndFragmentation.metal`](../../Combat/Ballistics/ExplosionsAndFragmentation.metal): `evaluateBlastFieldBatchGpu` | `ExplosionsMetalGpuBatch::dispatchEvaluateBlastField()` | Multi-explosion superposed Hopkinson–Cranz / Kingery–Bulmash / Friedlander + Cole underwater blast evaluation |

---

## 2. All 6 Eras & 34 Calibrated Firearm Presets (`makeFirearmPreset`)

`BallisticsAndFirearms.hpp` ships **34 historically and physically calibrated weapon presets** spanning **6 technological eras** (`FirearmEra` 0..5), **30 weapon classes** (`FirearmClass`), **20 action mechanisms** (`ActionMechanism`), and **25 ammunition types** (`AmmoType`).

### 2.1 Era-Specific Internal Ballistics & Malfunction Mechanics

- **Era 0 — Pre-Gunpowder (`kEraPreGunpowder`):** `evalBowLaunchSpeedMps()` integrates realistic force-draw curve area factors (`0.50` linear longbow, `0.58` recurve, `0.62 + 0.16 * letOff` compound cam, `0.56` crossbow, `0.64` torsion ballista) with virtual limb inertia $m_{\text{limb}} = m_{\text{arrow}}(1 - \eta)/\eta$ and reports Archer's Paradox spine oscillation frequency (`bowSpineFlexHz`).
- **Era 1 — Black Powder (`kEraBlackPowder`):** `triggerWeapon()` + `stepWeaponState()` implement a **2-stage pan-flash ignition delay state machine** (`panIgnitionDelayMinSec..MaxSec`, e.g., `40–80 ms` flintlock, `65–110 ms` matchlock, `6–12 ms` percussion cap), progressive bore fouling (`foulingPerShot`, widening dispersion up to `1.5×`), dense sulfur smoke cloud flags, and **environmental wetness misfires** (`evalBlackPowderMisfireProbability()`) sampling `PhysicalFieldBus::thermalPhase()` (rain/humidity) and `surfaceLiquid()` (wetness), where open flintlock/matchlock pans (`0.85`/`0.95` moisture vulnerability) fail dramatically faster in rain than sealed percussion caps (`0.12`).
- **Era 2 — Early Cartridge (`kEraEarlyCartridge`):** Revolver cylinder-gap gas bleed (`cylinderGapVelLossFrac = 4.8%` velocity loss & side flash), manual lever/bolt cycling, and rifled G7 match bullets with right-hand twist spin.
- **Era 3 — Modern Automatic (`kEraModernAutomatic`):** Thermal barrel heating ($\Delta T = Q_{\text{shot}}/C_{\text{barrel}}$), convective + Stefan–Boltzmann radiative barrel cooling, thermal MOA zero drift (`barrel_moa_drift_per_100k = 1.85`), **closed-bolt thermal cook-off** when `barrelTempK >= barrel_cookoff_temp_k` (`520 K`) vs open-bolt immunity (`isOpenBolt`), 4 shotgun chokes (`Cylinder = 1.00`, `ImprovedCylinder = 0.82`, `Modified = 0.66`, `Full = 0.48`), and suppressor muzzle attenuation (`30–32 dB`) contrasted against persistent supersonic crack on `SuppressedSupersonic556` vs silent subsonic `SuppressedSubsonic300BLK`.
- **Era 4 — Heavy Artillery & Guided (`kEraHeavyArtilleryGuided`):** High-angle / low-angle vacuum elevation solver (`solveArtilleryElevationRad()`), recoilless RPG/ATGM rearward **backblast pressure impulse cone** (`48 kPa` / `26 kPa` pushed to `PhysicalFieldBus::velocityPressure()`), sustainer rocket thrust with propellant mass depletion ($m(t) \ge m_{\text{dry}}$), and **3D Proportional Navigation (PN) guidance** ($\mathbf{a}_{\text{cmd}} = N\,V_c\,(\boldsymbol{\omega}_{\text{LOS}} \times \hat{\mathbf{v}}) - \mathbf{g}$ clamped to `guidedMaxLateralG`).
- **Era 5 — Electromagnetic & Directed Energy (`kEraElectromagneticDirected`):** Lorentz railgun acceleration (`evalRailgunLaunchSpeedMps()`: $F = \frac{1}{2} L' I^2$ over `6.0 m` rails -> `1.501 MN`, `9.004 MJ`, `2,402.4 m/s` / Mach `7.06`!), hypersonic nose stagnation heating (`evalStagnationTempK()`: $T_0 = T_\infty(1 + \frac{\gamma-1}{2}M^2)$), and speed-of-light **directed-energy laser / particle beam thermal ablation** (`fireDirectedEnergyBeam()`) with rain/humidity Beer–Lambert atmospheric extinction, spot divergence fluence ($\text{J/m}^2$), ablation depth (mm), surface ignition, and `PorousSubstratePort` scorch feedback.

### 2.2 Complete 34 Firearm Presets Reference Table

Values verified directly from `makeFirearmPreset()` in [`BallisticsAndFirearms.hpp`](../../Combat/Ballistics/BallisticsAndFirearms.hpp). *(Calculated `evalBowLaunchSpeedMps` / `evalRailgunLaunchSpeedMps` speeds are shown exact to 2 decimals.)*

| # | Preset (`FirearmPresetId`) | Era | Action | Ammo / Drag | Mass (g) / Diam (mm) | Muzzle $v_0$ (m/s) | Twist (m/t) | RPM / Mag | MOA / SPL (dB) | Special Physics |
|---:|---|---|---|---|---|---:|---:|---|---|---|
| 0 | `Sling` | 0 Pre-GP | MechTension | SlingStone / Sph | `55.0` / `24.0` | `48.0` | 0 | `24` / `1` | `90.0` / `72` | Spherical drag stone |
| 1 | `EnglishLongbow` | 0 Pre-GP | MechTension | ArrowBroad / Arr | `62.0` / `9.5` | `66.67` | 0 | `12` / `1` | `24.0` / `78` | `490 N` @ `0.76 m`, $\eta=0.74$, `68 Hz` flex |
| 2 | `RecurveBow` | 0 Pre-GP | MechTension | ArrowBroad / Arr | `32.0` / `7.5` | `81.05` | 0 | `15` / `1` | `18.0` / `76` | `310 N` @ `0.74 m`, $\eta=0.79$, `74 Hz` flex |
| 3 | `CompoundBow` | 0 Pre-GP | MechTension | ArrowBroad / Arr | `62.0` / `8.5` | `86.93` | 0 | `14` / `1` | `9.0` / `74` | `490 N`, `75%` let-off cam, $\eta=0.85$, `88 Hz` |
| 4 | `HeavyCrossbow` | 0 Pre-GP | MechTension | CrossbowBolt / Arr | `48.0` / `9.0` | `84.31` | 0 | `4` / `1` | `12.0` / `84` | `1600 N` @ `0.28 m`, $\eta=0.68$, `140 Hz` |
| 5 | `TorsionBallista` | 0 Pre-GP | TorsionCW | CrossbowBolt / Arr | `1400` / `36.0` | `71.53` | 0 | `2` / `1` | `30.0` / `98` | `9500 N` @ `0.95 m`, `5.78 kJ` stored |
| 6 | `CounterweightTrebuchet` | 0 Pre-GP | TorsionCW | SlingStone / Sph | `45000` / `320` | `56.0` | 0 | `0.5` / `1` | `120` / `95` | `45 kg` siege boulder |
| 7 | `MatchlockArquebus` | 1 BlackPow | MuzzleMatch | RoundBall / Sph | `28.0` / `17.5` | `360.0` | 0 | `2.0` / `1` | `45.0` / `158` | Pan `65–110 ms`, `8%` base misfire, `0.065` foul |
| 8 | `WheellockPistol` | 1 BlackPow | MuzzleWheel | RoundBall / Sph | `16.0` / `14.0` | `275.0` | 0 | `3.0` / `1` | `50.0` / `154` | Pan `45–80 ms`, `5%` misfire, `0.55` wet vuln |
| 9 | `FlintlockMusket` | 1 BlackPow | MuzzleFlint | RoundBall / Sph | `32.0` / `18.5` | `395.0` | 0 | `3.5` / `1` | `38.0` / `160` | Pan `40–80 ms`, `4%` misfire, `0.85` wet vuln |
| 10 | `PercussionCapRifle` | 1 BlackPow | MuzzlePerc | RoundBall / G1 | `33.0` / `14.7` | `310.0` | `1.22` | `3.5` / `1` | `6.0` / `161` | Cap `6–12 ms`, `1%` misfire, `0.12` wet vuln |
| 11 | `SmoothboreCannonRound` | 1 BlackPow | MuzzleMatch | RoundBall / Sph | `5440` / `114` | `440.0` | 0 | `2.0` / `1` | `18.0` / `178` | 12-pdr Napoleon ball, fuse `50–85 ms` |
| 12 | `SmoothboreCannonCanister` | 1 BlackPow | MuzzleMatch | Canister / Sph | `180`×27 / `36.0` | `390.0` | 0 | `2.0` / `1` | `18+210` / `178` | `27` iron grapeshot balls, `210 MOA` spread |
| 13 | `Revolver357` | 2 EarlyCtg | RevolverCyl | HollowPt / G1 | `10.2` / `9.07` | `415.0` | `0.476` | `180` / `6` | `4.5` / `164` | `4.8%` cylinder-gap loss, `1.65×` HP expand |
| 14 | `LeverAction3030` | 2 EarlyCtg | ManualLever | FMJ / G1 | `9.72` / `7.82` | `728.0` | `0.305` | `60` / `7` | `2.5` / `163` | `0.508 m` barrel, BC `158` |
| 15 | `BoltAction308` | 2 EarlyCtg | ManualBolt | FMJ / G7 | `11.34` / `7.82` | `795.0` | `0.254` | `35` / `5` | `0.75` / `167` | 175 gr MatchKing, 1:10" RH, BC `175` |
| 16 | `Pistol9mmSubsonic` | 3 ModAuto | ShortRecoil | Subsonic / G1 | `9.53` / `9.02` | `295.0` | `0.250` | `400` / `15` | `5.5` / `156` | 147 gr Mach `0.86` (no Mach crack) |
| 17 | `Pistol9mmSupersonic` | 3 ModAuto | ShortRecoil | FMJ / G1 | `7.45` / `9.02` | `375.0` | `0.250` | `400` / `15` | `5.5` / `160` | 115 gr Mach `1.10` supersonic crack |
| 18 | `Carbine556` | 3 ModAuto | GasDI | AP / G7 | `4.02` / `5.70` | `915.0` | `0.178` | `800` / `30` | `1.6` / `166` | 62 gr M855, AP `1.45×`, `520 J/shot` barrel heat |
| 19 | `SuppressedSubsonic300BLK` | 3 ModAuto | GasDI | Subsonic / G7 | `14.26` / `7.82` | `305.0` | `0.178` | `800` / `30` | `1.6` / `158-32` | `-32 dB` can (`126 dB`), subsonic (no crack) |
| 20 | `SuppressedSupersonic556` | 3 ModAuto | GasDI | AP / G7 | `4.02` / `5.70` | `915.0` | `0.178` | `800` / `30` | `1.6` / `166-30` | `-30 dB` muzzle, **full Mach 2.69 N-wave crack** |
| 21 | `Sniper338Lapua` | 3 ModAuto | ManualBolt | AP / G7 | `19.44` / `8.61` | `855.0` | `0.254` | `24` / `5` | `0.5` / `171` | 300 gr OTM, BC `295`, AP `1.60×` |
| 22 | `Shotgun12GaBuckshot` | 3 ModAuto | PumpShotgun | Buckshot / Sph | `3.49`×9 / `8.38` | `404.0` | 0 | `90` / `8` | `10+84` / `162` | `9` 00-buck pellets, choke-scaled `84 MOA` |
| 23 | `Shotgun12GaBirdshot` | 3 ModAuto | PumpShotgun | Birdshot / Sph | `0.18`×48 / `3.0` | `404.0` | 0 | `90` / `8` | `10+110` / `162` | `48` pellets, choke-scaled `110 MOA` |
| 24 | `Shotgun12GaSlug` | 3 ModAuto | PumpShotgun | Slug / G1 | `28.35` / `18.5` | `475.0` | 0 | `90` / `8` | `10.0` / `162` | 1 oz solid rifled slug |
| 25 | `HeavyMachineGun50BMG` | 3 ModAuto | ClosedBelt | AP / G7 | `42.8` / `12.95` | `890.0` | `0.381` | `550` / `200` | `2.2` / `174` | 660 gr M2 AP `1.75×`, `3400 J/shot`, cook-off risk |
| 26 | `Mortar81mm` | 4 Artill | BreechArt | HEFrag / G1 | `4200` / `81.0` | `235.0` | 0 | `20` / `1` | `15.0` / `176` | `0.95 kg` HE payload, high-angle arc |
| 27 | `FieldArtillery155mm` | 4 Artill | BreechArt | HEFrag / G7 | `43500` / `155` | `827.0` | `3.10` | `5.0` / `1` | `4.0` / `186` | `6.86 kg` HE payload, BC `1650` |
| 28 | `RocketLauncherRpg7` | 4 Artill | Recoilless | HEAT / G1 | `2250->1750` / `85` | `115+burn` | 0 | `6.0` / `1` | `20.0` / `175` | `450 N` × `1.0 s`, `48 kPa` backblast, `320 mm` RHA |
| 29 | `GuidedMissileATGM` | 4 Artill | Recoilless | Guided / G7 | `11800->8400` / `127` | `95+burn` | 0 | `4.0` / `1` | `2.0` / `170` | `980 N` × `4.5 s`, PN $N=4$ / `18 G`, `750 mm` RHA |
| 30 | `ElectromagneticRailgun` | 5 EM/DEW | EMLaunch | RailSabot / Hyp | `3120` / `40.0` | `2402.42` | 0 | `10` / `20` | `0.35` / `184` | `2.45 MA`, `0.5 uH/m`, `6 m` rails, **Mach 7.06**, AP `2.8×` |
| 31 | `ElectromagneticCoilgun` | 5 EM/DEW | EMLaunch | APFSDS / Hyp | `18.0` / `8.0` | `1350.0` | 0 | `120` / `30` | `1.0` / `112` | Quiet EM dart, AP `2.1×`, BC `340` |
| 32 | `DirectedEnergyLaser` | 5 EM/DEW | DirEnergy | Beam / N/A | `0` / `1.064 um` | $c$ | 0 | `60` / `100` | `0.05` / `62` | `150 kW` × `0.25 s` (`37.5 kJ`) thermal ablation |
| 33 | `ParticleBeamWeapon` | 5 EM/DEW | DirEnergy | Beam / N/A | `0` / `1.064 um` | $c$ | 0 | `60` / `100` | `0.05` / `135` | `450 kW` × `0.10 s` (`45.0 kJ`) thermal ablation |

### 2.3 Era-by-Era Gameplay Tuning, Recoil/Misfire & Acoustic Design Guide

| Era | Primary Authoring Knobs (`FirearmSpec` / Config) | Practical Gameplay & Audio Notes |
|---|---|---|
| **0 — Pre-Gunpowder** | `drawWeightN`, `drawLengthM`, `bowEfficiency`, `compoundLetOffFrac`, `bowSpineFlexHz` | Compound let-off cams store `> 1.35×` the elastic energy of an equal-peak-weight longbow (`86.93` vs `66.67 m/s`). Keep `arrowMassKg` coupled to `bowEfficiency` so arrow kinetic energy never exceeds stored limb energy. |
| **1 — Black Powder** | `panIgnitionDelayMinSec..MaxSec`, `foulingPerShot`, `enable_flintlock_wetness_misfire` | Always call `stepWeaponState(spec, state, dt, &bus)` every tick after `triggerWeapon()` returns `panFlashQueued == true`; otherwise flintlocks/matchlocks/cannons will never finish the `6–110 ms` lock-time ignition delay. Swab `state.fouling01 = 0` on reload/maintenance animations to clear the up-to-`1.5×` fouling MOA penalty; percussion caps (`0.12` moisture vulnerability) remain far more reliable in heavy rain than open flint pans (`0.85`). |
| **2 — Early Cartridge** | `cylinderGapVelLossFrac`, `riflingTwistMPerTurn` | Revolver `cylinderGapVelLossFrac` (`0.048`) automatically scales down launch speed and reports `cylinderGapFlashFraction` for side-flash VFX/audio; positive/negative `riflingTwistMPerTurn` selects right-hand vs left-hand Miller $S_g$ stability and Litz spin-drift direction. |
| **3 — Modern Automatic** | `choke`, `suppressorAttenuationDb`, `barrelThermalMassJPerK`, `heatPerShotJ`, `barrel_cookoff_temp_k`, `isOpenBolt` | For stealth encounters, contrast `SuppressedSubsonic300BLK` (`-32 dB` can, `305 m/s` subsonic -> **zero** Mach-cone crack) against `SuppressedSupersonic556` (`-30 dB` muzzle, `915 m/s` -> full Mach `2.69` Whitham N-wave snap arriving ahead of muzzle boom). Set `isOpenBolt = true` for modern open-bolt belt-fed LMGs immune to chambered-round thermal cook-off; keep `isOpenBolt = false` on closed-bolt heavy machine guns (`HeavyMachineGun50BMG`) to trigger `WeaponMalfunctionKind::BarrelCookoff` above `520 K`. |
| **4 — Heavy Artillery & Guided** | `solveArtilleryElevationRad()`, `backblastOverpressurePa`, `rocketThrustN`, `guidedPnGainN`, `guidedMaxLateralG` | Register moving targets each tick with `setGuidedTarget()` and pass `guidedTargetId` into `triggerWeapon()` so 3D Proportional Navigation (`N = 4`, `18 G` lateral clamp) tracks moving vehicles. High-angle mortar trajectories (`elev > 45°`) accumulate strong horizontal Coriolis drift (`> 0.25 m` over 12 s) and vertical Eötvös altitude shift when fired east/west. |
| **5 — EM & Directed Energy** | `railInductanceGradHPerM`, `railCurrentAmp`, `beamPowerW`, `beamPulseDurSec`, `enable_swept_ccd` | Never disable `enable_swept_ccd` for Mach-7 railguns (`2,402.4 m/s`, `40 m` travel in one `1/60 s` frame) or thin plates (`10 mm` RHA) will tunnel. `fireDirectedEnergyBeam()` samples `PhysicalFieldBus::thermalPhase()` for Beer–Lambert extinction (`alpha = 0.00018 + 0.0008*RH + 0.0045*rainMmHr`), cutting fluence by `> 50%` in heavy `30 mm/hr` storms. |

---

## 3. 6-DOF External Ballistics, Spin Stability & Supersonic Mach-Crack vs Muzzle-Blast Separation

### 3.1 Physical Laws Implemented Identically on CPU & Metal GPU

1. **Batch-6 Hardened Strang-Split Analytic Quadratic-Drag RK2 Integrator (`stepProjectileRk2`, `computeBallisticDragAndForces`):**
   Explicit RK2 diverges for tiny high-drag Mott shrapnel at Mach 5+ whenever $k |u| \Delta t > 2$. `stepProjectileRk2` splits non-drag accelerations $\mathbf{a}$ (gravity, Magnus, Coriolis/Eötvös, rocket thrust) from quadratic drag $k = \frac{1}{2}\rho C_d(M) K_{\text{yaw}}(\alpha) (A_{\text{ref}}/m)$ using exact analytical drag attenuation at midpoint and step end:
   $$\mathbf{u}^* = (\mathbf{v}_0 + \tfrac{\Delta t}{2}\mathbf{a}_1) - \mathbf{v}_{\text{wind}}, \qquad
   \mathbf{v}_m = \mathbf{v}_{\text{wind}} + \frac{\mathbf{u}^*}{1 + k_1 |\mathbf{u}^*|\frac{\Delta t}{2}}, \qquad
   s = k_2 |\mathbf{u}^*|\Delta t,$$
   $$\Delta \mathbf{p} = \Delta t \left(\mathbf{v}_{\text{wind}} + \mathbf{u}^* \frac{\ln(1+s)}{s}\right), \qquad
   \mathbf{v}_{n+1} = \mathbf{v}_{\text{wind}} + \frac{\mathbf{u}^*}{1+s} + \frac{\Delta t}{2}(2\mathbf{a}_2 - \mathbf{a}_1),$$
   delivering **unconditional stability at arbitrary drag stiffness** with exact 2nd-order accuracy and `< 2e-5` CPU/GPU parity across 10,000 fragments.
2. **ISA Moist-Air Atmosphere (`evalAirDensityKgM3`, `evalSpeedOfSoundMps`):** Tropospheric lapse rate ($L = 0.0065\text{ K/m}$, exponent `5.25588`) combined with Tetens saturation vapor pressure reduces density in humid air and shifts $c(T, \text{RH})$.
3. **6 Mach-Dependent Drag Standards (`evalDragCoefficientCd` over 14 Mach knots `0.00 .. 10.0`):** `kDragModelG1`, `kDragModelG7`, `kDragModelSpherical`, `kDragModelArrowBolt`, `kDragModelShrapnelIrregular`, and `kDragModelHypersonicSlender`.
4. **Yaw-Angle Tumble Drag (`evalYawDragMultiplier`):** $K_{\text{yaw}}(\alpha) = 1 + (K_{\max} - 1)\sin^2\alpha$ (`max_yaw_drag_multiplier = 4.5`), growing automatically at `180 deg/s` whenever `kProjFlagTumbling` is active (destabilized rounds, ricochets, or shrapnel).
5. **Don Miller Gyroscopic Stability & Bryan Litz Spin Drift (`evalMillerGyroStabilitySg`, `evalSpinDriftMeters`):**
   - $S_g \ge 1.5$ stabilizes rifled projectiles; $S_g < 1.0$ flags `kProjFlagTumbling` with initial `8 deg` yaw.
   - Litz lateral drift perpendicular to trajectory: $d_{\text{in}} = 1.25\,(S_g + 1.2)\,t^{1.83}$ applied incrementally along right-of-fire according to `twistSign`.
6. **Magnus Crosswind Force & Full 3D Earth Coriolis + Eötvös Acceleration (`computeBallisticDragAndForces`):**
   - Magnus acceleration proportional to $\hat{\boldsymbol{\omega}}_{\text{spin}} \times (\mathbf{v} - \mathbf{v}_{\text{wind}})$ (zero in calm aligned flight, exact vertical/lateral deflection in crosswinds).
   - Full local ENU Earth Coriolis (`+X` East, `+Y` North, `+Z` Up): $\mathbf{a}_{\text{cor}} = -2(\boldsymbol{\Omega}_\oplus \times \mathbf{v})$ with $\Omega_\oplus = 7.2921159\times 10^{-5}\text{ rad/s}$ at `earth_latitude_deg`, capturing both horizontal deflection and the vertical **Eötvös effect** ($a_z = +2\Omega_\oplus \cos\phi\, v_{\text{east}}$).
7. **Supersonic Mach-Cone N-Wave Crack vs Delayed Muzzle Blast (`evalAcousticArrival`):**
   For a supersonic round ($M > 1.02$) passing a listener at perpendicular miss distance $d_\perp$ and downrange projection $x_\parallel$, the shock cone emission point precedes closest approach by $d_\perp / \beta$ where $\beta = \sqrt{M^2 - 1}$:
   $$t_{\text{crack}} = t_{\text{fire}} + \frac{x_\parallel - d_\perp / \beta}{v} + \frac{d_\perp M / \beta}{c}, \qquad t_{\text{muzzle}} = t_{\text{fire}} + \frac{\|\mathbf{p}_{\text{listener}} - \mathbf{p}_{\text{muzzle}}\|}{c}$$
   $$\Delta p_{\text{Whitham}} = 0.53\,p_0\,(M^2 - 1)^{1/8}\,\frac{d}{L^{1/4}\,d_\perp^{3/4}}$$
   Because $t_{\text{crack}} < t_{\text{muzzle}}$, a downrange observer hears the sharp supersonic **Whitham N-wave snap** first and the spherical **muzzle boom** later—and for a suppressed supersonic rifle (`SuppressedSupersonic556`), the muzzle boom drops by `30 dB` while the supersonic crack stays loud, whereas `SuppressedSubsonic300BLK` ($M < 1$) produces **zero ballistic crack**.

```mermaid
flowchart LR
    subgraph Atmo["Atmosphere & Field Bus Inputs"]
        A1["ISA Barometric Density + Humid Sound Speed\n(altitude, T_K, RH, P_0)"]
        A2["PhysicalFieldBus::VelocityAndPressurePort\n(Live 3D Wind, Blast Density, Local T_K)"]
    end

    subgraph SixDof["Strang-Split Analytic-Drag RK2 6-DOF (CPU & Metal GPU)"]
        F1["Mach Drag Cd(M) x Yaw Multiplier\n(6 Drag Tables: G1, G7, Sph, Arrow, Frag, Hyp)"]
        F2["Magnus Crosswind (spin x v_rel)\n+ Miller Sg Stability & Litz Spin Drift"]
        F3["Earth Coriolis & Eotvos -2*(Omega x v)\n+ Rocket Burn Thrust & 3D PN Guidance"]
        F1 --> Int["Strang-Split RK2 Step\n(Unconditionally Stable Drag, Spin Decay, Mach Flag)"]
        F2 --> Int
        F3 --> Int
    end

    subgraph Acoustic["Separated Acoustic Arrival (evalAcousticArrival)"]
        M1["Muzzle Blast Spherical Wave\nt_muzzle = t_fire + dist / c\nSPL = SPL_1m - SuppressorDb - 20*log10(dist)"]
        M2{"Local Mach > 1.02\nand emitDistAlong > 0?"}
        M3["Supersonic Mach-Cone N-Wave Crack\nt_crack = t_fire + t_emit + (miss*M/beta)/c\nWhitham dP -> crackSplDb (Arrives FIRST)"]
        M4["Subsonic / Behind Cone\nhasBallisticCrack = 0\n(Muzzle Blast Only)"]
        M2 -->|"Yes"| M3
        M2 -->|"No"| M4
    end

    A1 --> F1
    A2 --> F1
    A2 --> F2
    Int --> M1
    Int --> M2
```

---

## 4. Terminal Ballistics: Swept CCD, Ricochet, Stratified Armor Penetration, Spall & Blood Splatter

Continuous swept-segment intersection (`intersectSweptSegmentCollider`) against `kColliderBoxAabb`, `kColliderPlaneSlab`, `kColliderSphere`, `kColliderCapsule`, and `PhysicalFieldBus::geometrySdf()` eliminates tunneling even for Mach 7 railgun sabots. Each collider binds up to **4 stratified `ArmorLayerSpec` layers**, either built via `makeMaterialArmorLayer()` (13 engineering materials from `kMatAir` and `kMatFleshSoftTissue` to `kMatRolledHomogeneousArmor` and `kMatCeramicComposite`) or converted directly from `StratifiedInterior.h` via `makeArmorLayersFromStratifiedProfile()`.

```mermaid
flowchart TB
    Start["Swept Segment [prevPos -> nextPos]\n(Zero Tunneling at Arbitrary Mach)"]
    CCD{"Nearest Hit\n(Local Colliders & FieldBus GeometrySDF)?"}
    Start --> CCD
    CCD -->|"No Hit"| KeepFlying["Continue 6-DOF Flight"]
    CCD -->|"Hit at t in [0, 1]"| RicCheck{"Ricochet Check\n(Birkhoff / Hutchings Obliquity)\nGrazing Angle <= critDeg?"}

    RicCheck -->|"Ricocheted"| RicOut["Reflect Velocity (eNormal, tangRetention)\nAdd +30 deg Yaw + Set kProjFlagTumbling\nRecord BallisticImpactRecord"]
    RicCheck -->|"Engages Target"| MatCheck{"Material ==\nkMatFleshSoftTissue?"}

    MatCheck -->|"Yes"| Bio["evaluateBiologicalWoundAndEmitBlood\n- Permanent Crush & Temp Stretch Cavities\n- LiquidSpecies Blood Weber Atomization\n- Emit Entrance Back-Spatter (35% vol)\n  + Exit Forward-Spray to PhysicalFieldBus"]
    MatCheck -->|"No"| LayerLoop
    Bio --> LayerLoop

    subgraph Pen["Stratified Multi-Layer Penetration (Up to 4 ArmorLayerSpec)"]
        LayerLoop["Per-Layer Effective Thickness t_eff = t / cos(obl)\n- HEAT: Allison-Vitali RHA Equivalent Jet\n- Metal/Ceramic: Calibrated De Marre V_bl\n- Concrete/Wood/Tissue: Poncelet Cavity V_bl\n- Hollow-Point: 1.65x Expansion in Flesh/Water"]
        VCheck{"curSpeed > V_bl?"}
        ResVel["Lambert-Zukas Residual Speed\nv_r = a * (v^p - V_bl^p)^(1/p)\n+ Subtle Oblique Deflection"]
        Stop["Stopped Inside Layer\nRecord Embedded Depth & Deactivate"]
        LayerLoop --> VCheck
        VCheck -->|"Yes"| ResVel
        VCheck -->|"No"| Stop
    end

    ResVel -->|"All Layers Perforated"| Spall{"Backface Spallable\n(Steel/RHA/Concrete/Brick/Ceramic/Glass)\n& dE > 120 J?"}
    Spall -->|"Yes"| SpawnSpall["Spawn 2..maxSpall Tumbling Fragments\n(spallEnergyFraction = 0.14, 22 deg Cone)\nDirectly into Pre-Allocated Pool (0 Allocs)"]
    Spall -->|"No"| ExitProj["Advance Projectile Past Exit Face\nwith Residual Velocity exitVelMps"]
    SpawnSpall --> ExitProj
```

### Key Terminal Ballistics Equations

- **Birkhoff / Hutchings Ricochet (`evaluateRicochet`):** Material critical grazing angles span `28°` (RHA/ceramic), `24°` (mild steel), `19°` (concrete/brick), `16°` (tempered glass), `9–12°` (water hydrodynamic skipping), `10°` (wood/soil), `0°` (flesh/air), scaled by ammo (`0.15×` frangible shatter, `0.55×` APFSDS/railgun bite, `≥ 55°` rubber less-lethal). Logistic transition around $\theta_{\text{graz}} / \theta_{\text{crit}}$ rebounds with normal restitution $e_n$ (`0.42`, `0.35` water) and tangential sliding retention, adding `+30°` yaw and setting `kProjFlagTumbling`.
- **Calibrated De Marre Armor Limit (Metals & Ceramics):**
  $$V_{\text{bl}} = \frac{1650\sqrt{\sigma_y / 420\text{ MPa}}}{\text{penBonus}} \left(\frac{t_{\text{eff}}}{d_{\text{eff}}}\right)^{0.70} \frac{d_{\text{eff}}^{0.75}}{\sqrt{m}}$$
- **Poncelet Analytical Cavity-Expansion Limit (Concrete, Masonry, Wood, Soil, Flesh):**
  $$V_{\text{bl}}^2 = \frac{A}{B}\left(e^{2 B t_{\text{eff}} / m} - 1\right), \qquad A = \frac{\sigma_y A_{\text{proj}}}{\text{penBonus}}, \quad B = 0.425\,\rho A_{\text{proj}}$$
- **Lambert–Zukas Residual Velocity:** $v_r = \frac{1}{\sqrt{1 + 0.35\min(m_{\text{plug}}/m,\, 4)}} \left(v^p - V_{\text{bl}}^p\right)^{1/p}$ ($p = 2.2$ for APFSDS/railgun sabot, $2.0$ otherwise).
- **Biological Wound & Blood Deposit Handoff (`evaluateBiologicalWoundAndEmitBlood`):** Computes permanent crush and temporary hydrostatic stretch cavities, queries `LiquidSpecies.h` arterial/venous blood density & surface tension for droplet Weber number $\text{We} = \rho v_{\text{spray}}^2 d_{\text{drop}} / \sigma$ (flags `kDepositFlagHighWeberAtomized` when $\text{We} > 80$), and pushes 37 °C `SurfaceDepositEventGpu` entrance back-spatter (`0.35×` base volume) and directional exit forward-spray (`1.45×` arterial / `0.95×` venous) directly into `PhysicalFieldBus::surfaceLiquid()` for `SurfaceLiquidField` staining and Bremmer blood aging.

---

## 5. Explosions, 12 Explosive Regimes, Blast Scaling & Mott (1947) Fragmentation

**Files:** [`ExplosionsAndFragmentation.h`](../../Combat/Ballistics/ExplosionsAndFragmentation.h), [`ExplosionsAndFragmentation.hpp`](../../Combat/Ballistics/ExplosionsAndFragmentation.hpp), [`ExplosionsAndFragmentation.metal`](../../Combat/Ballistics/ExplosionsAndFragmentation.metal)

### 5.1 All 12 Calibrated Explosive Regimes (`makeExplosiveRegimeProps`)

| ID | Regime (`ExplosiveRegime`) | TNT RE | $D_{\text{det}}$ (m/s) | Gurney $\sqrt{2E}$ (m/s) | $\Delta H_{\text{det}}$ (MJ/kg) | $P_s$ / $t_+$ / Vac Scales | Therm Frac / $T_{\text{peak}}$ (K) | Candela/kg | Crater Eff | Special Flags / Physics |
|---:|---|---:|---:|---:|---:|---|---:|---:|---:|---|
| 0 | `kExplosiveBlackPowder` | 0.55 | 400 | 620 | 2.80 | `0.30 / 2.40 / 0.55` | `0.34` / `2250` | `1.2e6` | 0.42 | `Deflagration \| DenseSmokeCloud` (subsonic push) |
| 1 | `kExplosiveTNT` | 1.00 | 6900 | 2370 | 4.184 | `1.00 / 1.00 / 1.00` | `0.22` / `3100` | `2.5e6` | 1.00 | Canonical reference standard |
| 2 | `kExplosiveC4Rdx` | 1.34 | 8092 | 2830 | 5.60 | `1.08 / 0.96 / 1.05` | `0.20` / `3450` | `3.2e6` | 1.18 | High-brisance military demolition |
| 3 | `kExplosivePETN` | 1.66 | 8400 | 2930 | 5.80 | `1.14 / 0.92 / 1.08` | `0.19` / `3600` | `3.8e6` | 1.24 | Highest brisance & Gurney velocity |
| 4 | `kExplosiveThermobaricFAE` | 1.45 | 2200 | 1400 | 11.50 | `0.88 / 2.65 / 2.85` | `0.58` / `3000` | `9.0e6` | 0.72 | `ThermobaricVacuum \| DenseSmokeCloud` (emits inward vacuum suction impulse!) |
| 5 | `kExplosiveFuelAirOilSlick` | 0.65 | 1650 | 850 | 6.30* | `0.42 / 3.10 / 1.45` | `0.65` / `2400` | `6.5e6` | 0.30 | `Deflagration \| ThermobaricVacuum \| DenseSmokeCloud` (`42 MJ/kg × 0.15` vapor fraction) |
| 6 | `kExplosiveWhitePhosphorus` | 0.32 | 3800 | 1150 | 5.25* | `0.48 / 1.35 / 0.75` | `0.72` / `2850` | `1.6e7` | 0.25 | `IncendiaryFragments \| DenseSmokeCloud` (`15 MJ/kg × 0.35`, spawns `kAmmoIncendiary` frags) |
| 7 | `kExplosiveStunFlashbang` | 0.015 | 1200 | 0 | 3.20 | `0.08 / 0.45 / 0.25` | `0.18` / `3800` | `6.5e8` | 0.02 | `NonLethalFlashbang`, `+24 dB` acoustic offset, extreme candela flash, zero shrapnel |
| 8 | `kExplosiveHeatShapedCharge` | 1.35 | 8200 | 2780 | 5.40 | `0.90 / 0.85 / 0.90` | `0.24` / `3500` | `3.0e6` | 0.85 | `ShapedChargeJet \| DirectionalArc`, **`8,500 m/s` Munroe copper jet** spawned as `kAmmoHEAT` |
| 9 | `kExplosiveDirectionalClaymoreAirburst` | 1.34 | 8050 | 2800 | 5.55 | `1.15 / 0.95 / 1.00` | `0.18` / `3350` | `2.8e6` | 0.80 | `DirectionalArc` (`1.65×` in-cone gain, `0.35×` rear) |
| 10 | `kExplosiveUnderwaterDepthCharge` | 1.28 | 7500 | 2650 | 5.10 | `1.00 / 1.00 / 0.00` | `0.06` / `2600` | `5.0e5` | 1.15 | `Underwater`: Cole (1948) shock + Willis bubble oscillation pulse |
| 11 | `kExplosiveAnfo` | 0.80 | 4200 | 1950 | 3.70 | `0.85 / 1.25 / 0.95` | `0.25` / `2750` | `1.8e6` | 1.10 | High-impulse bulk mining/IED explosive |

### 5.2 Hopkinson–Cranz, Kingery–Bulmash / Kinney–Graham, Rankine–Hugoniot & Cole (1948) Equations

1. **Hopkinson–Cranz Cube-Root Scaled Distance:**
   $$W_{\text{TNT}} = m_{\text{charge}} \cdot \text{RE}, \qquad Z = \frac{R}{W_{\text{TNT}}^{1/3}} \quad \left[\text{m}/\text{kg}^{1/3}\right]$$
2. **Kingery–Bulmash (1984, ARBRL-TR-02555) Spherical Free-Air vs. Hemispherical Surface-Burst Overpressure & Ground Mach-Stem Blend (Batch 6 Hardened):**
   `evalExplosionBlastAtPoint` evaluates both Kingery–Bulmash polynomial standards scaled by $P_0 / P_{\text{std}}$:
   - **Spherical Free-Air (`evalKingeryBulmashSphericalKpa`, Table 1):** 8th-degree polynomial in $u = -0.214362789151 + 1.35034249993\log_{10} Z$ over $Z \in [0.055, 40]\,\text{m/kg}^{1/3}$ with continuous $Z^{-1.5}$ near-field and $Z^{-1.4066}$ acoustic far-field tails (`934.9 kPa` at $Z=1$, `~195 kPa` at $Z=2$, `~31.3 kPa` at $Z=5$).
   - **Hemispherical Surface Burst (`evalKingeryBulmashHemisphericalKpa`, Table 2 / Swisdak 1994):** Piecewise log-polynomial on $Z \in [0.2, 198.5]$ with $C^0$-matched transition at $Z=23.8$ and $Z^{-1.4066}$ tail (`~1,354 kPa` at $Z=1$, `~284 kPa` at $Z=2$, `~43.2 kPa` at $Z=5$).
   - **Mach-Stem Ground Reflection Blend & Directional Gain:** For scaled height-of-burst $H / W_{\text{TNT}}^{1/3} \in [0, 3.0)$, blends smoothly via $w_{\text{surf}} = e^{-0.75 H / W^{1/3}}$:
     $$P_{so} = \Big(P_{\text{free}} + (P_{\text{hemi}} - P_{\text{free}})\,w_{\text{surf}}\Big) \cdot \text{peakPressureScale} \cdot G_{\text{dir}}$$
     where $G_{\text{dir}} = 1.65$ inside the cone and $0.35$ outside for `kExpFlagDirectionalArc`.
3. **Exact Rankine–Hugoniot Normal Reflected Overpressure & Dynamic Blast Wind Pressure:**
   $$P_r = 2 P_{so}\frac{7 P_0 + 4 P_{so}}{7 P_0 + P_{so}}, \qquad q_s = \frac{2.5\, P_{so}^2}{7 P_0 + P_{so}}$$
   Optional incidence weighting (`queryFlags & 1`) interpolates smoothly from $P_{so}$ (grazing) to $P_r$ (normal-facing).
4. **Kinney–Graham Positive-Phase Duration $t_+$, Shock Mach $M_s$, Friedlander Waveform, Specific Impulse & Thermal Radiation:**
   - $t_+$ clamps $Z_{\text{dur}} = \min(Z, 100)$ with far-field stretch $(Z/100)^{0.15}$ for $Z > 100$ to eliminate FP32 overflow at extreme standoff.
   $$M_s = \sqrt{1 + \frac{6}{7}\frac{P_{so}}{P_0}}, \qquad p(\tau) = P_{so}\left(1 - \frac{\tau}{t_+}\right) e^{-b \tau / t_+} \quad (0 \le \tau \le t_+)$$
   $$I_+ = P_{so}\, t_+ \frac{b - 1 + e^{-b}}{b^2}, \qquad b = \text{clamp}\!\left(0.45 + 1.35\,(P_{so}/P_0)^{0.42},\; 0.35,\; 8.0\right)$$
   - For $1 < \tau/t_+ \le 3.5$, a smooth negative-phase suction lobe models blast underpressure (amplified `2.85×` for `kExplosiveThermobaricFAE`).
   - Radiant & convective fireball thermal flux attenuates via inverse-square + atmospheric absorption:
     $$F_{\text{therm}}(R) = \frac{m_{\text{charge}}\,\Delta H_{\text{det}}\,f_{\text{therm}}}{\max(0.02,\, 8 t_+) \cdot 4\pi R^2}\,e^{-0.015 R}\quad \left[\text{W/m}^2\right].$$
5. **Cole (1948) Underwater Shockwave & Willis Gas-Bubble Oscillation (`kExpFlagUnderwater`):**
   $$P_{\max} = 52.4\times 10^6 \left(\frac{W_{\text{TNT}}^{1/3}}{R}\right)^{1.13}\text{ Pa}, \qquad \theta = 8.4\times 10^{-5}\, W_{\text{TNT}}^{1/3} \left(\frac{W_{\text{TNT}}^{1/3}}{R}\right)^{-0.23}\text{ s}$$
   $$T_{\text{bubble}} = \frac{2.11\, W_{\text{TNT}}^{1/3}}{(d_{\text{depth}} + 10.08)^{5/6}}\text{ s}$$
   Including a first bubble-collapse secondary pressure pulse at $\tau = T_{\text{bubble}}$ (`0.18 * P_max`).
6. **Cube-Root Cratering (`evalExplosionCrater`):** Across 7 `CraterMediumKind` presets (`LooseSoil` `kR=0.82/kD=0.38`, `DrySand` `0.88/0.34`, `CompactClay` `0.68/0.30`, `AsphaltMasonry` `0.48/0.21`, `ReinforcedConcrete` `0.30/0.13`, `Bedrock` `0.22/0.09`, `Water` `1.45/0.90`), attenuated by airburst HOB factor $e^{-0.95\,H/W_{\text{eff}}^{1/3}}$, with ejecta radius $3.2 R$ and paraboloid volume $V = \frac{1}{2}\pi R^2 D$.

### 5.3 Gurney Velocity & Mott (1947) Mass-Conserved Fragmentation Equations

1. **Gurney Casing Velocity (`evalGurneyVelocityMps`):** Given explosive charge mass $C$, casing mass $M$, and Gurney constant $\sqrt{2E}$:
   - **Spherical shell (`kCasingSphericalShell`):** $v_G = \sqrt{2E}\,\sqrt{\dfrac{C/M}{1 + 0.6\,C/M}}$
   - **Cylindrical shell / Pre-fragmented matrix (`kCasingCylindricalShell`, `kCasingPreFragmentedMatrix`):** $v_G = \sqrt{2E}\,\sqrt{\dfrac{C/M}{1 + 0.5\,C/M}}$
   - **Open-face directional sandwich (`kCasingDirectionalOpenFace`, e.g., Claymore):**
     $$v_G = \frac{\sqrt{2E}}{\sqrt{\dfrac{(1 + 2 M/C)^3 + 1}{6(1 + M/C)} + \dfrac{M}{C}}}$$
2. **Mott (1947) Exponential Fragment Mass Distribution & Exact Active-Set Newton Conservation (`sampleMottFragmentMassKg`, `evalMottScaleMuSqrtKg`, `computeMottMassNormalizationScale`):**
   $$N(>m) = N_0 \exp\!\left(-\frac{\sqrt{m}}{\mu}\right) \implies m_i = \left(-\mu \ln(1 - u_i)\right)^2, \qquad \mathbb{E}[m] = 2\mu^2, \qquad \frac{\text{median}}{\text{mean}} = \frac{(\ln 2)^2}{2} \approx 0.240.$$
   When explicit `fragmentCount` and `casingMassKg` are given, $\mu = \sqrt{M / (2 N)}$; otherwise Mott's cylinder scaling $\mu = B\, t^{5/6} d^{1/3}(1 + t/d)$ (`mott_constant_b = 0.056`) is used. **Batch 6 Hardening:** `computeMottMassNormalizationScale()` executes an exact zero-allocation **active-set Newton solve** (converging monotonically in 2–3 passes, max 8 iterations) on the convex piecewise-linear floor equation $\sum_{i=0}^{N-1} \max(m_{\min},\, s \cdot m_{\text{raw},i}) = M_{\text{casing}}$ (`kExpMinShrapnelMassKg = 1e-5 kg`), guaranteeing **`0.00e+00` relative mass conservation error** identically on CPU and Metal 3.1 GPU.
3. **Sympathetic Detonation, Thermal Cook-Off & Oil-Slick Ignition Cascade:**
   Inside `ExplosionEngine::detonate()` and `step()`, every registered `SecondaryExplosiveHazard` (`AmmoCache`, `FuelDrumOrTank`, `OrdnanceShell`, `OilSlickPool`) is evaluated against both `sympatheticOverpressurePa` (immediate shock-to-detonation chain) and absorbed fireball thermal energy $\Delta T = F_{\text{therm}} A_{\text{surf}} t_{\text{pulse}} / C_{\text{therm}}$ (`cookoffTempK` / `fuelPoolIgnitionFluxWm2` -> delayed cook-off countdown). Additionally, detonating over a `kSurfFlagFlammableOil` slick sampled from `PhysicalFieldBus::surfaceLiquid()` automatically queues a secondary `kExplosiveFuelAirOilSlick` vapor-cloud burn, bounded safely by `max_cookoff_chain_depth = 8` with zero heap allocations.

### 5.4 `PhysicalFieldBus` Multi-Port Impulse & Field Publishing

| `PhysicalFieldBus` Port | Publisher | Emitted / Sampled Payloads |
|---|---|---|
| **`VelocityAndPressurePort`** | `ExplosionEngine` (producer + impulse ring) & `BallisticsEngine` (consumer + RPG backblast) | Azimuthal outward `PressureImpulseEventGpu` ring (up to `max_pressure_impulses_per_detonation`, flagged `kPressureFlagSupersonicShock`, `kPressureFlagStructuralHazard`, or `kPressureFlagAcousticOnly`), dedicated inward `kPressureFlagNegativeSuction` slot for `kExplosiveThermobaricFAE`, rearward RPG/ATGM backblast cone, and live 3D wind/density sampling during 6-DOF integration. |
| **`ThermalAndPhasePort`** | `ExplosionEngine` (producer) & `BallisticsEngine` (consumer) | Live expanding fireball heat flux (`kThermalIgniting`) for sympathetic hazards and environmental fire; local ambient temperature, humidity, and `rainRateMmHr` for black-powder misfire, barrel cooling, and laser Beer–Lambert attenuation. |
| **`SpectralIlluminantPort`** | `ExplosionEngine::detonate()` | Single-frame dominant `SpectralIlluminantSample` blackbody flash (`peakFireballTempK`, `luminousFluxCandelaPerKg * chargeMassKg`, `kIlluminantFlagDominant \| kIlluminantFlagCastsShadows`). |
| **`PorousSubstratePort`** | `ExplosionEngine::detonate()` & `fireDirectedEnergyBeam()` | Irreversible surface char/scorch feedback via `applySurfaceFeedback(posM, 0, charAmt, 0)`. |
| **`SurfaceLiquidPort`** | `BallisticsEngine` & `ExplosionEngine` | Wound `SurfaceDepositEventGpu` entrance back-spatter + exit forward-spray (`kLiquidSpeciesArterialBlood` / `kLiquidSpeciesVenousBlood`, `kDepositSourceWound`), burning oil-slick spray (`kLiquidSpeciesLampOil`, `kDepositFlagHotThermal \| kDepositFlagVolatile`), and wetness sampling for flintlock misfires. |

---

## 6. Complete Mirrored JSON Configuration Tables

### 6.1 [`ballistics_and_firearms_config.json`](../../Config/Combat/Ballistics/ballistics_and_firearms_config.json)

| Key | Type | Default | Valid Range | Meaning |
|---|---|---:|---|---|
| `schema_version` | `uint32` | `1` | `1` | Schema version |
| `max_active_projectiles` | `uint32` | `65536` | `[64, 1048576]` | Pre-allocated contiguous 64 B projectile slab |
| `max_weapon_instances` | `uint32` | `256` | `[1, 16384]` | Weapon runtime state capacity hint |
| `max_impact_events_per_step` | `uint32` | `8192` | `[16, 262144]` | Pre-reserved `BallisticImpactRecord` buffer |
| `max_acoustic_events_per_step` | `uint32` | `4096` | `[16, 262144]` | Acoustic arrival batch capacity hint |
| `max_spall_fragments_per_impact` | `uint32` | `16` | `[0, 128]` | Max backface spall fragments per wall perforation |
| `fixed_step_dt_sec` | `float` | `0.008333333` | `[0.0005, 0.05]` | Default 120 Hz fixed ballistic step $\Delta t$ (s) |
| `gravity_mps2` | `float[3]` | `[0, 0, -9.80665]` | `[-50, 50]` | World gravity vector ($\text{m/s}^2$) |
| `ambient_altitude_m` | `float` | `0.0` | `[-500, 30000]` | ISA altitude for air density (m) |
| `ambient_temperature_k` | `float` | `288.15` | `[180, 380]` | ISA baseline ambient temperature (K) |
| `ambient_relative_humidity` | `float` | `0.5` | `[0.0, 1.0]` | Ambient relative humidity |
| `ambient_pressure_pa` | `float` | `101325.0` | `[20000, 120000]` | Sea-level barometric pressure (Pa) |
| `earth_latitude_deg` | `float` | `45.0` | `[-90, 90]` | Latitude for Earth Coriolis acceleration (°) |
| `enable_wind_field_coupling` | `bool` | `true` | `true`/`false` | Samples live wind/density/T from `PhysicalFieldBus` |
| `enable_magnus_spin_drift` | `bool` | `true` | `true`/`false` | Enables Magnus crosswind force & Litz spin drift |
| `enable_coriolis` | `bool` | `true` | `true`/`false` | Enables Earth Coriolis deflection |
| `enable_swept_ccd` | `bool` | `true` | `true`/`false` | Enables zero-tunneling swept-segment CCD |
| `enable_ricochet` | `bool` | `true` | `true`/`false` | Enables Birkhoff/Hutchings obliquity ricochet |
| `enable_backface_spall` | `bool` | `true` | `true`/`false` | Enables backface spall cone on perforation |
| `enable_blood_deposit_emission` | `bool` | `true` | `true`/`false` | Pushes wound blood deposits to `PhysicalFieldBus` |
| `enable_barrel_thermal_drift` | `bool` | `true` | `true`/`false` | Widens weapon MOA as barrel heats |
| `enable_flintlock_wetness_misfire` | `bool` | `true` | `true`/`false` | Scales black-powder misfire with moisture/rain |
| `barrel_cookoff_temp_k` | `float` | `520.0` | `[380, 900]` | Closed-bolt thermal cook-off threshold (K) |
| `barrel_moa_drift_per_100k` | `float` | `1.85` | `[0.0, 30.0]` | MOA dispersion added per +100 K barrel temp |
| `magnus_lift_coeff` | `float` | `0.08` | `[0.0, 2.0]` | Aerodynamic Magnus lift coefficient $C_M$ |
| `max_yaw_drag_multiplier` | `float` | `4.5` | `[1.0, 12.0]` | Drag multiplier at 90° broadside tumble |
| `ricochet_critical_obliquity_scale` | `float` | `1.0` | `[0.1, 3.0]` | Global scale on critical grazing ricochet angles |
| `spall_energy_fraction` | `float` | `0.14` | `[0.0, 0.6]` | Fraction of deposited perforation KE given to spall |
| `blood_spray_base_volume_ml` | `float` | `18.0` | `[0.0, 500.0]` | Baseline wound blood spray volume (mL) |

### 6.2 [`explosions_and_fragmentation_config.json`](../../Config/Combat/Ballistics/explosions_and_fragmentation_config.json)

| Key | Type | Default | Valid Range | Meaning |
|---|---|---:|---|---|
| `schema_version` | `uint32` | `1` | `1` | Schema version |
| `max_active_explosions` | `uint32` | `256` | `[1, 16384]` | Pre-reserved active blast wave ring capacity |
| `max_registered_hazards` | `uint32` | `512` | `[1, 32768]` | Pre-reserved sympathetic/cook-off hazard pool |
| `max_shrapnel_per_detonation` | `uint32` | `16384` | `[0, 262144]` | Max Mott fragments spawned per detonation |
| `max_pressure_impulses_per_detonation` | `uint32` | `16` | `[0, 128]` | Blast impulse ring entries pushed per detonation |
| `max_cookoff_chain_depth` | `uint32` | `8` | `[0, 64]` | Max recursive sympathetic / oil-slick chain depth |
| `ambient_pressure_pa` | `float` | `101325.0` | `[20000, 120000]` | Ambient air pressure $P_0$ (Pa) |
| `ambient_speed_of_sound_mps` | `float` | `340.29` | `[150, 500]` | Ambient air sound speed (m/s) |
| `underwater_sound_speed_mps` | `float` | `1482.0` | `[1000, 2000]` | Seawater shock speed for Cole (1948) (m/s) |
| `sympathetic_overpressure_threshold_pa` | `float` | `350000.0` | `[10000, 5e7]` | Default immediate shock-initiation threshold (Pa) |
| `fuel_pool_ignition_flux_wm2` | `float` | `22000.0` | `[1000, 1e7]` | Radiant heat flux igniting fuel/oil pools ($\text{W/m}^2$) |
| `ammo_cookoff_temp_k` | `float` | `495.0` | `[350, 900]` | Default ammo cache thermal cook-off temp (K) |
| `default_casing_density_kg_m3` | `float` | `7850.0` | `[500, 20000]` | Default fragmenting steel casing density ($\text{kg/m}^3$) |
| `mott_constant_b` | `float` | `0.056` | `[0.005, 0.5]` | Mott (1947) material fragmentation constant $B$ |
| `default_blast_wave_lifetime_sec` | `float` | `3.0` | `[0.1, 30.0]` | Duration blast wave remains active on field bus (s) |
| `enable_field_bus_blast_injection` | `bool` | `true` | `true`/`false` | Registers `VelocityAndPressurePort` producer & impulses |
| `enable_field_bus_thermal_coupling` | `bool` | `true` | `true`/`false` | Registers `ThermalAndPhasePort` fireball producer |
| `enable_field_bus_illuminant_flash` | `bool` | `true` | `true`/`false` | Pushes detonation candela flash to `SpectralIlluminantPort` |
| `enable_mott_shrapnel_spawning` | `bool` | `true` | `true`/`false` | Enables Gurney + Mott fragment spawning |
| `enable_sympathetic_cookoff` | `bool` | `true` | `true`/`false` | Enables shock sympathetic & thermal cook-off cascades |
| `enable_fuel_slick_ignition` | `bool` | `true` | `true`/`false` | Auto-ignites flammable oil slicks on `SurfaceLiquidPort` |
| `enable_cratering` | `bool` | `true` | `true`/`false` | Computes & logs `CraterResult` geometry |

---

## 7. Copy-Paste C++20 & Metal GPU Examples

### 7.1 Coupled All-Era Firearms, Stratified Armor, Acoustic Crack & Mott Shrapnel Cascade (Pure C++20)

```cpp
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.hpp"
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"

#include <array>

void runBallisticsAndOrdnanceScenario( engine::core::ConfigRegistry& registry ) {
    using namespace engine::combat::ballistics;

    engine::core::fields::PhysicalFieldBus bus;

    // 1. Load strict mirrored configs via ConfigRegistry
    const auto balCfg = BallisticsAndFirearmsConfig::loadDefaultConfig( registry );
    const auto expCfg = ExplosionsAndFragmentationConfig::loadDefaultConfig( registry );
    if ( !balCfg || !expCfg ) {
        return;
    }

    BallisticsEngine ballistics( **balCfg );
    ExplosionEngine explosions( **expCfg );
    explosions.attachToFieldBus( bus );

    // 2. Register a 2-layer composite wall (10 mm ceramic + 12 mm RHA steel) at X = 120 m
    BallisticColliderGpu wall{};
    wall.shapeKind = kColliderPlaneSlab;
    wall.p0X = 120.0f; wall.p0Y = 0.0f; wall.p0Z = 1.5f;
    wall.normalX = -1.0f; wall.normalY = 0.0f; wall.normalZ = 0.0f;
    wall.radiusOrHalfWidth = 4.0f;
    wall.thicknessM = 0.022f;
    wall.colliderId = 101u;
    wall.materialKind = kMatRolledHomogeneousArmor;

    const std::array<ArmorLayerSpec, 2> compositeLayers = {
        makeMaterialArmorLayer( kMatCeramicComposite, 0.010f ),
        makeMaterialArmorLayer( kMatRolledHomogeneousArmor, 0.012f ),
    };
    (void)ballistics.addCollider( wall, compositeLayers );

    // 3. Fire a Suppressed Supersonic 5.56 Carbine and query Mach-cone crack vs muzzle arrival
    const FirearmSpec rifle = makeFirearmPreset( FirearmPresetId::SuppressedSupersonic556 );
    WeaponRuntimeState rifleState{};
    rifleState.ammoInMagazine = rifle.magazineCapacity;
    (void)ballistics.triggerWeapon( rifle, rifleState, { 0.0f, 0.0f, 1.5f }, { 1.0f, 0.0f, 0.0f }, &bus );

    // Query acoustic arrival for a listener 80 m downrange, 3 m off-axis
    const AcousticArrivalResultGpu audio = ballistics.queryAcousticArrival( 0u, { 80.0f, 3.0f, 1.5f } );
    (void)audio; // audio.hasBallisticCrack == 1 and audio.crackArrivalSec < audio.muzzleArrivalSec!

    // 4. Register a secondary ammo cache 4 m from an artillery shell detonation (sympathetic/cook-off)
    SecondaryExplosiveHazard ammoDump{};
    ammoDump.hazardId = 7u;
    ammoDump.kind = SecondaryHazardKind::AmmoCache;
    ammoDump.regime = kExplosiveTNT;
    ammoDump.posM = { 4.0f, 0.0f, 0.5f };
    ammoDump.chargeMassKg = 3.0f;
    ammoDump.casingMassKg = 4.5f;
    ammoDump.fragmentCount = 256u;
    (void)explosions.registerHazard( ammoDump );

    // 5. Detonate a 155 mm C4/RDX fragmentation shell -> spawns mass-conserved Mott shrapnel directly
    //    into BallisticsEngine and triggers FieldBus blast/thermal/illuminant + hazard cascade!
    DetonationDesc det{};
    det.posM = { 0.0f, 0.0f, 0.5f };
    det.dir = { 0.0f, 0.0f, 1.0f };
    det.regime = kExplosiveC4Rdx;
    det.casingGeometry = kCasingCylindricalShell;
    det.craterMedium = kCraterLooseSoil;
    det.chargeMassKg = 6.86f;
    det.casingMassKg = 36.0f;
    det.requestedFragmentCount = 1024u;
    det.deterministicSeed = 2026u;

    const DetonationResult detRes = explosions.detonate( det, &ballistics, &bus );
    (void)detRes; // detRes.gurneyVelocityMps, detRes.totalSpawnedFragmentMassKg == 36.0 kg, detRes.crater

    // 6. Step both engines synchronously (0 heap allocations)
    for ( int tick = 0; tick < 60; ++tick ) {
        explosions.step( (*balCfg)->fixedStepDtSec, &ballistics, &bus );
        ballistics.step( (*balCfg)->fixedStepDtSec, &bus );
    }
    explosions.detachFromFieldBus( bus );
}
```

### 7.2 Batched Metal 3.1 GPU Mott Shrapnel + 6-DOF Swept CCD Step (Objective-C++)

```objc
#import <Metal/Metal.h>
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.hpp"
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.hpp"

#include <vector>

bool runGpuShrapnelAndBallisticsBatch(
    id<MTLDevice> dev, id<MTLLibrary> balLib, id<MTLLibrary> expLib,
    std::span<const engine::combat::ballistics::BallisticColliderGpu> colliders ) {
    using namespace engine::combat::ballistics;

    constexpr uint32_t kFragCount = 4096u;
    ExplosionsMetalGpuBatch expGpu;
    BallisticsMetalGpuBatch balGpu;
    if ( !expGpu.initialize( dev, expLib, kFragCount, 1024u, 16u ) ||
         !balGpu.initialize( dev, balLib, kFragCount, uint32_t( std::max<size_t>( 1u, colliders.size() ) ) ) ) {
        return false;
    }

    const ExplosiveRegimePropsGpu tnt = makeExplosiveRegimeProps( kExplosiveTNT );
    ShrapnelSpawnParamsGpu sp{};
    sp.originX = 0.0f; sp.originY = 0.0f; sp.originZ = 1.5f;
    sp.gurneyVelMps = evalGurneyVelocityMps( tnt.gurneyConstantSqrt2EMps, 2.0f, 8.0f, kCasingCylindricalShell );
    sp.mottMuSqrtKg = evalMottScaleMuSqrtKg( 0.056f, 0.008f, 0.08f, 8.0f, kFragCount );
    sp.fragmentCount = kFragCount;
    sp.baseSeed = 42u;
    sp.startProjectileId = 1u;
    sp.ammoAndFlags = kAmmoMottShrapnel;
    sp.massNormalizationScale = computeMottMassNormalizationScale( sp, 8.0f );

    std::vector<ProjectileStateGpu> fragments( kFragCount );
    std::vector<ProjectileHitGpu> hits( kFragCount );
    double fragMs = 0.0, stepMs = 0.0;
    if ( !expGpu.dispatchGenerateMottShrapnel( sp, fragments, &fragMs ) ) {
        return false;
    }

    BallisticStepParamsGpu stepParams{};
    stepParams.dtSec = 1.0f / 120.0f;
    stepParams.stepFlags = kStepFlagEnableMagnus | kStepFlagEnableCoriolis | kStepFlagEnableSweptCcd;
    return balGpu.dispatchStep( fragments, colliders, stepParams, hits, &stepMs );
}
```

---

## 8. Troubleshooting Runbook & Live Apple M5 Max Verification Scorecard

### 8.1 Troubleshooting & Performance Runbook

| Symptom | Root Cause | Concrete Fix |
|---|---|---|
| **Flintlock / Matchlock / Smoothbore Cannon triggers return `panFlashQueued == true` with `projectilesSpawned == 0`** | Era-1 black-powder lock-time state machine (`6–110 ms`) defers discharge until `stepWeaponState()` drains `ignitionDelayRemainingSec`. | Call `ballistics.stepWeaponState(spec, state, dtSec, &bus)` every simulation tick even when the trigger is not pressed. |
| **Supersonic rifle reports `hasBallisticCrack == 0` in `queryAcousticArrival()`** | Listener lies behind the projectile's Mach cone (`emitDistAlong <= 0`) or local Mach dropped to `<= 1.02` at long range. | Place listener downrange of the muzzle beyond $d_\perp / \sqrt{M^2 - 1}$ or query while projectile remains supersonic. |
| **Steady-state heap allocation probe trips during `addCollider()` or `setGuidedTarget()`** | `colliders_` pre-reserves `256` entries on `initialize()` and grows dynamically if exceeded mid-frame; `targets_` grows on unseen target IDs. | Pre-size scene colliders and target pools during level load via `reserveColliders(N)` and `reserveTargets(M)`. |
| **`spawnProjectile()` returns `0` during massive artillery/shrapnel salvos** | Active pool reached `max_active_projectiles` (`65,536` default; fixed zero-alloc slab). | Raise `max_active_projectiles` via JSON override (up to `1,048,576`) or cap `max_shrapnel_per_detonation`. |
| **Closed-bolt HMG fires rounds with trigger released** | Sustained burst heated `state.barrelTempK >= barrel_cookoff_temp_k` (`520 K`). | Either model realistic heat discipline / barrel swap, set `isOpenBolt = true` for open-bolt LMGs, or tune `barrelThermalMassJPerK` / `barrelCoolingCoeffWPerK`. |
| **Detonation over oil slick does not trigger secondary fuel-air burn** | `PhysicalFieldBus::surfaceLiquid()` had no registered producer, `enable_fuel_slick_ignition == false`, or `chainDepth >= max_cookoff_chain_depth`. | Attach `SurfaceLiquidField` producer publishing `kSurfFlagFlammableOil` (or `kLiquidSpeciesLampOil`) with film/saturation `> 0.05` and verify `chainDepth < 8`. |

### 8.2 Live Apple M5 Max Verification Scorecard

Verified live on **Apple M5 Max** from `batch6_verify/BallisticsAndExplosionsTest.log` (`-std=c++20 -O3 -Wall -Wextra -Werror`) and `batch6_verify/Metal31_EditedShaders.log` (`metal3.1 -Wall -Werror` with **zero warnings** on both `BallisticsAndFirearms.metal` and `ExplosionsAndFragmentation.metal`):

| Suite | Live Apple M5 Max Verbatim Telemetry | Status |
| :--- | :--- | :---: |
| **Suite 0: ABI & Mirrored Configs** | Exact `64 B` / `48 B` / `32 B` / `24 B` POD ABI (`static_assert` verified on all 12 structs), strict mirrored JSON configs & `6` negative override checks (`UnknownKey`, `RangeViolation`, `SchemaVersionMismatch`, `TypeMismatch`) | **PASS** |
| **Suite 1: All-Era Firearms (All 6 Eras)** | Bows (longbow vs compound cam let-off + sling/recurve/crossbow/ballista/trebuchet), wet/dry flintlock pan delay & rain misfire vs percussion cap, 27-ball cannon canister, revolver cylinder-gap bleed, acoustic Mach crack separation (9mm subsonic vs 5.56 supersonic vs suppressed `.300 BLK` / `5.56`), shotgun chokes (`Cylinder > Modified > Full`), HMG barrel heating MOA drift & closed-bolt cook-off, mortar high-angle + Coriolis, RPG burn/backblast, ATGM 3D PN intercept, Mach-7 railgun zero-tunneling swept CCD (`10 mm` RHA), directed-energy laser rain Beer–Lambert attenuation | **PASS** |
| **Suite 2: 6-DOF External Ballistics** | `G7=528.3` vs `G1=386.3 m/s`, crosswind `wind drift=1.90m` vs analytical `oracle=1.90m`, Miller `Sg=2.40` (1:10" stable) vs `0.37` (unstable), destabilized `tumble loss=262.6 m/s` | **PASS** |
| **Suite 3: Terminal Ballistics** | `5.56 AP exit=350.8 m/s + 2 spall` through `10 mm RHA + 50 mm Oak + 80 mm Concrete`, `9mm stopped`, `StratifiedInterior` 4-layer bridge, steel (`6°`) & water (`5°`) ricochet, HP vs FMJ wound cavity & `3` `PhysicalFieldBus` blood deposits (`ArterialBlood` + `VenousBlood`) | **PASS** |
| **Suite 4: Explosions & Fragmentation** | Kingery–Bulmash `TNT Z=1 P=934.9 kPa` (plus spherical/hemispherical surface-burst benchmarks), `Friedlander err=4.79e-07`, `Gurney=1789.8 m/s`, active-set Newton **`Mott mass err=0.00e+00`** (`med/mean=0.253` vs theoretical `0.240`), `4-stage cook-off chain` verified (Primary FAE + Oil Slick + Sympathetic Ordnance + Delayed Thermal Ammo Cook-Off) | **PASS** |
| **Suite 5: Metal 3.1 `-Werror` GPU Parity & Zero-Alloc Proof** | `10,000`-fragment GPU Mott gen = **`0.029 ms`** (`err=1.23e-05`), `10x` 6-DOF + swept-CCD GPU step = **`1.141 ms`** (`err=1.71e-05`, `hits=6306`), `2048`-pt 4-regime blast field = **`0.113 ms`** (`err=5.03e-07`), **`0` steady-state allocs**, **`0 NaN/Inf`**, **`0 failures`** | **PASS** |
