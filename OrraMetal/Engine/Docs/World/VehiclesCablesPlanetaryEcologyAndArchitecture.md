# Vehicles, Cosserat Cables, Electromagnetism, Planetary Ecology & Load-Bearing Architecture Reference Manual

> **Scope:** Authoritative engineering specification for OrraMetal's four Breadth Tier 1–4 physical-world simulation domains: **Vehicle & Machinery Dynamics** (wheeled Pacejka MF6.2, tracked Bekker-Wong, fixed-wing thin-airfoil, rotorcraft BEMT/VRS, watercraft Archimedes/Savitsky/hydrofoils, mechanical machinery), **Cosserat Elastic Rods, Electromagnetism & Pyrolysis Fire** (XPBD Cosserat rods, Kirchhoff circuits, Paschen arcing, magnetostatics/Curie/eddy drag, compartment flashover), **64-Bit Planetary Large-World, Mesoscale Weather & Living Ecology** (floating-origin sectors, WGS84 geodesy, US76 atmosphere, Yoshida4/RK4 orbital propagation, Coriolis/Ekman fronts, D8 watersheds & Lotka-Volterra food webs), and **Load-Bearing Procedural Architecture** (CGA split-grammar buildings/bridges/districts, static load-path equilibrium, progressive collapse cascades, `DestructionSystem` handoff).
>
> **Authoritative Source Files (Verified Verbatim on Disk):**
> - Vehicle & Machinery Dynamics: `Engine/Physics/Vehicles/VehicleAndMachineryDynamics.{h,hpp}`, `Engine/Config/Physics/Vehicles/vehicle_and_machinery_dynamics_config.json`, `tests/VehicleAndMachineryTest.mm`
> - Cosserat Ropes, Electromagnetism & Pyrolysis: `Engine/Physics/Fields/CosseratRopesAndElectromagnetism.{h,hpp}`, `Engine/Config/Physics/Fields/cosserat_ropes_and_electromagnetism_config.json`, `tests/CosseratAndElectromagnetismTest.mm`
> - Planetary Large-World, Weather & Ecology: `Engine/World/Planetary/PlanetaryAndLivingEcology.{h,hpp}`, `Engine/Config/World/Planetary/planetary_and_living_ecology_config.json`, `tests/PlanetaryAndEcologyTest.mm`
> - Load-Bearing Procedural Architecture: `Engine/World/Architecture/LoadBearingArchitecture.{h,hpp}`, `Engine/Config/World/Architecture/load_bearing_architecture_config.json`, `tests/LoadBearingArchitectureTest.mm`
> - Cross-Domain Coupling Bus: `Engine/Core/PhysicalFieldBus.{h,hpp}`
> - Related Manuals: [Volumetric Terrain, Clouds & Destruction](VolumetricTerrainCloudsAndDestruction.md), [World Partition & Cluster-LOD DAG](WorldPartitionAndClusterLodDag.md), [Rigid Solver, Joints & Articulations](../Physics/Rigid/RigidSolverJointsAndArticulations.md), [Multi-Scale Deformation](../Physics/Deformation/MultiScaleDeformationManual.md), [Config & Override Manual](../Core/ConfigAndOverrideManual.md), [Documentation Hub](../README.md)

---

## 1. Executive Architecture & `PhysicalFieldBus` Cross-Domain Synergy

All four subsystems are **header-only C++20 modules** paired with **C++20 / Metal 3.1 dual-compiled `.h` POD ABI headers**, strict RFC 8259 mirrored JSON configs (`schema_version = 1`), **0 bytes allocated when `enabled = false`**, and **0 steady-state heap allocations** during simulation ticks.

### 1.1 Coordinate & Physical Unit Contracts

| Domain | Namespace | World/API Units | Handedness & Frame | Steady-State Heap Allocs |
|---|---|---|---|---|
| **Vehicles & Machinery** | `engine::physics::vehicles` | SI (`m`, `kg`, `s`, `N`, `Pa`, `rad`) | Right-handed Z-up (`+X` forward, `+Y` left, `+Z` up; `+p` right-down, `+q` nose-down, `+r` nose-left) | `0` (`stepFixed` / `step` / `create*` inside pre-allocated slot pools) |
| **Cosserat & EM & Fire** | `engine::physics::fields` | SI (`m`, `kg`, `s`, `N`, `V`, `A`, `T`, `K`, `W`) | Right-handed Z-up (`gravity_mps2 = -9.80665`) | `0` (pre-reserved vectors & PCG scratch in `initialize`) |
| **Planetary & Ecology** | `engine::world::planetary` | SI `double` (`m`, `s`, `K`, `Pa`, `rad`, `days`) + `float` GPU PODs | 64-bit `SectorIndex` + `Double3` local meters; ECEF / WGS84 / ENU frames | `0` (pre-allocated weather/ecology grids & D8 `topoOrder_`) |
| **Load-Bearing Architecture** | `engine::world::architecture` | SI (`m`, `kg`, `N`, `Pa`, `MPa`, `GPa`, `J/m^2`); `makeDestructionHandoff` converts `m -> cm` (`kArchCmPerM = 100.0f`) | Right-handed Z-up | `0` (all topology & BFS scratch reserved at `configure`) |

### 1.2 4-Domain Architecture & `PhysicalFieldBus` Synergy Topology

The `engine::core::fields::PhysicalFieldBus` couples all four domains without header circularity through lock-free producer ports (`VelocityAndPressurePort`, `SurfaceLiquidPort`, `ThermalAndPhasePort`) while `LoadBearingArchitectureEngine` exchanges fracture payloads with `DestructionSystem` via `StructuralCollapseEvent` and `DestructionHandoffRecord`.

```mermaid
flowchart LR
    subgraph PLANET["PlanetaryAndLivingEcologySystem (64-Bit World, Weather, Ecology)"]
        FO["FloatingOriginFrame (SectorIndex + Double3, 4096 m sectors)"]
        SP["SphericalPlanetModel (WGS84, US76, Yoshida4/RK4, Solar)"]
        MW["Mesoscale Weather Grid (Coriolis + Ekman + Orographic + Fronts)"]
        LE["Living Ecology Grid (D8 Watershed + Succession + Lotka-Volterra)"]
        SP --> MW
        MW --> LE
    end

    subgraph BUS["engine::core::fields::PhysicalFieldBus (6-Port Zero-Alloc Bus)"]
        VP["VelocityAndPressurePort (32 B VelocityPressureSample + PressureImpulseEventGpu)"]
        SL["SurfaceLiquidPort (48 B SurfaceLiquidSample + 32 B SurfaceDepositEventGpu)"]
        TP["ThermalAndPhasePort (24 B ThermalSample)"]
    end

    subgraph CREM["CosseratAndElectromagnetismWorld"]
        ROD["Cosserat Elastic Rods (XPBD Stretch/Shear/Bend/Twist + Pulleys)"]
        EM["Kirchhoff Nodal PCG + Paschen Arcing + Magnetostatics/Eddy"]
        PYRO["Pyrolysis, Smoldering, Flaming & Compartment Flashover"]
        ROD --> EM
        EM --> PYRO
    end

    subgraph VEH["VehicleAndMachineryWorld (10 Typed Slot Pools)"]
        WH["Wheeled (Pacejka MF6.2 + ABS/TCS/ESP)"]
        TR["Tracked (Bekker-Wong Sinkage + Skid-Steer)"]
        AV["Aviation (Thin-Airfoil + Rotorcraft BEMT/VRS)"]
        WC["Watercraft (Archimedes + Savitsky + Hydrofoils)"]
        MC["Machinery (Gears, Belts, Winches, Pistons, Flywheels)"]
    end

    subgraph ARCH["LoadBearingArchitectureEngine"]
        CGA["CGA Split-Grammar (Buildings, Bridges, Street/Sewer Districts)"]
        EQ["Static Load-Path Equilibrium & Progressive Collapse Cascade"]
        HO["DestructionHandoffRecord (m -> cm, Material Slot)"]
        CGA --> EQ
        EQ --> HO
    end

    MW -- "attachToFieldBus: wind, rho, dP" --> VP
    MW -- "attachToFieldBus: T, RH, rain" --> TP
    PYRO -- "attachThermalProducer: T, heatFluxWm2" --> TP

    VP -- "wind drag & wildfire spread" --> CREM
    SL -- "wetness, saltwater bridge, water suppression" --> CREM
    TP -- "RH for Paschen breakdown, Curie heat" --> CREM

    VP -- "aero blast, wind & water current" --> VEH
    SL -- "wet asphalt mu & mud sinkage softening" --> VEH

    VP -. "overpressure -> applyBlastImpulse" .-> EQ
```

### 1.3 Fixed-Step Frame Execution Sequence Across Domains

```mermaid
sequenceDiagram
    participant App as "Simulation Host"
    participant Bus as "PhysicalFieldBus"
    participant Planet as "PlanetaryAndLivingEcologySystem"
    participant Crem as "CosseratAndElectromagnetismWorld"
    participant Veh as "VehicleAndMachineryWorld"
    participant Arch as "LoadBearingArchitectureEngine"

    App->>Bus: "beginFrame() (O(1) epoch bump)"
    App->>Planet: "step(dtSec) -> stepWeatherFixed + stepEcologyFixed"
    Note over Planet,Bus: "Producers publish live wind, density, temp, RH, rain via zero-alloc callbacks"
    App->>Crem: "step(dtSec, &bus)"
    Crem->>Bus: "sampleVelocityPressure / sampleSurfaceLiquid / sampleThermal"
    Note over Crem: "Rods -> Kirchhoff PCG + Paschen Arcs -> Magnetics -> Pyrolysis/Flashover"
    App->>Veh: "step(frameDtSec) -> fixedTimeStepSec substeps"
    Veh->>Bus: "sampleVelocityPressure (wind/current) + sampleSurfaceLiquid (wet mu/mud)"
    App->>Arch: "applyBlastImpulse / applyDecayKt / removeMember (event-driven)"
    Arch-->>App: "collapseEvents() -> makeDestructionHandoff() to DestructionSystem"
```

---

## 2. Vehicle & Machinery Dynamics (`VehicleAndMachineryDynamics`)

**Headers:** `Engine/Physics/Vehicles/VehicleAndMachineryDynamics.h`, `Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp`
**Config:** `Engine/Config/Physics/Vehicles/vehicle_and_machinery_dynamics_config.json` (load key `"Physics/Vehicles/VehicleAndMachineryDynamics"`)
**Namespace:** `engine::physics::vehicles`

### 2.1 Analytical Physics Kernels Reference

All core analytical formulas live in `VehicleAndMachineryDynamics.h` and compile cleanly in both C++20 and Metal 3.1 (`VehVec3` maps to `simd_float3` on CPU and `metal::float3` on GPU).

