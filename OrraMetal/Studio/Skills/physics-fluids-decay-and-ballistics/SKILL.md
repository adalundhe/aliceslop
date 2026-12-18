---
name: physics-fluids-decay-and-ballistics
description: "Use when simulating rigid bodies, fluids, 48-mode physical decay and aging, surface liquids, blast waves, aerodynamics, ballistics, explosions, vehicles, Cosserat ropes, or electromagnetism through PhysicsStudio. Covers detonate(), advancePhysicalDecay(), fireBallisticRound(), and PhysicalFieldBus coupling."
---

# Physics, fluids, 48-mode decay, and ballistics

`engine::api::PhysicsStudio` (`OrraMetal/Engine/API/PhysicsStudio.hpp`, config `OrraMetal/Engine/Config/API/physics_studio_config.json`) owns OrraMetal's rigid, articulated, continuum, fluid, decay, aero/blast, vehicle, rope/EM, ballistic, and explosion solvers. Core rigid (`ParallelSolver`, `TgsSoftCcdSolver`, `ScrewCcdAndSceneQueries`) defaults on; all Frontier and specialty solvers are opt-in `std::unique_ptr<T>` slots (`0 B` until enabled).

## Opt-in physics subsystems

| Area | Module (`OrraMetal/Engine/`) | What it models |
|---|---|---|
| 48-mode Decay & Aging | `Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp` | 48 built-in + unbounded custom physical aging/corrosion/biofilm/perforation mechanisms, coating-breach nucleation from `SurfaceDentGouge`, structural stress-concentration `Kt`, emissive/shadow-cutout/friction coupling |
| Surface Liquid Film | `Physics/Fluids/Frontier/SurfaceLiquidField.hpp` | Thin-film puddles, seepage, species-aware chemistry (rainwater, salt brine, corrosive acid, oil/blood), pore saturation, evaporation |
| Compressible Blast & Aero | `Physics/Frontier/CompressibleBlastField.hpp`, `AeroVortexField.hpp` | Supersonic shockwave propagation, Friedlander overpressure fronts, vortex shedding, drag/lift impulses |
| Ballistics & Firearms | `Combat/Ballistics/BallisticsAndFirearms.hpp` | External/terminal ballistics, drag curves, spin drift, wind/wetness coupling from `PhysicalFieldBus`, ricochet, penetration, black-powder ignition delay |
| Explosions & Fragmentation | `Combat/Ballistics/ExplosionsAndFragmentation.hpp` | TNT-equivalent regimes (`kExplosiveTNT`, etc.), casing geometry fragmentation, cratering by soil/rock medium, shrapnel injection into `BallisticsAndFirearms` |
| Vehicles & Machinery | `Physics/Vehicles/VehicleAndMachineryDynamics.hpp` | Multi-axle suspension, Pacejka-style tire grip, drivetrain/transmission, tracked/industrial machinery |
| Cosserat Ropes & EM | `Physics/Fields/CosseratRopesAndElectromagnetism.hpp` | Bend/twist Cosserat rods & cables, electromagnetic field forces, arcing, induced currents |
| Continuum & Fluids | `Physics/Fluids/Frontier/ApicFlipLiquid.hpp`, `OceanSpectrumCoupler.hpp`, `SparseFluidVdb.hpp`, `Physics/Frontier/MpmContinuum.hpp`, `XpbdSoftBodyCloth.hpp`, `Rigid/Frontier/FeatherstoneArticulation.hpp`, `MeshSdfBuoyancyCollider.hpp`, `Ragdoll/Frontier/` | APIC/FLIP liquids, JONSWAP ocean cascades, sparse VDB smoke/fire, MPM snow/mud/sand, XPBD cloth, Featherstone articulations, anatomical & Euphoria balance ragdolls |

## Single-call `detonate()` recipe

`physics.detonate(...)` couples `ExplosionEngine`, `CompressibleBlastField`, `AeroVortexField`, `BallisticsAndFirearms` shrapnel, `CrowdRagdollPool`, and `PhysicalFieldBus` in one unit-safe call:

```cpp
#include "Engine/API/PhysicsStudio.hpp"
using namespace engine::api;

PhysicsStudio physics;
(void)physics.initialize(configs);
(void)physics.enableExplosionsAndFragmentation();
(void)physics.enableCompressibleBlastField();
(void)physics.enableAeroVortexField();
(void)physics.enableBallisticsAndFirearms();
physics.bindPhysicalFieldBus(&fieldBus);

auto blast = physics.detonate(
    engine::units::Pos3Meters{ 12.0f, -4.0f, 1.2f },
    engine::units::Kilograms{ 2.5f },
    engine::combat::ballistics::kExplosiveTNT,
    engine::combat::ballistics::kCasingScoredSteel,
    engine::units::Kilograms{ 1.2f },
    /*requestedFragments=*/ 64u);
```

Peak overpressure and core radius scale physically from `cbrt(tntKg)`. When overpressure exceeds `35 kPa`, `kPressureFlagStructuralHazard` is tagged on `PhysicalFieldBus::velocityPressure()`, driving downstream lighting sway, camera trauma, audio blast SPL, and crowd panic.

## Advancing 48-mode decay (`advancePhysicalDecay()`)

```cpp
(void)physics.enableDecayAndAging();
auto stamps = physics.advancePhysicalDecay(
    engine::units::Seconds{ 3600.0f }, // or scaled via time_acceleration_scale
    /*envOverride=*/ nullptr,          // auto-enriches from PhysicalFieldBus!
    engine::units::Pos3Meters{ 12.0f, -4.0f, 0.0f });
```

When `envOverride` is `nullptr` and `PhysicalFieldBus` is bound, `advancePhysicalDecay()` automatically samples live temperature and rain rate from `thermalPhase()`, plus pore saturation, film thickness, salt-brine salinity (`kLiquidSpeciesSaltBrine`), and acid corrosivity (`kLiquidSpeciesAcidCorrosive` / `kSurfFlagCorrosive`) from `surfaceLiquid()`.

## Firing ballistic rounds

Call `physics.fireBallisticRound(preset, muzzlePosM, aimDir, ...)` after `enableBallisticsAndFirearms()`. Wind velocity and rain wetness are pulled automatically from `PhysicalFieldBus`.

## Bench labs and engine tests

- Bench labs (no game launch): `bench { lab: "rigid", do: "blast", with: { strengthNs: 1500 } }`, `bench { lab: "joints", settings: true }`, plus physics/fluid/ballistics labs listed by `bench {}`.
- Tests: `DecayAndAgingDeformationTest`, `SurfaceLiquidFieldTest`, `PressureAndBlastPhysicsTest`, `BallisticsAndExplosionsTest`, `VehicleAndMachineryTest`, `CosseratAndElectromagnetismTest`, `FrontierFluidsTest`, `FrontierPhysicsTest`, `FrontierCollisionTest`, `FrontierRagdollTest`, `PhysicsConcurrencyDeadlockAuditTest`.