| Physics Model | Function Signature (`.h`) | Governing Equations & Invariants |
|---|---|---|
| **6-DOF Symplectic Rigid Body** | `integrateRigidBody6D(RigidBodyKinematics6D& body, float dtSec, float gravityMps2)` | Semi-implicit Euler translation + body-frame Euler gyroscopic coupling (`tau_net = tau - omega x (I * omega)`), exponential damping, angular rate safety clamp `50.0 rad/s`, exact body-frame exponential quaternion step `q(t+dt) = q(t) * exp(0.5 * omega * dt)`. |
| **Pacejka Magic Formula 6.2** | `evaluatePacejkaMf62(const PacejkaMf62Params& p, const PacejkaEvalInput& in) -> PacejkaEvalOutput` | Load sensitivity `dfz = clamp((Fz - Fz0)/Fz0, -0.95, 3.0)`, camber thrust (`pKy6`, `pKy7`), combined-slip weighting `G_xa = cos(rCx1 * atan(bXa * tan(alpha)))` and `G_yk = cos(rCy1 * atan(bYk * kappa))`, strict friction ellipse `(Fx/Dx)^2 + (Fy/Dy)^2 <= 1`, self-aligning torque `Mz = -trail * cos(atan(0.65 * bya)) * Fy`. |
| **Ackermann Steering** | `computeAckermannSteerAngles(float centerSteerRad, float wheelbaseM, float trackWidthM, float ackermannFactor, float& outLeftRad, float& outRightRad)` | Inner wheel turns sharper (`atan(L / max(0.25*W, R - W/2))`) vs outer (`atan(L / (R + W/2))`), linearly blended by `ackermannFactor in [0, 1]`. |
| **Bekker-Wong Soil Sinkage** | `evaluateBekkerSinkageAndCompaction(float normalLoadN, float trackWidthM, float contactLengthM, const BekkerSoilParams& soil, float wetnessSoftening01, float& outSinkageM, float& outCompactionResistanceN)` | `k_eq = max(500, (kc/b + kphi) * (1 - wetSoft))`, `z = clamp((p / k_eq)^(1/n), 0, 1.2)`, compaction resistance `R_c = b * k_eq * z^(n+1) / (n+1)`. |
| **Wong-Janosi-Hanamoto Track Shear** | `evaluateWongTrackShearStress(float normalPressurePa, float shearDispM, const BekkerSoilParams& soil) -> float` | `tau(j) = (c + p * tan(phi)) * (1 - exp(-|j| / K))` where `K = shearDeformationKm`. |
| **Thin-Airfoil + Post-Stall Flat Plate** | `evaluateThinAirfoilWithStall(const AirfoilParams& af, float alphaRad, float controlDeflectionRad, float flap01, float postStallBlendRad) -> AirfoilEvalOutput` | Attached lift `CL_att = clAlpha * (alpha - alpha0) + ctrlSlope * ctrl + flapClDelta * flap`; smoothstep post-stall blend into `CL_post = 0.92 * sin(2*alpha) + 0.25 * ctrl * cos(alpha)`; lifting-line induced drag `CDi = CL^2 / (pi * AR * e)` + separated `flatPlatePeakCd * sin^2(alpha)`. |
| **Rotorcraft BEMT & Leishman VRS** | `evaluateRotorInducedVelocityBemt(float thrustN, float airDensityKgM3, float diskAreaM2, float climbVelMps, float horizSpeedMps, float vrsAdvanceWashoutRatio, float& outVrsSeverity01, float& outHoverInducedVelMps) -> float` | Hover inflow `v_h = sqrt(T / (2*rho*A))`; exact climb/hover momentum theory (`muZ >= 0`) with Glauert forward reduction; windmill brake (`muZ <= -2`); Leishman quartic VRS polynomial (`-2 < muZ < 0`): `vi/vh = 1 - 1.125*muZ - 1.372*muZ^2 - 1.718*muZ^3 - 0.655*muZ^4`, washed out by horizontal advance `muX`. |
| **Froude Planing Blend & Savitsky Lift** | `evaluateFroudePlaningBlend(...) -> float`, `evaluateSavitskyPlaningLift(...) -> float`, `evaluateWaterjetThrust(...) -> float` | `Fn = v / sqrt(g * L_wl)`; Savitsky `CL0 = 0.012 * tau_deg^1.1`, `CL_beta = max(0.01, CL0 * (1 - 0.0065 * beta_deg))`, `L = 0.5 * rho * v^2 * B^2 * CL_beta * blend`; waterjet `T = m_dot * max(0, v_jet - v_in)` (reverse bucket `65%` efficiency). |
| **Gear Mesh, Capstan Belt & Piston** | `evaluateGearMeshTorque(...)`, `evaluateCapstanBeltTorqueLimit(...)`, `evaluateLinearPistonForce(...)` | Gear backlash deadzone `|theta_in - N*theta_out| <= backlash/2`, passive flank contact with directional efficiency `eta`; Euler-Eytelwein belt limit `tau_max = R * 2*T0 * (exp(mu*theta) - 1) / (exp(mu*theta) + 1)`; piston `F = P_cap*A_cap - P_rod*A_rod - c*v - F_coul * v/sqrt(v^2 + 1e-4)`. |

#### Post-Batch-4 Wheeled Drivetrain, Differential & Standstill Hardening (`VehicleAndMachineryDynamics.hpp`)

To guarantee rock-solid low-speed stability and exact energy dissipation across all surface friction regimes (`dry asphalt` through `ice`) without reducing the fixed timestep below `120 Hz`:
- **Semi-Implicit Wheel Spin & Zero-Crossing Brake Clamp:** Wheel angular integration folds the linearized tire slip stiffness into the effective wheel inertia (`kImplicit = pKx1 * Fz * R^2 / max(1, vRelax)`, `effInertia = max(0.1, I_w) + 0.5 * dt * kImplicit * exp(-10 * relaxedKappa^2)`) and applies a matched zero-crossing brake clamp (`if |omegaPostDrive| <= maxBrakeDelta -> omega = 0`), eliminating high-frequency wheel-spin sign flips under heavy ABS/handbrake stops.
- **Low-Speed Lateral & Self-Aligning Fade:** Lateral tire force `fyApplied` and self-aligning torque `mzAlignNm` smoothly ramp via `smoothstep(0.05, 0.45, speed)` so parked vehicles never jitter laterally on slopes or dry asphalt.
- **Launch Clutch, Differentials & Floor Clearance Guard:** Below `4.0 m/s`, drivetrain torque scales through a progressive launch-clutch/torque-converter envelope (`0.12 + 0.88 * smoothstep(idleRpm, idleRpm + 1350, rpm)`). Axle torque split honors `kDifferentialOpen`, `kDifferentialLimitedSlip` (`lsdPreloadNm` + `lsdViscousLockingNmS` clamped to `±(0.45 * |axleTorque| + lsdPreloadNm)`), and `kDifferentialLocked` (`±6000 Nm` coupling clamp). Ackermann steering enforces an inner-wheel turn-radius guard `max(0.25 * W, R - W/2)`, and chassis integration enforces `minZ = cgGround.heightM + chassisMinGroundClearanceM` to prevent suspension bottom-out tunneling.

### 2.2 Constants, Enums & Typed Handles

**Hard Limits (`.h`):** `kMaxVehicleWheels = 8`, `kMaxEngineTorquePoints = 12`, `kMaxTransmissionGears = 10`, `kMaxTrackRoadwheelsPerSide = 10`, `kMaxAeroSurfaces = 12`, `kMaxHullPanels = 32`, `kMaxHydrofoils = 8`, `kMaxGearStages = 8`.

| Enum (`uint32_t`) | Enumerators |
|---|---|
| `GroundSurfaceKind` | `kGroundSurfaceDryAsphalt (0)`, `kGroundSurfaceWetAsphalt (1)`, `kGroundSurfaceGravel (2)`, `kGroundSurfaceMud (3)`, `kGroundSurfaceSnow (4)`, `kGroundSurfaceIce (5)`, `kGroundSurfaceCustom (6)` |
| `DrivetrainLayout` | `kDrivetrainFwd (0)`, `kDrivetrainRwd (1)`, `kDrivetrainAwd (2)` |
| `DifferentialKind` | `kDifferentialOpen (0)`, `kDifferentialLimitedSlip (1)`, `kDifferentialLocked (2)` |
| `TransmissionMode` | `kTransmissionAutomatic (0)`, `kTransmissionManual (1)` |
| `AeroControlChannel` | `kAeroControlNone (0)`, `kAeroControlAileron (1)`, `kAeroControlElevator (2)`, `kAeroControlRudder (3)`, `kAeroControlFlap (4)` |
| `AircraftPropulsionKind` | `kPropulsionPropeller (0)`, `kPropulsionTurbojet (1)` |
| `WatercraftPropulsionKind` | `kWaterPropulsionPropeller (0)`, `kWaterPropulsionWaterjet (1)` |
| `PistonFluidKind` | `kPistonFluidHydraulic (0)`, `kPistonFluidPneumatic (1)` |

**Non-Swappable Generational Handles (`TypedDynamicsHandle<Tag>`):** `WheeledVehicleHandle`, `TrackedVehicleHandle`, `FixedWingHandle`, `RotorcraftHandle`, `WatercraftHandle`, `GearTrainHandle`, `BeltDriveHandle`, `CableWinchHandle`, `LinearPistonHandle`, `FlywheelHandle`. Each stores `{uint32_t index, uint32_t generation}` and exposes `valid()`.

### 2.3 Factory Presets & `VehicleAndMachineryWorld` API

Calibrated SI factory presets in `VehicleAndMachineryDynamics.hpp`:
- `makeSportsSedanSpec() -> WheeledVehicleSpec`: `1480 kg`, 4 wheels (`53%/47%` weight balance), 6-speed + R + N, RWD + rear LSD, ABS/TCS/ESP enabled.
- `makeArmoredTankSpec() -> TrackedVehicleSpec`: `34,000 kg`, 6 roadwheels per side, `0.60 m` wide × `4.50 m` track contact, neutral-turn skid steering.
- `makeLightTrainerAircraftSpec() -> FixedWingSpec`: `1050 kg`, 4 lifting surfaces (left/right wings with ailerons+flaps, horizontal stabilizer+elevator, vertical stabilizer+rudder).
- `makeUtilityHelicopterSpec() -> RotorcraftSpec`: `1600 kg`, 2-blade `5.20 m` radius main rotor at `390 RPM`, anti-torque tail rotor at `-6.20 m`.
- `makePlaningBoatSpec() -> WatercraftSpec`: `2200 kg`, 12 buoyancy panels (`9.6 m^3` total volume), `7.0 m` waterline length, `2.4 m` beam.
- `makeHydrofoilCraftSpec() -> WatercraftSpec`: `1400 kg`, 12 hull panels + 3 submerged hydrofoils (`-1.05 m` below CG).

**`VehicleAndMachineryWorld` Public Methods:**
- Lifecycle & Coupling: `initialize(cfg)`, `shutdown()`, `isEnabled()`, `config()`, `totalFixedSteps()`, `allocatedBytes()`, `attachPhysicalFieldBus(const PhysicalFieldBus*)`, `setGroundQueryCallback(GroundQueryFn, void*)`, `setWaterQueryCallback(WaterQueryFn, void*)`, `verifyAllStatesFinite()`.
- Pool CRUD (zero alloc inside configured capacities): `createWheeledVehicle` / `destroyWheeledVehicle`, `createTrackedVehicle` / `destroyTrackedVehicle`, `createFixedWing` / `destroyFixedWing`, `createRotorcraft` / `destroyRotorcraft`, `createWatercraft` / `destroyWatercraft`, `createGearTrain` / `destroyGearTrain`, `createBeltDrive` / `destroyBeltDrive`, `createCableWinch` / `destroyCableWinch`, `createLinearPiston` / `destroyLinearPiston`, `createFlywheel` / `destroyFlywheel`.
- Controls & State Accessors: `set*Controls(handle, controls)`, `*State(handle)` (const), and `*StateMutable(handle)` (for the 5 vehicle domains).
- Stepping: `stepFixed(float fixedDtSec)` (clamps `dt` to `[1e-4, 0.05]`), `step(float frameDtSec) -> uint32_t` (accumulator-driven substeps capped by `maxSubstepsPerCall`).

### 2.4 Mirrored JSON Configuration (`vehicle_and_machinery_dynamics_config.json`)

**Cross-field validation invariants (`fromConfig`):** `planing_froude_onset < planing_froude_full` and `friction_ice <= friction_dry_asphalt`.

| JSON Key | C++ Field (`VehicleAndMachineryDynamicsConfig`) | Default | Validated Range |
|---|---|---|---|
| `schema_version` | *(checked = 1)* | `1` | `1` |
| `enabled` | `enabled` | `true` | `bool` |
| `enable_physical_field_bus_integration` | `enablePhysicalFieldBusIntegration` | `true` | `bool` |
| `enable_surface_wetness_from_field_bus` | `enableSurfaceWetnessFromFieldBus` | `true` | `bool` |
| `enable_aero_blast_from_field_bus` | `enableAeroBlastFromFieldBus` | `true` | `bool` |
| `enable_water_current_from_field_bus` | `enableWaterCurrentFromFieldBus` | `true` | `bool` |
| `fixed_time_step_sec` | `fixedTimeStepSec` | `0.0083333333` | `[1e-4, 0.05]` |
| `max_substeps_per_call` | `maxSubstepsPerCall` | `8` | `[1, 64]` |
| `gravity_mps2` | `gravityMps2` | `9.80665` | `[0.1, 50.0]` |
| `default_air_density_kg_m3` | `defaultAirDensityKgM3` | `1.225` | `[0.05, 10.0]` |
| `default_water_density_kg_m3` | `defaultWaterDensityKgM3` | `1025.0` | `[500.0, 1500.0]` |
| `max_wheeled_vehicles` | `maxWheeledVehicles` | `16` | `[0, 1024]` |
| `max_tracked_vehicles` | `maxTrackedVehicles` | `8` | `[0, 1024]` |
| `max_fixed_wing_aircraft` | `maxFixedWingAircraft` | `8` | `[0, 1024]` |
| `max_rotorcraft` | `maxRotorcraft` | `8` | `[0, 1024]` |
| `max_watercraft` | `maxWatercraft` | `8` | `[0, 1024]` |
| `max_gear_trains` | `maxGearTrains` | `16` | `[0, 4096]` |
| `max_belt_drives` | `maxBeltDrives` | `16` | `[0, 4096]` |
| `max_cable_winches` | `maxCableWinches` | `16` | `[0, 4096]` |
| `max_linear_pistons` | `maxLinearPistons` | `16` | `[0, 4096]` |
| `max_flywheels` | `maxFlywheels` | `16` | `[0, 4096]` |
| `friction_dry_asphalt` | `frictionDryAsphalt` | `1.0` | `[0.05, 2.5]` |
| `friction_wet_asphalt` | `frictionWetAsphalt` | `0.65` | `[0.05, 2.5]` |
| `friction_gravel` | `frictionGravel` | `0.58` | `[0.05, 2.5]` |
| `friction_mud` | `frictionMud` | `0.36` | `[0.05, 2.5]` |
| `friction_snow` | `frictionSnow` | `0.30` | `[0.05, 2.5]` |
| `friction_ice` | `frictionIce` | `0.14` | `[0.02, 2.5]` |
| `abs_target_slip_ratio` | `absTargetSlipRatio` | `0.11` | `[0.02, 0.45]` |
| `abs_release_gain` | `absReleaseGain` | `8.0` | `[0.1, 20.0]` |
| `tcs_target_slip_ratio` | `tcsTargetSlipRatio` | `0.14` | `[0.02, 0.50]` |
| `esp_yaw_rate_deadband_rad_s` | `espYawRateDeadbandRadS` | `0.08` | `[0.005, 1.0]` |
| `esp_brake_gain` | `espBrakeGain` | `2400.0` | `[0.0, 20000.0]` |
| `esp_understeer_gradient` | `espUndersteerGradient` | `0.0025` | `[-0.02, 0.05]` |
| `tire_relaxation_min_speed_mps` | `tireRelaxationMinSpeedMps` | `1.5` | `[0.1, 10.0]` |
| `mud_sinkage_wetness_softening` | `mudSinkageWetnessSoftening` | `0.55` | `[0.0, 0.90]` |
| `track_slewing_friction_scale` | `trackSlewingFrictionScale` | `0.72` | `[0.1, 2.0]` |
| `vrs_advance_washout_speed_ratio` | `vrsAdvanceWashoutSpeedRatio` | `0.35` | `[0.08, 2.0]` |
| `vrs_max_thrust_loss_fraction` | `vrsMaxThrustLossFraction` | `0.42` | `[0.0, 0.85]` |
| `airfoil_post_stall_blend_rad` | `airfoilPostStallBlendRad` | `0.08` | `[0.015, 0.50]` |
| `planing_froude_onset` | `planingFroudeOnset` | `0.50` | `[0.1, 2.0]` |
| `planing_froude_full` | `planingFroudeFull` | `1.25` | `[0.2, 4.0]` |
| `wave_slam_damping_coeff` | `waveSlamDampingCoeff` | `0.85` | `[0.0, 5.0]` |
| `hydrofoil_ventilation_depth_chords` | `hydrofoilVentilationDepthChords` | `0.60` | `[0.05, 3.0]` |
| `hydraulic_oil_bulk_modulus_pa` | `hydraulicOilBulkModulusPa` | `1500000000.0` | `[1e6, 1e10]` |
| `pneumatic_polytropic_gamma` | `pneumaticPolytropicGamma` | `1.4` | `[1.0, 2.0]` |
| `gear_mesh_default_stiffness_nm_rad` | `gearMeshDefaultStiffnessNmRad` | `18000.0` | `[10.0, 1e7]` |
| `gear_mesh_default_damping_nms_rad` | `gearMeshDefaultDampingNmsRad` | `45.0` | `[0.0, 1e5]` |

---

## 3. Cosserat Elastic Rods, Electromagnetism & Pyrolysis Fire (`CosseratRopesAndElectromagnetism`)

**Headers:** `Engine/Physics/Fields/CosseratRopesAndElectromagnetism.h`, `Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp`
**Config:** `Engine/Config/Physics/Fields/cosserat_ropes_and_electromagnetism_config.json` (load key `"Physics/Fields/CosseratRopesAndElectromagnetism"`)
**Namespace:** `engine::physics::fields`

### 3.1 Shared CPU/GPU POD ABI Table

| POD Struct (`.h`) | Verified `sizeof` | Purpose & Key Fields |
|---|---|---|
| `CosseratNodeGpu` | **`48 B`** | `pos{X,Y,Z}`, `invMass`, `vel{X,Y,Z}`, `radiusM`, `tensionN`, `temperatureK`, `wetness01`, `flags` |
| `CosseratElementGpu` | **`48 B`** | Orientation `quat{X,Y,Z,W}`, `restDarboux{X,Y,Z}`, `restLengthM`, `nodeA`, `nodeB`, `rodId`, `flags` |
| `ElectricalArcSegmentGpu` | **`32 B`** | `start{X,Y,Z}`, `currentAmp`, `end{X,Y,Z}`, `temperatureK` (stepped-leader arc geometry for VFX/audio/light) |
| `MagneticBodyGpu` | **`48 B`** | `pos{X,Y,Z}`, `curieTempK`, `moment{X,Y,Z}`, `susceptibility`, `vel{X,Y,Z}`, `conductivitySm` |
| `CombustionCellGpu` | **`48 B`** | `pos{X,Y,Z}`, `temperatureK`, `fuelMassKg`, `volatileMassKg`, `charMassKg`, `oxygenFrac01`, `heatReleaseRateW`, `wetness01`, `phase`, `fuelKind` |

### 3.2 Enums & Physical Reference Models

| Enum (`uint32_t`) | Enumerators |
|---|---|
| `CosseratRodKind` | `kRodKindRope (0)`, `kRodKindSteelCable (1)`, `kRodKindLinkedChain (2)`, `kRodKindGrapplingHook (3)`, `kRodKindFireHose (4)`, `kRodKindHelicalSpring (5)` |
| `CosseratRodFlags` | `kRodFlagNone (0)`, `kRodFlagActive (1<<0)`, `kRodFlagSnapped (1<<1)`, `kRodFlagTensionOnly (1<<2)`, `kRodFlagPressurized (1<<3)`, `kRodFlagConductive (1<<4)`, `kRodFlagPulleyContact (1<<5)` |
| `CircuitElementKind` | `kCircuitElemResistor (0)`, `kCircuitElemWire (1)`, `kCircuitElemSwitch (2)`, `kCircuitElemBattery (3)`, `kCircuitElemFuse (4)`, `kCircuitElemWetSurfaceBridge (5)`, `kCircuitElemArcChannel (6)` |
| `FuseState` | `kFuseIntact (0)`, `kFuseTripped (1)`, `kFuseMelted (2)` |
| `SurfaceInsulationKind` | `kSurfaceInsulationDryRubber (0)`, `kSurfaceInsulationDryWood (1)`, `kSurfaceInsulationWetStone (2)`, `kSurfaceInsulationSaltwaterPuddle (3)`, `kSurfaceInsulationMetal (4)` |
| `MagneticBodyKind` | `kMagKindPermanentDipole (0)`, `kMagKindSolenoid (1)`, `kMagKindFerromagnetic (2)`, `kMagKindConductiveEddy (3)` |
| `PyrolysisFuelKind` | `kFuelKindNone (0)`, `kFuelKindWood (1)`, `kFuelKindCloth (2)`, `kFuelKindOilSlick (3)`, `kFuelKindCoal (4)`, `kFuelKindDryGrass (5)` |
| `CombustionPhase` | `kCombustionCold (0)`, `kCombustionPyrolyzing (1)`, `kCombustionSmoldering (2)`, `kCombustionFlaming (3)`, `kCombustionFlashover (4)`, `kCombustionExtinguished (5)`, `kCombustionCharredOut (6)` |

#### Cosserat, Kirchhoff, Paschen & Pyrolysis Physics Reference

| Subsystem | Governing Formulation & Published Constants |
|---|---|
| **Cosserat Elastic Rods** | Bishop/Darboux quaternion frames `(d1, d2, d3)` with XPBD stretch (`E*A`), shear (`G*A`), bend (`E*I`), and twist (`G*J`) compliance; exact helix curvature `kappa = r/(r^2+b^2)` and torsion `tau = b/(r^2+b^2)` in `addHelicalSpring`; tension snapping when `T > ultimateTensileForceN` releasing `cable_recoil_energy_fraction` (`0.75`); grapple reel-in/out (`setGrappleReelRate`); pressurized hose stiffening (`fire_hose_pressure_stiff_gain = 12.0`). |
| **Kirchhoff Nodal Solver** | Modified nodal conductance matrix solved via preconditioned Conjugate Gradient (`kirchhoff_max_iterations = 128`, residual `1e-5 V`, zero steady-state allocations using pre-sized `kirchhoff{DiagG,Rhs,Sol,R,Z,P,Ap}_` buffers). Supports Thévenin voltage sources, switches, Joule-heated melting fuses (`fuseCurrentRatingA`, `fuseTripTempK`), and dynamic `kCircuitElemWetSurfaceBridge` conductances driven by `PhysicalFieldBus::surfaceLiquid()`. |
| **Paschen / Peek Dielectric Breakdown** | `computeAirBreakdownFieldVPerM(d, rh) = air_breakdown_dry_v_per_m * max(0.1, 1 - air_breakdown_humidity_slope * rh) * (1 + 0.0301 / sqrt(d))` with `3.0e6 V/m` dry air baseline, stepped-leader arc channels (`arc_stepped_leader_segments = 8`, `arc_channel_resistance_ohm = 12.0`), and thermal ignition handoff to nearby combustion cells (`arc_thermal_ignition_gain`). |
| **Magnetostatics & Eddy Braking** | Dipole-dipole forces/torques with `kMu0OverFourPi = 1e-7`, minimum separation clamp `magnetic_min_separation_m = 0.02 m`, circuit-linked solenoids (`linkedCircuitBranchId`), ferromagnetic susceptibility with Curie-point demagnetization (`curieTempK = 1043 K` iron default), and velocity-opposed conductive eddy-current drag (`eddy_current_drag_gain = 1.0`). |
| **Pyrolysis & Compartment Flashover** | Built-in SFPE/NIST `FuelKinetics`: Wood (`T_pyro=553.15 K`, `T_ign=623.15 K`, `17.0 MJ/kg`, `22%` char), Cloth (`503.15 K / 563.15 K / 16.5 MJ/kg`), Oil Slick (`353.15 K / 483.15 K / 42.0 MJ/kg`), Coal (`653.15 K / 723.15 K / 29.0 MJ/kg`, `60%` char), Dry Grass (`493.15 K / 543.15 K / 15.5 MJ/kg`). Enclosed compartments (`roomId in [1..63]`) transition to `kCombustionFlashover` above `flashover_temp_k = 873.15 K` or `flashover_heat_flux_wm2 = 20000 W/m^2`. |

#### Cosserat XPBD Constraint & Environmental Coupling Hardening (`CosseratRopesAndElectromagnetism.hpp`)

- **Decoupled Material-Frame Stretch-Shear & Angular Coupling:** Each Cosserat element projects `(xB - xA)/L - d3` into the local material basis `(d1, d2, d3)` with XPBD compliance `alphaTilde = alpha / h^2`, propagating transverse shear impulses directly back into the element quaternion via the exact angular Jacobian `dThetaW = (d2 * (-dLam1) + d1 * dLam2) * wq`. Unilateral `kRodFlagTensionOnly` chains/slack ropes suppress compressive impulses whenever element length is below rest length.
- **Kugelstadt & Schömer Darboux Bend-Twist with Hemisphere Continuity:** Adjacent element frames evaluate the relative quaternion `qErr = conj(qA) * qB` with sign continuity `phi = (qErr.w < 0) ? -1 : 1` against `restDarboux`, avoiding double-cover sign flips during plectoneme twist-to-writhe buckling.
- **Wet-Rod Mass Scaling & Pressurized Hose Thrust:** Sampled `SurfaceLiquidPort` wetness scales node inverse mass via `baseInvMass / (1 + 0.35 * wetness01)` for realistic soaked rope sag, while pressurized `kRodKindFireHose` rods boost bending stiffness by `fire_hose_pressure_stiff_gain` and apply free-nozzle reactive thrust + swirl.

```mermaid
stateDiagram-v2
    [*] --> Cold
    Cold --> Pyrolyzing : "tempK >= kin.pyrolysisTempK"
    Pyrolyzing --> Flaming : "tempK >= kin.ignitionTempK and O2 >= minOxygenFlamingFrac and volatiles > 0"
    Pyrolyzing --> Smoldering : "charMass > 1e-4 and tempK >= 520 K and O2 >= 0.04"
    Flaming --> Flashover : "roomId > 0 and upperGasTempK >= 873.15 K or flux >= 20000 W/m^2"
    Flashover --> Flaming : "ventilation cooling or suppression"
    Flaming --> Smoldering : "volatiles depleted, char remains"
    Flaming --> Extinguished : "wetness01 >= 0.70 and heatReleaseW < 5 W"
    Pyrolyzing --> Extinguished : "water or foam suppression"
    Smoldering --> Extinguished : "water suppression"
    Smoldering --> CharredOut : "fuel, volatiles and char <= 1e-5 kg"
    Flaming --> CharredOut : "fuel, volatiles and char <= 1e-5 kg"
    Extinguished --> Pyrolyzing : "reheated above pyrolysisTempK"
```

### 3.3 `CosseratAndElectromagnetismWorld` Public API

- **Lifecycle & Bus:** `initialize(cfg)`, `shutdown()`, `clearDynamicEntities()`, `isInitialized()`, `config()`, `telemetry()`, `stepCount()`, `allocatedBytes()`, `attachThermalProducer(PhysicalFieldBus&)`, `detachThermalProducer()`, `step(float dtSec, const PhysicalFieldBus* bus = nullptr)`.
- **Cosserat Rods:** `addRod(desc)`, `addHelicalSpring(...)`, `addPulleyObstacle(centerM, radiusM, frictionCoeff = -1.0f)`, `setRodNodePosition`, `setRodNodeMass`, `setRodElementOrientation`, `setGrappleReelRate`, `setFireHosePressure`, `rodCount`, `rodNodeCount`, `rodElementCount`, `rodNodePosition`, `rodNodeVelocity`, `rodElementOrientation`, `isRodSnapped`, `rodTotalArcLength`, `rodTotalRestLength`, `rodIntegratedTwistRad`, `exportRodNodeGpu`.
- **Circuits & Arcs:** `addCircuitNode(desc)`, `addCircuitBranch(desc)`, `setCircuitNodeVoltage`, `setSwitchClosed`, `setBranchResistance`, `resetFuse`, `circuitNodeVoltage`, `circuitBranchCurrent`, `circuitBranchPowerW`, `circuitBranchTemperatureK`, `circuitFuseState`, `activeArcSegments()`, `computeAirBreakdownFieldVPerM(gapDistanceM, relativeHumidity01)`.
- **Magnetostatics:** `addMagneticBody(desc)`, `setMagneticBodyTemperature`, `setMagneticBodyVelocity`, `setSolenoidCurrent`, `magneticBodyForceN`, `magneticBodyTorqueNm`, `magneticBodyMomentAm2`, `magneticBodyPositionM`, `magneticBodyVelocityMps`, `magneticBodyTemperatureK`, `sampleMagneticFieldT(worldPosM, excludeBodyId = kInvalidFieldEntityId)`.
- **Pyrolysis & Fire:** `addCombustionCell(desc)`, `igniteCombustionCell(cellId, pilotTempK = 920.0f, pilotVolatileKg = 0.04f)`, `applyCombustionSuppression(cellId, waterMm, foam01)`, `exportCombustionCellGpu`, `combustionTemperatureK`, `combustionPhase`, `combustionHeatReleaseW`, `combustionVolatileMassKg`, `combustionFuelMassKg`, `isRoomFlashoverActive(roomId)`, `roomGasTemperatureK(roomId)`, `roomRadiantFluxWm2(roomId)`.

### 3.4 Mirrored JSON Configuration (`cosserat_ropes_and_electromagnetism_config.json`)

**Cross-field invariant:** `min_oxygen_flaming_frac <= ambient_oxygen_frac`.

| JSON Key | C++ Field | Default | Validated Range |
|---|---|---|---|
| `schema_version` | *(checked = 1)* | `1` | `1` |
| `enabled` | `enabled` | `true` | `bool` |
| `enable_cosserat_ropes` | `enableCosseratRopes` | `true` | `bool` |
| `enable_electromagnetism` | `enableElectromagnetism` | `true` | `bool` |
| `enable_pyrolysis_fire` | `enablePyrolysisFire` | `true` | `bool` |
| `fixed_substeps_per_step` | `fixedSubstepsPerStep` | `8` | `[1, 64]` |
| `cosserat_solver_iterations` | `cosseratSolverIterations` | `4` | `[1, 32]` |
| `gravity_mps2` | `gravityMps2` | `-9.80665` | `[-50.0, 50.0]` |
| `rod_linear_damping_per_s` | `rodLinearDampingPerS` | `0.35` | `[0.0, 30.0]` |
| `rod_angular_damping_per_s` | `rodAngularDampingPerS` | `0.55` | `[0.0, 30.0]` |
| `cable_recoil_energy_fraction` | `cableRecoilEnergyFraction` | `0.75` | `[0.0, 1.0]` |
| `pulley_friction_coeff` | `pulleyFrictionCoeff` | `0.25` | `[0.0, 2.0]` |
| `fire_hose_pressure_stiff_gain` | `fireHosePressureStiffGain` | `12.0` | `[0.0, 100.0]` |
| `max_rods` | `maxRods` | `64` | `[0, 4096]` |
| `max_rod_nodes` | `maxRodNodes` | `2048` | `[0, 65536]` |
| `max_rod_elements` | `maxRodElements` | `2048` | `[0, 65536]` |
| `max_pulley_obstacles` | `maxPulleyObstacles` | `64` | `[0, 2048]` |
| `max_circuit_nodes` | `maxCircuitNodes` | `256` | `[0, 8192]` |
| `max_circuit_branches` | `maxCircuitBranches` | `512` | `[0, 16384]` |
| `max_arc_segments` | `maxArcSegments` | `256` | `[0, 4096]` |
| `kirchhoff_max_iterations` | `kirchhoffMaxIterations` | `128` | `[4, 1024]` |
| `kirchhoff_residual_tolerance_v` | `kirchhoffResidualToleranceV` | `1e-5` | `[1e-8, 0.1]` |
| `air_breakdown_dry_v_per_m` | `airBreakdownDryVPerM` | `3000000.0` | `[1e5, 1e7]` |
| `air_breakdown_humidity_slope` | `airBreakdownHumiditySlope` | `0.45` | `[0.0, 0.9]` |
| `wet_saltwater_conductivity_sm` | `wetSaltwaterConductivitySm` | `5.0` | `[0.1, 100.0]` |
| `wet_stone_conductivity_sm` | `wetStoneConductivitySm` | `0.08` | `[1e-4, 10.0]` |
| `dry_insulator_conductivity_sm` | `dryInsulatorConductivitySm` | `1e-12` | `[1e-15, 1e-6]` |
| `arc_stepped_leader_segments` | `arcSteppedLeaderSegments` | `8` | `[2, 32]` |
| `arc_channel_resistance_ohm` | `arcChannelResistanceOhm` | `12.0` | `[0.01, 1e4]` |
| `arc_thermal_ignition_gain` | `arcThermalIgnitionGain` | `1.0` | `[0.0, 10.0]` |
| `max_magnetic_bodies` | `maxMagneticBodies` | `128` | `[0, 4096]` |
| `magnetic_min_separation_m` | `magneticMinSeparationM` | `0.02` | `[1e-4, 1.0]` |
| `eddy_current_drag_gain` | `eddyCurrentDragGain` | `1.0` | `[0.0, 100.0]` |
| `max_combustion_cells` | `maxCombustionCells` | `256` | `[0, 16384]` |
| `combustion_cell_size_m` | `combustionCellSizeM` | `0.5` | `[0.05, 10.0]` |
| `ambient_oxygen_frac` | `ambientOxygenFrac` | `0.21` | `[0.05, 0.5]` |
| `min_oxygen_flaming_frac` | `minOxygenFlamingFrac` | `0.12` | `[0.01, 0.25]` |
| `convective_heat_transfer_wm2k` | `convectiveHeatTransferWm2K` | `18.0` | `[0.5, 200.0]` |
| `radiative_spread_factor` | `radiativeSpreadFactor` | `0.85` | `[0.0, 5.0]` |
| `wind_spread_gain` | `windSpreadGain` | `1.6` | `[0.0, 10.0]` |
| `water_suppression_cooling_w_per_mm` | `waterSuppressionCoolingWPerMm` | `3500.0` | `[10.0, 50000.0]` |
| `flashover_temp_k` | `flashoverTempK` | `873.15` | `[650.0, 1400.0]` |
| `flashover_heat_flux_wm2` | `flashoverHeatFluxWm2` | `20000.0` | `[5000.0, 100000.0]` |

---

## 4. 64-Bit Planetary Large-World, Mesoscale Weather & Living Ecology (`PlanetaryAndLivingEcology`)

**Headers:** `Engine/World/Planetary/PlanetaryAndLivingEcology.h`, `Engine/World/Planetary/PlanetaryAndLivingEcology.hpp`
**Config:** `Engine/Config/World/Planetary/planetary_and_living_ecology_config.json` (load key `"World/Planetary/PlanetaryAndLivingEcology"`)
**Namespace:** `engine::world::planetary`

### 4.1 Shared POD ABI & Enums

| POD Struct (`.h`) | Verified `sizeof` | Scope & Purpose |
|---|---|---|
| `CameraRelativeTransformGpu` | **`32 B`** | C++20 / Metal 3.1 camera-relative `float3` narrowed after exact 64-bit `deltaMeters` subtraction + `uniformScale` + `rotQuat` |
| `WeatherCellGpu` | **`32 B`** | C++20 / Metal 3.1 synoptic weather texel (`wind{East,North}`, `verticalVel`, `pressureAnomalyPa`, `temperatureK`, `precipRateMmHr`, `snowDepthM`, `lightningFlashRateHz`) |
| `EcologyCellGpu` | **`32 B`** | C++20 / Metal 3.1 ecology texel (`soilMoisture01`, `riverDischargeM3S`, `vegetationBiomass01`, `canopyCover01`, `ashNutrients01`, `preyDensity`, `successionStage`, `biomeType`) |
| `Double3` | **`24 B`** | Host-only 64-bit Cartesian vector (`double x, y, z`) |
| `SectorIndex` | **`24 B`** | Host-only 64-bit integer sector coordinates (`int64_t x, y, z`) |
| `WorldCoord64` | **`48 B`** | Canonical large-world coordinate: `SectorIndex sector` + `Double3 localM` (`[-sectorSize/2, +sectorSize/2)`) |

**Fixed Caps:** `kMaxOriginShiftListeners = 32`, `kMaxActiveCyclones = 16`, `kMaxActiveWeatherFronts = 16`, `kMaxWeatherGridDim = 256`.

| Enum (`uint32_t`) | Enumerators |
|---|---|
| `AtmosphereLayer` | `kAtmoTroposphere (0)`, `kAtmoTropopause (1)`, `kAtmoStratosphereLower (2)`, `kAtmoStratosphereUpper (3)`, `kAtmoStratopause (4)`, `kAtmoMesosphereLower (5)`, `kAtmoMesosphereUpper (6)`, `kAtmoThermosphere (7)`, `kAtmoExosphere (8)` |
| `SuccessionStage` | `kSuccessionAsh (0)`, `kSuccessionPioneerGrass (1)`, `kSuccessionShrubland (2)`, `kSuccessionYoungForest (3)`, `kSuccessionClimaxCanopy (4)` |
| `BiomeType` | `kBiomeBarrenRock (0)`, `kBiomeTundraSnow (1)`, `kBiomeDesertSteppe (2)`, `kBiomeGrassland (3)`, `kBiomeTemperateForest (4)`, `kBiomeRainforest (5)`, `kBiomeWetlandRiparian (6)`, `kBiomeScorchedAsh (7)` |
| `WeatherFrontKind` | `kFrontWarm (0)`, `kFrontCold (1)`, `kFrontOccluded (2)`, `kFrontStationary (3)` |

### 4.2 Geodesy, US76 Atmosphere, Yoshida4 Orbital & Mesoscale Reference

| Component | Mathematical Formulation & Verified Constants |
|---|---|
| **64-Bit Floating Origin (`FloatingOriginFrame`)** | `WorldCoord64 = {SectorIndex, Double3 localM}` normalized to `[-sectorSizeM/2, +sectorSizeM/2)`. Supports `max_supported_extent_m = 1e12 m` (~6.68 AU) with sub-millimeter precision. `updateCamera` rebases when `|camera - origin| >= rebaseThresholdM` (`2048 m`) and notifies up to `32` zero-alloc `OriginShiftCallbackFn` listeners. |
| **WGS84 Geodesy (`SphericalPlanetModel`)** | `a = 6,378,137.0 m`, `f = 1/298.257223563`, `e^2 = f(2-f)`, Bowring/iterative `ecefToGeodetic` (up to 10 iterations, `< 1e-14 rad` convergence), orthonormal `computeEnuFrame` (`east`, `north`, `up`), exact inverse-square gravity `mu / r^2` (`mu = 3.986004418e14 m^3/s^2`), horizon distance `sqrt(h*(2R + h))`, escape velocity `sqrt(2*mu/r)`. |
| **US76 Multi-Layer Atmosphere** | 7 geopotential standard layers up to `84,852 m` (tops `[11, 20, 32, 47, 51, 71, 84.852] km`, lapses `[-6.5, 0, +1.0, +2.8, 0, -2.8, -2.0] K/km`) continuously joined at mesopause (`86 km`) to thermosphere and exosphere (`500 km` base, `exosphere_temp_k = 1000 K`, `exosphere_scale_height_m = 60,000 m`). |
| **Yoshida4 Symplectic + RK4 Reentry** | Vacuum propagation (`!includeAtmosphericDrag` or `alt >= atmosphereCutoffAltM`) uses **Yoshida (1990) 4th-order symplectic integrator** (`w1 = 1/(2 - 2^(1/3))`, `w0 = -2^(1/3)*w1`) preserving specific energy & angular momentum over long orbits. Inside atmosphere (`alt < 1000 km`), switches seamlessly to **RK4** with rotating-atmosphere drag and **Sutton-Graves (1971)** stagnation heating `q_conv = k_SG * sqrt(rho / R_n) * v^3` (`k_SG = 1.7415e-4`) plus Tauber-Sutton-style hypersonic radiative heating above `6000 m/s`. |
| **Mesoscale Weather & D8 Ecology** | 2×2 implicit Coriolis + Ekman drag momentum solve (unconditionally stable in both hemispheres); semi-Lagrangian advection of potential temperature, specific humidity, and cloud water; Clausius-Clapeyron / Magnus-Tetens saturation (`610.94 * exp(17.625*T_C/(T_C+243.04))`); orographic & frontal lift; CAPE lightning rate; `10:1` SWE snowpack; D8 steepest-descent watershed routing (`rebuildWatershedTopology`); stand-replacing `igniteWildfire` + 5-stage succession + 4-guild Lotka-Volterra food web (`prey`, `predator`, `scavenger`, `pollinator`). |

### 4.3 Public APIs (`FloatingOriginFrame`, `SphericalPlanetModel`, `PlanetaryAndLivingEcologySystem`)

- **`FloatingOriginFrame`:** `configure(LargeWorldConfig)`, `reset()`, `normalizeCoord`, `makeCoordFromAbsoluteMeters`, `makeCoordFromSectorLocal`, `offsetCoord`, `deltaMeters`, `toAbsoluteMeters`, `toCameraRelativeFloat3`, `toOriginRelativeFloat3`, `fromOriginRelativeFloat3`, `buildCameraRelativeTransformGpu`, `registerShiftListener`, `unregisterShiftListener`, `clearListeners`, `updateCamera`, `forceRebaseToSector`.
- **`SphericalPlanetModel`:** `configure(PlanetFrameConfig)`, `geodeticToEcef`, `ecefToGeodetic`, `computeEnuFrame`, `ecefToEnuOffset`, `enuOffsetToEcef`, `sampleGravity`, `sampleAtmosphere`, `computeOrbitalElements`, `makeCircularOrbit`, `makeEllipticalOrbit`, `computeReentryHeating`, `propagateOrbit(state, totalDtSec, includeAtmosphericDrag = false)`, `selectDominantPatchedConicBody(posM, bodies)`, `evaluateSolarEphemeris(dayOfYear, solarTimeHours, latRad, lonRad)`.
- **`PlanetaryAndLivingEcologySystem`:** `initialize(cfg)`, `shutdown()`, `floatingOrigin()`, `planetModel()`, `setCalendarTime(dayOfYear, solarTimeHours)`, `allocatedHeapBytes()`, `setCellElevation`, `setElevationField`, `rebuildWatershedTopology`, `addCyclone`, `clearCyclones`, `addWeatherFront`, `clearWeatherFronts`, `igniteWildfire(cx, cy, radiusCells, severity01)`, `setCellEcology`, `setCellWeather`, `weatherCell`, `ecologyCell`, `weatherGrid`, `ecologyGrid`, `step(double dtSec)`, `stepWeatherFixed(double dtSec)`, `stepEcologyFixed(double dtDays)`, `sampleWeatherAtLocalMeters`, `sampleWeatherAtWorldCoord`, `attachToFieldBus(PhysicalFieldBus&)`, `detachFromFieldBus()`, `packWeatherGpu`, `packEcologyGpu`, `computeTelemetry()`.

### 4.4 Mirrored JSON Configuration (`planetary_and_living_ecology_config.json`)

**Cross-field invariants (`isValid`):** `rebase_threshold_m <= sector_size_m * 4`, `max_supported_extent_m >= sector_size_m`, `vernal_equinox_day < orbital_year_days`, `exosphere_temp_k >= sea_level_temp_k`, and strictly ordered succession thresholds `0 < shrub_canopy_threshold < young_forest_canopy_threshold < climax_canopy_threshold < 1`.

| Section / JSON Key | C++ Field | Default | Validated Range |
|---|---|---|---|
| `enabled` | `enabled` | `true` | `bool` |
| `strict_zero_alloc_steady_state` | `strictZeroAllocSteadyState` | `true` | `bool` |
| `fixed_step_sec` | `fixedStepSec` | `60.0` | `[0.01, 3600.0]` |
| `max_substeps_per_tick` | `maxSubstepsPerTick` | `16` | `[1, 256]` |
| `publish_to_physical_field_bus` | `publishToPhysicalFieldBus` | `true` | `bool` |
| `large_world.sector_size_m` | `largeWorld.sectorSizeM` | `4096.0` | `[16.0, 1e9]` |
| `large_world.rebase_threshold_m` | `largeWorld.rebaseThresholdM` | `2048.0` | `[1.0, 1e9]` |
| `large_world.max_supported_extent_m` | `largeWorld.maxSupportedExtentM` | `1e12` | `[1e3, 1e15]` |
| `planet.equatorial_radius_m` | `planet.equatorialRadiusM` | `6378137.0` | `[1e3, 1e10]` |
| `planet.flattening` | `planet.flattening` | `0.0033528106647474805` | `[0.0, 0.49]` |
| `planet.gravitational_parameter_m3_s2` | `planet.gravitationalParameterM3S2` | `3.986004418e14` | `[1e6, 1e24]` |
| `planet.angular_velocity_rad_s` | `planet.angularVelocityRadS` | `7.292115e-5` | `[-1e-2, 1e-2]` |
| `planet.axial_tilt_deg` | `planet.axialTiltDeg` | `23.4393` | `[0.0, 89.9]` |
| `planet.orbital_year_days` | `planet.orbitalYearDays` | `365.2422` | `[1.0, 1e6]` |
| `planet.vernal_equinox_day` | `planet.vernalEquinoxDay` | `80.0` | `[0.0, 1e6]` |
| `planet.sea_level_pressure_pa` | `planet.seaLevelPressurePa` | `101325.0` | `[100.0, 1e7]` |
| `planet.sea_level_temp_k` | `planet.seaLevelTempK` | `288.15` | `[50.0, 1000.0]` |
| `planet.exosphere_temp_k` | `planet.exosphereTempK` | `1000.0` | `[100.0, 5000.0]` |
| `planet.exosphere_scale_height_m` | `planet.exosphereScaleHeightM` | `60000.0` | `[1000.0, 5e5]` |
| `planet.atmosphere_cutoff_alt_m` | `planet.atmosphereCutoffAltM` | `1000000.0` | `[5e4, 1e7]` |
| `planet.sutton_graves_coeff` | `planet.suttonGravesCoeff` | `0.00017415` | `[1e-6, 1e-2]` |
| `planet.solar_constant_wm2` | `planet.solarConstantWm2` | `1361.0` | `[1.0, 1e6]` |
| `planet.atmospheric_transmittance` | `planet.atmosphericTransmittance` | `0.76` | `[0.05, 1.0]` |
| `planet.orbital_substep_sec` | `planet.orbitalSubstepSec` | `5.0` | `[0.05, 120.0]` |
| `weather.grid_width` / `grid_height` | `weather.gridWidth` / `gridHeight` | `32` / `32` | `[4, 256]` |
| `weather.domain_size_m` | `weather.domainSizeM` | `256000.0` | `[1000.0, 1e7]` |
| `weather.reference_latitude_deg` / `weather.reference_longitude_deg` | `weather.referenceLatitudeDeg` / `referenceLongitudeDeg` | `45.0` / `0.0` | `[-89.5, 89.5]` / `[-180, 180]` |
| `weather.surface_drag_per_s` | `weather.surfaceDragPerS` | `0.00012` | `[1e-6, 0.1]` |
| `weather.pressure_relaxation_per_s` | `weather.pressureRelaxationPerS` | `0.00004` | `[0.0, 0.05]` |
| `weather.environmental_lapse_rate_k_per_m` | `weather.environmentalLapseRateKPerM` | `0.0065` | `[0.001, 0.02]` |
| `weather.orographic_lift_gain` | `weather.orographicLiftGain` | `1.0` | `[0.0, 10.0]` |
| `weather.front_convergence_lift_m` | `weather.frontConvergenceLiftM` | `2500.0` | `[0.0, 20000.0]` |
| `weather.condensation_rate_per_s` | `weather.condensationRatePerS` | `0.0012` | `[0.0, 0.1]` |
| `weather.precip_autoconversion_per_s` | `weather.precipAutoconversionPerS` | `0.0015` | `[0.0, 0.1]` |
| `weather.evaporation_rate_per_s` | `weather.evaporationRatePerS` | `0.00025` | `[0.0, 0.1]` |
| `weather.moisture_diffusion_m2_s` | `weather.moistureDiffusionM2S` | `4000.0` | `[0.0, 1e6]` |
| `weather.lightning_cape_coeff` | `weather.lightningCapeCoeff` | `0.08` | `[0.0, 10.0]` |
| `weather.max_wind_speed_mps` | `weather.maxWindSpeedMps` | `120.0` | `[1.0, 500.0]` |
| `weather.background_wind_east_mps` / `weather.background_wind_north_mps` | `weather.backgroundWindEastMps` / `backgroundWindNorthMps` | `12.0` / `0.0` | `[-150.0, 150.0]` |
| `weather.inflow_relative_humidity` | `weather.inflowRelativeHumidity` | `0.82` | `[0.01, 1.0]` |
| `ecology.ecology_days_per_sim_sec` | `ecology.ecologyDaysPerSimSec` | `0.000011574074` (`1/86400`) | `[0.0, 365.0]` |
| `ecology.soil_field_capacity_m` | `ecology.soilFieldCapacityM` | `0.35` | `[0.05, 5.0]` |
| `ecology.soil_infiltration_rate_per_day` | `ecology.soilInfiltrationRatePerDay` | `1.2` | `[0.01, 50.0]` |
| `ecology.soil_drainage_rate_per_day` | `ecology.soilDrainageRatePerDay` | `0.015` | `[0.0, 10.0]` |
| `ecology.evapotranspiration_mm_per_day` | `ecology.evapotranspirationMmPerDay` | `3.5` | `[0.0, 50.0]` |
| `ecology.riparian_moisture_coupling` | `ecology.riparianMoistureCoupling` | `0.15` | `[0.0, 2.0]` |
| `ecology.vegetation_growth_rate_per_year` | `ecology.vegetationGrowthRatePerYear` | `0.55` | `[0.01, 20.0]` |
| `ecology.canopy_maturation_rate_per_year` | `ecology.canopyMaturationRatePerYear` | `0.14` | `[0.005, 10.0]` |
| `ecology.ash_fertilization_boost` | `ecology.ashFertilizationBoost` | `0.45` | `[0.0, 5.0]` |
| `ecology.ash_decay_rate_per_year` | `ecology.ashDecayRatePerYear` | `0.4` | `[0.01, 10.0]` |
| `ecology.pollinator_growth_boost` | `ecology.pollinatorGrowthBoost` | `0.25` | `[0.0, 2.0]` |
| `ecology.pioneer_biomass_threshold` | `ecology.pioneerBiomassThreshold` | `0.08` | `[0.01, 0.9]` |
| `ecology.shrub_canopy_threshold` | `ecology.shrubCanopyThreshold` | `0.15` | `[0.02, 0.9]` |
| `ecology.young_forest_canopy_threshold` | `ecology.youngForestCanopyThreshold` | `0.45` | `[0.05, 0.95]` |
| `ecology.climax_canopy_threshold` | `ecology.climaxCanopyThreshold` | `0.72` | `[0.1, 0.99]` |
| `ecology.max_prey_per_km2` / `prey_growth_rate_per_year` | `ecology.maxPreyPerKm2` / `preyGrowthRatePerYear` | `120.0` / `1.4` | `[1, 10000]` / `[0.01, 20]` |
| `ecology.predator_attack_rate` / `ecology.predator_handling_time_years` | `ecology.predatorAttackRate` / `predatorHandlingTimeYears` | `0.035` / `0.04` | `[1e-4, 5.0]` |
| `ecology.predator_conversion_efficiency` | `ecology.predatorConversionEfficiency` | `0.28` | `[0.01, 1.0]` |
| `ecology.predator_mortality_per_year` / `ecology.predator_crowding_coeff` | `ecology.predatorMortalityPerYear` / `predatorCrowdingCoeff` | `0.45` / `0.006` | `[0.01, 10]` / `[0, 1]` |
| `ecology.max_scavenger_per_km2` / `ecology.scavenger_growth_rate_per_year` / `ecology.scavenger_mortality_per_year` | `ecology.maxScavengerPerKm2` / `scavengerGrowthRatePerYear` / `scavengerMortalityPerYear` | `35.0` / `0.9` / `0.35` | `[1, 5000]` / `[0.01, 20]` / `[0.01, 10]` |
| `ecology.max_pollinator_per_km2` / `ecology.pollinator_growth_rate_per_year` / `ecology.pollinator_mortality_per_year` | `ecology.maxPollinatorPerKm2` / `pollinatorGrowthRatePerYear` / `pollinatorMortalityPerYear` | `200.0` / `1.8` / `0.4` | `[1, 50000]` / `[0.01, 20]` / `[0.01, 10]` |
| `ecology.migration_diffusion_rate_per_year` | `ecology.migrationDiffusionRatePerYear` | `0.35` | `[0.0, 20.0]` |

---

## 5. Load-Bearing Procedural Architecture (`LoadBearingArchitecture`)

**Headers:** `Engine/World/Architecture/LoadBearingArchitecture.h`, `Engine/World/Architecture/LoadBearingArchitecture.hpp`
**Config:** `Engine/Config/World/Architecture/load_bearing_architecture_config.json` (load key `"World/Architecture/LoadBearingArchitecture"`)
**Namespace:** `engine::world::architecture`

### 5.1 Shared CPU/GPU POD ABI Table

| POD Struct (`.h`) | Verified `sizeof` | Alignment & Role |
|---|---|---|
| `ArchitectureMaterialProps` | **`32 B`** | Density, `E` (GPa), compressive/tensile/shear/flexural strengths (MPa), Mohr-Coulomb `mu`, fracture energy `G_f` (J/m^2) |
| `StructuralNode` | **`32 B`** | `posM[3]`, `nodeId`, `appliedLoadN`, `reactionVerticalN`, `storyIndex`, `flags` (`NodeFlags`), `supportRootId` |
| `StructuralMember` | **`128 B`** | Exact 1 Apple Silicon cache line: endpoints, section (`areaM2`, `sectionModulusM3`, `momentOfInertiaM4`), `decayKtFactor`, `integrity01`, internal forces (`axialForceN`, `shearForceN`, `bendingMomentNm`), `utilization`, `role`, `material`, `failureMode`, `cascadeWave`, `archThrustN` |
| `StructuralCollapseEvent` | **`128 B`** | `kRingCapacity = 256`; fracture handoff (`worldPosM`, `massKg`, `halfExtM`, `fractureEnergyJ`, `impulseNs`, `linearVelMps`, `angularVelRadS`, `destructionMaterialSlot`, `breachNormal`) |
| `ArchitecturalShapeCell` | **`64 B`** | CGA split-grammar semantic shape primitive (`parentShapeId`, `memberId`, `roomId`, `originM`, `sizeM`, `yawRad`, `pitchRad`, `primitiveKind`, `grammarDepth`) |
| `ArchitecturalRoom` | **`48 B`** | Interior room volume (`minM`, `maxM`, `floorAreaM2`, `kind`, `flags`, `portalCount`, `bfsDistanceFromEntry`) |
| `ArchitecturalPortal` | **`48 B`** | Doorway, archway, staircase connection, or facade window (`roomA`, `roomB`, `widthM`, `heightM`, `sillHeightM`, `traversable`) |
| `StreetNetworkNode` | **`32 B`** | Surface street or subterranean sewer junction (`linkedSurfaceNodeId`, `posM`, `degree`, `isSewer`, `isBoundary`) |
| `StreetNetworkSegment` | **`32 B`** | Avenue, side street, alley, sewer conduit, or vertical manhole shaft (`lengthM`, `widthM`, `clearanceHeightM`, `kind`) |
| `CityBlockLot` | **`32 B`** | Buildable urban lot derived from street/alley subdivision (`min/max X,Y`, deterministic `buildingSeed`, `storyCount`, `roofKind`, `primaryMaterial`) |
| `StructuralSolveSummary` | **`64 B`** | Equilibrium telemetry (`totalMembers`, `intactMembers`, `failedMembers`, `unanchoredMembers`, `detachedIslandCount`, `collapseEventsEmitted`, `cascadeWaves`, `inEquilibrium`, `maxUtilization`, `equilibriumResidualRatio`, `worstMemberId`) |

### 5.2 CGA Grammar, Structural Failure Criteria & Default Material Library

**Dual-Compiled Utilization Kernel (`evaluateMemberUtilizationPod` in `.h`):**
Computes effective strength scale `phi = integrity01 / decayKtFactor` and evaluates four failure modes on every load-bearing member:
1. **Axial Compression & Euler Buckling:** `u_comp = sigma_comp / (f_c * phi)`; for columns, piers, walls, and truss chords/diagonals, Euler critical load `P_cr = pi^2 * E * I * phi / (K * L)^2`, `u_buckle = N / P_cr`.
2. **Axial Tension:** `u_tens = sigma_tens / (f_t * phi)`.
3. **Flexural Bending:** Brittle masonry & reinforced concrete receive `0.85 * sigma_comp` prestress suppression against bending tension (`netTension = sigma_bend - 0.85*sigma_comp + sigma_tens`); ductile steel & timber use linear axial+bending interaction `sigma_bend/f_r + (sigma_comp+sigma_tens)/max(f_c, f_t)`.
4. **Mohr-Coulomb Clamped Shear:** `u_shear = tau_shear / (f_v * phi + mu_MC * sigma_comp * phi)`.

| Material (`materials.{stone_masonry,timber,reinforced_concrete,structural_steel,plaster_partition}`) | `density_kg_m3` | `youngs_modulus_gpa` (`[0.1, 1000]`) | `compressive_strength_mpa` (`[0.1, 2000]`) | `tensile_strength_mpa` (`[0.05, 2000]`) | `shear_strength_mpa` (`[0.05, 1500]`) | `flexural_strength_mpa` (`[0.05, 2000]`) | `mohr_coulomb_friction` (`[0, 2]`) | `fracture_energy_jm2` (`[1, 1e5]`) | `DestructionSystem` Slot |
|---|---|---|---|---|---|---|---|---|---|
| `ArchMatStoneMasonry (0)` | `2400.0` | `22.0` | `25.0` | `0.45` | `0.90` | `0.60` | `0.65` | `180.0` | `0` (MasonryStone) |
| `ArchMatTimber (1)` | `650.0` | `12.0` | `34.0` | `28.0` | `6.5` | `42.0` | `0.25` | `1400.0` | `1` (Timber) |
| `ArchMatReinforcedConcrete (2)` | `2450.0` | `32.0` | `32.0` | `8.5` | `4.8` | `14.0` | `0.55` | `950.0` | `0` (MasonryStone/RC) |
| `ArchMatStructuralSteel (3)` | `7850.0` | `200.0` | `355.0` | `355.0` | `205.0` | `355.0` | `0.05` | `4500.0` | `2` (CastWroughtIron) |
| `ArchMatPlasterPartition (4)` | `1200.0` | `4.0` | `3.0` | `0.50` | `0.40` | `0.60` | `0.30` | `45.0` | `4` (PlasterCeramic) |

```mermaid
flowchart TD
    IN["Trigger: removeMember / applyDamage / applyDecayKt / applyBlastImpulse"] --> BFS["1. Grounded Support BFS (Identify Detached Sub-Islands)"]
    BFS --> UN["Mark Unanchored Members -> Emit StructuralCollapseEvent (FailUnanchoredDetachment)"]
    UN --> REDIST["2. Iterative Load-Path Redistribution (<= max_redistribution_iterations)"]
    REDIST --> ARCH["Arch Ring Thrust Transfer (arch_thrust_transfer_ratio = 0.85, Keystone Check)"]
    ARCH --> EVAL["3. evaluateMemberUtilizationPod (Crush, Tension, Bending, Mohr-Coulomb Shear, Euler Buckling)"]
    EVAL --> OVER{"Any Member utilization >= safety_factor_limit?"}
    OVER -- "Yes (wave < max_cascade_depth)" --> FAIL["Mark Failed -> Emit Collapse Event -> Next Cascade Wave"]
    FAIL --> BFS
    OVER -- "No or max_cascade_depth reached" --> DONE["Update StructuralSolveSummary -> makeDestructionHandoff (m -> cm)"]
```

### 5.3 `LoadBearingArchitectureEngine` Public API & Mirrored Config

- **Generators:** `generateBuilding(BuildingSpec)` (1–8 × 1–8 bays, 1–10 stories, CGA split-grammar with interiors/stairs/openings/non-load-bearing partitions), `generateBridge(BridgeSpec)` (`BridgeMasonryArch`, `BridgeSuspension`, `BridgePrattTruss`), `generateDistrictNetwork(DistrictNetworkSpec)` (avenues, side streets, mid-block alleys, `CityBlockLot` parcels, subterranean sewer conduits + vertical manhole shafts).
- **Structural Solver & Mutations:** `solveStaticEquilibrium()`, `removeMember(memberId, cause, outSummary)`, `applyDamage(memberId, damage01, cause, outSummary)`, `applyDecayKt(memberId, ktMultiplier, outSummary)`, `applyDecayKtInSphere(centerM, radiusM, ktMultiplier, outAffected, outSummary)`, `applyBlastImpulse(epicenterM, blastRadiusM, peakOverpressurePa, outDamaged, outSummary)`.
- **Verification & Export:** `verifyInteriorConnectivity() -> InteriorConnectivityReport`, `verifyStreetConnectivity() -> StreetNetworkConnectivityReport`, `computeDeterministicHash() -> uint64_t` (FNV-1a bit-exact seed fingerprint), `makeDestructionHandoff(const StructuralCollapseEvent&) -> DestructionHandoffRecord`.

| Section / JSON Key (`load_bearing_architecture_config.json`) | C++ Field | Default | Validated Range |
|---|---|---|---|
| `enabled` / `strict_zero_alloc_steady_state` | `enabled` / `strictZeroAllocSteadyState` | `true` / `true` | `bool` |
| `gravity_mps2` | `gravityMps2` | `9.80665` | `[0.0, 50.0]` |
| `safety_factor_limit` | `safetyFactorLimit` | `1.0` | `[0.25, 5.0]` |
| `max_redistribution_iterations` / `max_cascade_depth` | `maxRedistributionIterations` / `maxCascadeDepth` | `16` / `8` | `[1, 64]` / `[1, 32]` |
| `arch_thrust_transfer_ratio` | `archThrustTransferRatio` | `0.85` | `[0.10, 0.98]` |
| `min_kt_weakening_factor` / `max_kt_weakening_factor` | `minKtWeakeningFactor` / `maxKtWeakeningFactor` | `1.0` / `12.0` | `[1, 10]` / `[1, 50]` (`min <= max`) |
| `collapse_energy_to_debris_ratio` | `collapseEnergyToDebrisRatio` | `0.35` | `[0.01, 1.0]` |
| `capacity.max_nodes` / `max_members` / `max_shapes` | `capacity.maxNodes` / `maxMembers` / `maxShapes` | `512` / `1024` / `1024` | `[8, 16384]` / `[8, 32768]` / `[8, 32768]` |
| `capacity.max_rooms` / `max_portals` / `max_collapse_events` | `capacity.maxRooms` / `maxPortals` / `maxCollapseEvents` | `128` / `256` / `256` | `[1, 4096]` / `[1, 8192]` / `[4, 8192]` |
| `capacity.max_street_nodes` / `max_street_segments` / `max_city_lots` | `capacity.maxStreetNodes` / `maxStreetSegments` / `maxCityLots` | `256` / `512` / `128` | `[4, 8192]` / `[4, 16384]` / `[1, 4096]` |
| `grammar.default_story_height_m` / `default_bay_span_m` | `grammar.defaultStoryHeightM` / `defaultBaySpanM` | `3.2` / `4.0` | `[2.2, 8.0]` / `[2.0, 12.0]` |
| `grammar.min_door_width_m` / `min_door_height_m` / `min_corridor_width_m` | `grammar.minDoorWidthM` / `minDoorHeightM` / `minCorridorWidthM` | `0.9` / `2.1` / `1.4` | `[0.6, 3.0]` / `[1.8, 4.5]` / `[0.9, 6.0]` |
| `grammar.stair_riser_height_m` / `stair_tread_depth_m` / `roof_pitch_deg` | `grammar.stairRiserHeightM` / `stairTreadDepthM` / `roofPitchDeg` | `0.18` / `0.28` / `32.0` | `[0.12, 0.24]` / `[0.22, 0.45]` / `[5.0, 65.0]` |
| `grammar.floor_live_load_kpa` / `roof_live_load_kpa` / `sewer_depth_m` | `grammar.floorLiveLoadKPa` / `roofLiveLoadKPa` / `sewerDepthM` | `2.0` / `1.0` / `3.5` | `[0, 25]` / `[0, 15]` / `[1.5, 20]` |
| `materials.{stone_masonry,timber,reinforced_concrete,structural_steel,plaster_partition}.*` | `materials[0..4]` | *(see §5.2 table)* | `density [50,20000]`, `E [0.1,1000]`, `f_c/f_t/f_r [0.05..0.1, 2000]`, `f_v [0.05,1500]`, `mu [0,2]`, `G_f [1,1e5]` |

---

## 6. Copy-Paste Runnable C++20 End-to-End Integration Example

This complete example boots all four subsystems with their mirrored default configs, binds `PlanetaryAndLivingEcologySystem` and `CosseratAndElectromagnetismWorld` onto a shared `PhysicalFieldBus`, drives a sports sedan through weather-coupled conditions, propagates an orbit via Yoshida4, and tests a masonry arch bridge keystone collapse with `DestructionHandoffRecord` export.

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fields/CosseratRopesAndElectromagnetism.hpp"
#include "Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp"
#include "Engine/World/Architecture/LoadBearingArchitecture.hpp"
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.hpp"

#include <cassert>

int runWorldTierIntegration() {
    using namespace engine::core;
    using namespace engine::core::fields;
    using namespace engine::physics::vehicles;
    using namespace engine::physics::fields;
    using namespace engine::world::planetary;
    using namespace engine::world::architecture;

    ConfigRegistry configs;

    // 1. Boot shared 6-port PhysicalFieldBus
    const auto& busCfg = *requireConfigOrThrow( PhysicalFieldBusConfig::loadDefaultConfig( configs ) );
    PhysicalFieldBus fieldBus( busCfg );

    // 2. Planetary large-world, weather front & Yoshida4 orbit
    const auto& planetCfg = *requireConfigOrThrow( PlanetaryAndLivingEcologyConfig::loadDefaultConfig( configs ) );
    PlanetaryAndLivingEcologySystem planet( planetCfg );
    assert( planet.attachToFieldBus( fieldBus ) );

    OrbitalState leo = planet.planetModel().makeCircularOrbit( 400000.0 );
    planet.planetModel().propagateOrbit( leo, 300.0, false );
    const OrbitalElements elem = planet.planetModel().computeOrbitalElements( leo );
    assert( elem.boundOrbit == 1u );

    // 3. Cosserat cable + Kirchhoff circuit + pyrolysis thermal producer
    const auto& cremCfg =
        *requireConfigOrThrow( CosseratRopesAndElectromagnetismConfig::loadDefaultConfig( configs ) );
    CosseratAndElectromagnetismWorld fieldWorld( cremCfg );
    assert( fieldWorld.attachThermalProducer( fieldBus ) );

    CosseratRodDesc cable{};
    cable.kind = kRodKindSteelCable;
    cable.startM = simd_float3{ 0.0f, 0.0f, 5.0f };
    cable.endM = simd_float3{ 4.0f, 0.0f, 5.0f };
    cable.segmentCount = 12u;
    cable.ultimateTensileForceN = 25000.0f;
    const uint32_t rodId = fieldWorld.addRod( cable );
    assert( rodId != kInvalidFieldEntityId );

    // 4. Vehicle & Machinery World consuming weather wind & surface wetness via PhysicalFieldBus
    const auto& vehCfg =
        *requireConfigOrThrow( VehicleAndMachineryDynamicsConfig::loadDefaultConfig( configs ) );
    VehicleAndMachineryWorld vehicles( vehCfg );
    vehicles.attachPhysicalFieldBus( &fieldBus );

    const WheeledVehicleHandle sedan = vehicles.createWheeledVehicle( makeSportsSedanSpec() );
    WheeledVehicleControls ctrl{};
    ctrl.throttle01 = 0.75f;
    vehicles.setWheeledControls( sedan, ctrl );

    // Step coupled world (zero steady-state heap allocations)
    fieldBus.beginFrame();
    planet.step( 60.0 );
    fieldWorld.step( 1.0f / 60.0f, &fieldBus );
    vehicles.step( 1.0f / 60.0f );
    assert( vehicles.verifyAllStatesFinite() );

    // 5. Load-bearing masonry arch bridge: verify stability, then remove keystone & export handoff
    const auto& archCfg =
        *requireConfigOrThrow( LoadBearingArchitectureConfig::loadDefaultConfig( configs ) );
    LoadBearingArchitectureEngine arch( archCfg );
    BridgeSpec bridge{};
    bridge.kind = BridgeMasonryArch;
    bridge.spanLengthM = 14.0f;
    bridge.segmentCount = 7u;
    assert( arch.generateBridge( bridge ) == ArchErrNone );
    assert( arch.lastSummary().inEquilibrium == 1u );

    uint32_t keystoneId = kArchInvalidId;
    for ( const StructuralMember& m : arch.members() ) {
        if ( ( m.flags & kMemberFlagKeystone ) != 0u ) {
            keystoneId = m.memberId;
            break;
        }
    }
    if ( keystoneId != kArchInvalidId ) {
        StructuralSolveSummary after{};
        assert( arch.removeMember( keystoneId, CollapseCauseArchKeystoneLoss, after ) == ArchErrNone );
        for ( const StructuralCollapseEvent& ev : arch.collapseEvents() ) {
            const DestructionHandoffRecord rec = makeDestructionHandoff( ev );
            assert( rec.massKg > 0.0f );
        }
    }
    return 0;
}
```

---

## 7. Live Apple M5 Max Verification Scorecard & Troubleshooting

### 7.1 Live Apple M5 Max Verification Scorecard (Batches 3–4)

All four physical-world domains were compiled and verified live on Apple M5 Max (macOS arm64, Metal 3.1, pure C++20 `-fsyntax-only` without `__OBJC__` or `Game/` includes, and `Engine`/`Game` boundary linter). Every figure below is transcribed verbatim from the corresponding verification logs.

| Domain & Verification Log | Build / Syntax / Lint Gates | Test Result | Key Verbatim Telemetry & Invariants |
|---|---|---|---|
| **Vehicles & Machinery** (`batch4_verify/BreadthT1_VehiclesAndMachinery.log`) | Pure C++20 `-fsyntax-only` PASS; `clang-format` PASS; Boundary `scanned=1984 (Engine=436), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0`; Mirror `checked=273 (Engine=233, Game=40), violations=1` *(0 Engine violations; single unrelated orphan `Game/Config/Lighting/framing_config.json`)* | `[VehicleAndMachineryTest] ALL SUITES PASSED (0 failures).` | Suites 0–6: strict mirrored config + negative overrides + lunar gravity override + `0 B` disabled mode; Pacejka MF6.2 / Ackermann / ABS vs locked / ESP / wet-ice / `PhysicalFieldBus` wind; Bekker-Wong tank; thin-airfoil + BEMT/VRS helicopter; Archimedes / Savitsky / hydrofoil / water current; gear / belt / winch / piston / flywheel; `0` steady-state allocs, bit-exact determinism & NaN/Inf guard. |
| **Cosserat Cables, EM & Pyrolysis** (`batch3_verify/BreadthT1_CablesAndEM.log`) | `clang-format --dry-run --Werror` PASS; Pure C++20 syntax PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `ALL CosseratAndElectromagnetismTest checks PASSED (0 failures).` | Shared POD ABI + Metal 3.1 live GPU round-trip; strict mirrored JSON + positive/negative overrides + missing key checks; opt-in disabled path (`0 bytes, 0 allocs`); Cosserat rods (catenary, twist-to-writhe plectoneme, cable recoil, grapple+pulley, hose, spring & chain); Kirchhoff divider/battery, fuse thermal blow, wet-puddle shock vs dry insulation & Paschen stepped-leader arc ignition; magnetostatics (exact dipole force/torque, solenoid+Curie demag & eddy braking); pyrolysis, smoldering, wind spread, oil ignition, water extinguishing, room flashover & `ThermalAndPhasePort` publishing; combined 4-domain `0` steady-state allocs, bitwise determinism & `0 NaN/Inf`. |
| **Planetary Large-World, Weather & Ecology** (`batch3_verify/BreadthT1_PlanetaryAndEcology.log`) | Pure C++20 syntax PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `PlanetaryAndEcologyTest: ALL 9 SUITES PASSED (0 failures)` | Suite 0: `32 B` GPU structs + Metal 3.1 GPU round-trip. Suite 2: `0 bytes, 0 allocs` disabled path. Suite 3: `WorldCoord64` `10Mm err=6.23049e-09 m vs float32=0.279742 m; 1Tm err=7.95082e-12 m; rebase drift=0 m, allocs=0`. Suite 4: Geodesy round-trip `max err=1.06696e-09 m`, ENU orthonormal, `1/r^2` gravity & US76 (`0..600 km`). Suite 5: Keplerian orbit `circ dE=1.39219e-15, ellip dE=1.30485e-14, dL=5.32395e-15`, patched-conic SOI, re-entry `peakHeat=1223.78 kW/m^2`. Suite 6a: Orographic rain shadow `windward=11.4292 mm/hr > leeward=0 mm/hr, peakSnow=0.646669 m`. Suite 6b: Coriolis cyclone `NH vE=16.2819 / SH vE=-16.2631`, frontal lightning, solstice inversion `June NH=15.4255h / SH=8.57454h, Dec SH=15.425h`. Suite 7: Watershed runoff `mouth=287.037 vs ridge=1.96109 m^3/s`, post-fire 5-stage succession, food-web `prey=63.6512, pred=20.4567, scav=18.5168, pol=199.999`. Suite 8: `PhysicalFieldBus` live integration `wind=66.8619 m/s, T=293.775 K, insol=220.624 W/m^2`, `steadyAllocs=0`, deterministic bit-exact, `0 NaN/Inf`. |
| **Load-Bearing Procedural Architecture** (`batch3_verify/BreadthT1_ProceduralArchitecture.log`) | Pure C++20 syntax PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `[ALL PASS] LoadBearingArchitectureTest (9/9 suites passed, 0 failures)` | POD ABI `static_assert`s + Metal 3.1 live GPU parity; strict mirrored JSON + positive/negative overrides; opt-in disabled mode (`0 allocs`); deterministic bit-exact building/bridge/district generation + `100%` connectivity; intact equilibrium + partition `0`-collapse + corner pier cascade (`9 collapsed, 3 waves, 10 events`); masonry arch funicular equilibrium + keystone removal cascade (`19 collapsed, 3 waves`); steel vs stone masonry tensile/compressive physics + Suspension & Pratt Truss bridges; `DecayAndAgingDeformation Kt` coupling (`live Kt=5.45363`) + blast overpressure cascade; zero steady-state allocations (`64 solves = 0 allocs`) + adversarial NaN/Inf guards. |

### 7.2 Operational Troubleshooting & Tuning Notes

| Symptom | Root Cause | Recommended Fix |
|---|---|---|
| **Vehicle vibrates at standstill or flips wheel sign under hard braking** | Custom tire `pKx1` / `I_w` too stiff for an oversized `fixed_time_step_sec` or bypassed brake clamp. | Keep `fixed_time_step_sec <= 0.0083333333` (`120 Hz`) and `tire_relaxation_min_speed_mps >= 1.5`; rely on `stepFixed()`'s semi-implicit effective-inertia denominator and low-speed `smoothstep(0.05, 0.45, speed)` lateral fade. |
| **Cosserat steel cable snaps prematurely or stretches under heavy pulley loads** | Insufficient `fixed_substeps_per_step` / `cosserat_solver_iterations` or `ultimateTensileForceN` set below dynamic shock tension. | Increase `fixed_substeps_per_step` (`8 -> 12`) or `cosserat_solver_iterations` (`4 -> 8`) before inflating stiffness; tune `cable_recoil_energy_fraction` (`[0, 1]`) to control snap-back whip intensity. |
| **Orbital energy drifts at low altitude (`< 1000 km`)** | Expected physical transition: `propagateOrbit(..., includeAtmosphericDrag = true)` switches from symplectic Yoshida4 to dissipative RK4 drag + Sutton-Graves heating below `atmosphere_cutoff_alt_m`. | Pass `includeAtmosphericDrag = false` for pure Keplerian vacuum proofs, or raise orbit perigee above `atmosphere_cutoff_alt_m` (`1,000 km` default). |
| **Rebased world objects jitter after moving `> 2048 m`** | Consumer cached float32 world positions instead of registering an `OriginShiftCallbackFn` on `FloatingOriginFrame`. | Register up to `32` shift listeners via `registerShiftListener` and narrow GPU transforms exclusively with `buildCameraRelativeTransformGpu` after 64-bit `deltaMeters`. |
| **Destruction debris spawns at `1/100` scale or wrong material after structural collapse** | Raw `StructuralCollapseEvent` coordinates (`m`) forwarded directly to `DestructionSystem` (`cm`) without calling `makeDestructionHandoff()`. | Always convert `collapseEvents()` through `makeDestructionHandoff(ev)` (`kArchCmPerM = 100.0f` and mapped `destructionMaterialSlot`). |
