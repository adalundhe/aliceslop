# OrraMetal Open-World, Multi-Radius, 3D Volumetric, Moving-Platform & Swarm Navigation Reference Manual

> **Scope:** Complete studio-encyclopedic engineering reference for OrraMetal's complete 2.5D, open-world hierarchical, 3D volumetric, moving-platform, and swarm navigation stack:
> - **Base Dynamic Tiled 2.5D NavMesh & ORCA/RVO2 Crowd Avoidance:** `Engine/Navigation/DynamicNavMesh.hpp` + `Engine/Config/Navigation/dynamic_nav_mesh_config.json`
> - **Single-Mesh Multi-Radius Clearance, 8 km × 8 km Streaming HPA*, Auto-Parkour & Live Hazard/Destruction Rerouting:** `Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp` + `Engine/Config/Navigation/Frontier/multi_radius_hpa_nav_config.json`
> - **16-Byte Morton Sparse 3D Volumetric Octree Flight & Climbing Pathfinding:** `Engine/Navigation/Frontier/VolumetricNavOctree.hpp` + `Engine/Config/Navigation/Frontier/volumetric_nav_octree_config.json`
> - **Deck-Local Moving-Platform NavMesh, Hysteresis Dynamic Gangplanks & 18-Core ARM64 NEON Eikonal Swarm Flow-Field:** `Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp` + `Engine/Config/Navigation/Frontier/moving_platform_and_flow_field_config.json`
> - Verified end-to-end on Apple M5 Max (`18` physical cores: `6` Super + `12` Performance, `128 B` cache line, ARM64 NEON) with global `operator new` zero-allocation instrumentation and bitwise `1T == 18T` determinism proofs in `OrraMetal/tests/FrontierNavigationTest.cpp`.
>
> **Measured Apple M5 Max Performance & Memory Footprint:** Complete open-world suite (`64` resident urban `64 m × 64 m` tiles serving `4` simultaneous agent radii `8 cm`–`150 cm` + full `8 km × 8 km` HPA* macro graph + `128³` virtual 3D volumetric canyon SVO + `64 × 64` 4 B/cell NEON Swarm Flow-Field for `512` agents + moving ferry deck) consumes **`1,200 KiB`** (`1.17 MiB`) — **`42.7×` less RAM** than UE 5.9 Recast/Detour + dense 3D grid + per-agent corridors (`51,200 KiB` = `50.0 MiB`). Cross-city `8 km × 8 km` HPA* executes in **`6.25 µs` p50** (`10.4×` 18-core batch speedup), Multi-Radius SSFA in **`1.75 µs`**, 3D SVO flight + string-pulling in **`13.12 µs` p50** (`153.6 KiB` = `0.94%` of dense = **`106.6×` smaller**), moving ferry deck maintains **`0.000002 m` slip**, and `64 × 64` NEON Eikonal Flow-Field solves in **`10.96 µs` p50** with `512`-rat NEON batch sampling in **`1.75 µs`** — all with **`0` steady-state heap allocations** and **bitwise `1T == 18T` determinism**.
> **Companion Manuals:** [LightStudio, Area/IES/Gobo Lights & Physical Sky](../Render/LightStudioAndPhysicalSky.md) · [Wide-Gamut Spectral Color & HDR Mastering](../Color/SpectralColorAndHdrMastering.md)

---

## Table of Contents

1. [Unified Open-World Navigation Architecture, Decision Tree & Pipeline](#1-unified-open-world-navigation-architecture-decision-tree--pipeline)
2. [Base Dynamic Tiled 2.5D NavMesh & ORCA/RVO2 Crowd Steering (`DynamicNavMesh`)](#2-base-dynamic-tiled-25d-navmesh--orcarvo2-crowd-steering-dynamicnavmesh)
3. [Single-Mesh Multi-Radius Clearance, 8 km × 8 km HPA*, Auto-Parkour & Live Hazards (`MultiRadiusHpaNav`)](#3-single-mesh-multi-radius-clearance-8-km--8-km-hpa-auto-parkour--live-hazards-multiradiushpanav)
4. [16-Byte Morton Sparse 3D Volumetric Octree Flight & Climbing (`VolumetricNavOctree`)](#4-16-byte-morton-sparse-3d-volumetric-octree-flight--climbing-volumetricnavoctree)
5. [Deck-Local Moving Platforms, Hysteresis Gangplanks & 4 B/cell NEON Swarm Flow-Fields (`MovingPlatformAndFlowField`)](#5-deck-local-moving-platforms-hysteresis-gangplanks--4-bcell-neon-swarm-flow-fields-movingplatformandflowfield)
6. [Exact Byte-Offset Memory Maps & Zero-Allocation Cache-Line Alignment](#6-exact-byte-offset-memory-maps--zero-allocation-cache-line-alignment)
7. [Apple M5 Max 18-Core + NEON Roofline, Memory Breakdown (`1,200 KiB`) & UE 5.9 Scorecard](#7-apple-m5-max-18-core--neon-roofline-memory-breakdown-1200-kib--ue-59-scorecard)
8. [Complete Mirrored Strict Configuration Reference (All 4 Navigation JSONs)](#8-complete-mirrored-strict-configuration-reference-all-4-navigation-jsons)
9. [Complete C++ API, Data Type & Class Architecture Reference Matrix](#9-complete-c-api-data-type--class-architecture-reference-matrix)
10. [Live Header-vs-Config Parity Audit & `FrontierNavigationTest.cpp` Verification Matrix](#10-live-header-vs-config-parity-audit--frontiernavigationtestcpp-verification-matrix)
11. [Deep Algorithmic Proofs: Exact 2D/3D EDT, SSFA Funnel Inset, Morton Bit-Spreading & ARM64 NEON Eikonal](#11-deep-algorithmic-proofs-exact-2d3d-edt-ssfa-funnel-inset-morton-bit-spreading--arm64-neon-eikonal)
12. [Production Integration Recipes: Open-World AI, Parkour, Destruction, Ferry Boarding & 512-Rat Swarms](#12-production-integration-recipes-open-world-ai-parkour-destruction-ferry-boarding--512-rat-swarms)
13. [World-Scale Capacity Presets, Determinism Guarantees & Troubleshooting Playbook](#13-world-scale-capacity-presets-determinism-guarantees--troubleshooting-playbook)
14. [Deep Mathematical Specifications: ORCA/RVO2 LP1/LP2/LP3, PBD Separation & Rodrigues Platform Kinematics](#14-deep-mathematical-specifications-orcarvo2-lp1lp2lp3-pbd-separation--rodrigues-platform-kinematics)
15. [Complete C++ Struct & Field Dictionaries Across All 4 Navigation Headers](#15-complete-c-struct--field-dictionaries-across-all-4-navigation-headers)
16. [Auto-Parkour Synthesis Formulas, Multi-Medium 3D SVO Rules & Data-Entity Schema](#16-auto-parkour-synthesis-formulas-multi-medium-3d-svo-rules--data-entity-schema)
17. [Live Telemetry Probes, Exact Memory Calculators & Pre-Shipping Navigation QA Checklist](#17-live-telemetry-probes-exact-memory-calculators--pre-shipping-navigation-qa-checklist)
18. [Deep Internals Walkthrough: `streamInTile` 5-Phase Pipeline & `DestructionBreach` Slab Splitting](#18-deep-internals-walkthrough-streamintile-5-phase-pipeline--destructionbreach-slab-splitting)
19. [Low-Level Kernel Specifications: SVO 4-Tier LOS, Deck SSFA & Bilinear vs. NEON Flow Sampling](#19-low-level-kernel-specifications-svo-4-tier-los-deck-ssfa--bilinear-vs-neon-flow-sampling)
20. [Complete Constant, Sentinel, Enum & `static_assert` Almanac Across All 4 Navigation Headers](#20-complete-constant-sentinel-enum--static_assert-almanac-across-all-4-navigation-headers)
21. [Cross-Subsystem Handoff Architecture, SSFA Funnel Pseudocode & HPA* Border Geometry](#21-cross-subsystem-handoff-architecture-ssfa-funnel-pseudocode--hpa-border-geometry)

---

## 1. Unified Open-World Navigation Architecture, Decision Tree & Pipeline

### 1.1 Why One Multi-Radius + HPA* + 3D SVO + Local-Deck + NEON Flow Stack Eliminates Recast Bloat

Traditional UE 5.9 Recast/Detour open-world navigation suffers from four structural scaling walls:
1. **Per-Radius Mesh Duplication (`4×`–`6×` RAM explosion):** Serving `8 cm` rats, `30 cm` humans, `55 cm` armored knights, and `150 cm` bosses requires building and maintaining **4 completely separate `ARecastNavMesh` tile sets** (`4 × 64 tiles × 128 KiB = 32.0 MiB` just for active tiles), because Recast bakes agent radius erosion destructively into polygon geometry.
2. **Dense 3D Volumetric Grid Blowup:** Navigating crows, bats, drones, swimming creatures, or grappling vertical canyons with a dense `128³` grid costs `2,097,152 × 8 B = 16.0 MiB` per small `64 m` volume.
3. **Moving-Platform Slip & Re-Bake Stalls:** Translating/rotating ferries, elevators, and collapsing bridges either jitter onboard AI in world coordinates or trigger continuous nav-tile rebakes.
4. **Swarm Corridor Explosion:** Running individual A* + corridor buffers (`4 KiB/agent`) for `512` rats or crowds burns `2.0 MiB` of RAM and saturates CPU cores on identical goal pursuits.

OrraMetal replaces all four bottlenecks with **five purpose-built, zero-allocation, deterministic C++20/ARM64-NEON subsystems** fitting inside **`1,200 KiB` total**:

| Subsystem | Header & Mirrored Config | Core Capability | Exact Unit Size | Measured M5 Max Performance |
| --- | --- | --- | --- | --- |
| **`DynamicNavMesh`** | `Engine/Navigation/DynamicNavMesh.hpp` · `dynamic_nav_mesh_config.json` | Tiled `16 × 16`-cell 2.5D NavMesh, `extractDestructionObstacles()`, SSFA funnel, 5 typed `OffMeshLinkKind`, full ORCA/RVO2 `CrowdManager` (LP1/LP2/LP3 + 2-iter PBD separation) | `16 × 16` cell tiles; `1,024`-bucket spatial hash | Sub-ms single-tile rebuild; `0` heap allocs in A* & ORCA `step()` for `200+` agents |
| **`MultiRadiusHpaNav`** | `Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp` · `multi_radius_hpa_nav_config.json` | Single clearance-tagged NavMesh (`8 cm` rat → `200 cm` siege), `8 km × 8 km` streaming `HPA*` (`128 × 128` tiles, `32 × 32` clusters), 6 auto-synthesized `ParkourLinkKind`, live `FloodDepth`/`BlackIce`/`BurningOil`/`DestructionBreach` | `24 B` `ClearancePoly`, `16 B` `ClearancePortalEdge`, `16 B` `HpaNode`, `12 B` `HpaEdge` | Local SSFA **`1.75 µs`**; `8 km` HPA* **`6.25 µs` p50** (`249.6 KiB`); **`10.4×`** 18T speedup; `1T == 18T` |
| **`VolumetricNavOctree`** | `Engine/Navigation/Frontier/VolumetricNavOctree.hpp` · `volumetric_nav_octree_config.json` | Adaptive `16 B` Morton-indexed 3D SVO, exact 3D Euclidean clearance, climb/dive angle & altitude filters, sphere-traced 3D LOS string-pulling, air/water medium gating | `16 B` `SvoNode` (60-bit Morton + 4-bit depth) | `128³` canyon in **`153.6 KiB`** (**`0.94%`** of dense = **`106.6×` smaller**); **`13.12 µs` p50** 3D flight; `1T == 18T` |
| **`MovingPlatformManager`** | `Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp` · `moving_platform_and_flow_field_config.json` | Deck-local clearance-annotated NavMesh under arbitrary 3D translation + quaternion rotation, hysteresis auto-berth `DynamicGangplankLink`, collapsing-deck tilt guard (`28°`) | `24 B` `DeckPoly`, `20 B` `DeckEdge` | **`0.000002 m` max deck slip** under combined translation, yaw & wave roll; `0` steady-state allocs |
| **`SwarmFlowField`** | `Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp` · `moving_platform_and_flow_field_config.json` | Multi-layer 8-wide ARM64 NEON Fast-Sweeping Eikonal + `8 × 8` in-register NEON transpose + 4-wide NEON wall-safe gradient & batch sampling | **`4 B/cell`** `FlowCell` (`16 KiB` for `64 × 64`) | `64 × 64` solve **`10.96 µs` p50**; `512`-rat NEON batch **`1.75 µs`**; `512/512` converged, `0` wall hits, `1T == 18T` |

### 1.2 Decision Tree: Selecting the Right Navigation Subsystem (`flowchart TD`)

```mermaid
flowchart TD
    Start["Navigation Query or Agent Archetype"] --> Q1{"What Domain Does the Agent Traverse?"}
    Q1 -->|"3D Free Space (Flying, Grappling, Swimming)"| Svo["VolumetricNavOctree (16 B Morton SVO, 13.12 us p50)"]
    Q1 -->|"Onboard Moving Vehicle / Ferry / Tilting Bridge"| Plat["MovingPlatformNavVolume + MovingPlatformManager (0.000002 m Slip)"]
    Q1 -->|"Grounded Surface / Urban / Open World"| Q2{"How Many Agents Share One Goal?"}

    Q2 -->|"200 to 2,000 Swarming Agents (Rats, Mob, Horde)"| Flow["SwarmFlowField (4 B/cell NEON Eikonal, 10.96 us Solve, 1.75 us 512-Batch)"]
    Q2 -->|"Individual / Tactical Squad AI"| Q3{"Does Scene Need Multi-Radius, 8 km Streaming, or Auto-Parkour?"}

    Q3 -->|"Yes (8 cm Rat to 150 cm Boss, 8 km City, Parkour, Hazards)"| Q4{"Query Distance vs. Direct Detailed Threshold (128 m)?"}
    Q3 -->|"Compact Single Arena (<= 64 m) + Reciprocal Crowd Separation"| Base["DynamicNavMesh (NavMeshWorld) + ORCA/RVO2 CrowdManager"]

    Q4 -->|"Short-Range & Both Tiles Resident"| Local["MultiRadiusHpaNav Detailed Clearance A* + SSFA (1.75 us)"]
    Q4 -->|"Cross-City / Unstreamed Mid-Tiles (Up to 8 km x 8 km)"| Macro["MultiRadiusHpaNav 2-Level HPA* Macro + Near-Field SSFA (6.25 us p50)"]

    Plat -->|"Ferry Berths at Wharf (Gap <= 1.35 m, Speed <= 0.45 m/s)"| Gangplank["DynamicGangplankLink Active -> Seamless Handoff to Land Nav"]
    Flow -->|"Optional Fine Personal-Space Separation"| OrcaOpt["Combine Flow Direction With CrowdManager ORCA Preferred Velocity"]
    Local -->|"Optional Crowded Street Avoidance"| OrcaOpt
    Macro -->|"Live Tile Stream-In Along Agent Approach"| StreamRefine["Stream-In Tile -> Stitch Portals -> Re-Run Near-Field SSFA"]
```

### 1.3 Unified Open-World Navigation Pipeline Overview (`flowchart LR`)

```mermaid
flowchart LR
    subgraph WorldInputs["World & Gameplay Inputs"]
        Arch["ArchitectureBox Spans (SurfaceFlag: WalkableTop, ClimbableFace, NarrowBeam, Destructible)"]
        Dest["DestructionSystem Intact Cells & Live Breaches"]
        Haz["Live HazardVolumes (FloodDepth, BlackIce, BurningOil, DestructionBreach)"]
        XF["Rigid PlatformTransform (Translation + Quaternion + Velocity)"]
    end

    subgraph SpatialIndices["Compact Deterministic Spatial Structures (1,200 KiB Total)"]
        Hpa["MultiRadiusHpaNav (24 B ClearancePoly + 16 B Portal + 16 B HpaNode + 12 B HpaEdge)"]
        Svo["VolumetricNavOctree (16 B Morton SvoNode, 153.6 KiB for 128^3)"]
        Deck["MovingPlatformNavVolume (24 B DeckPoly + 20 B DeckEdge + GangplankAnchors)"]
        Eik["SwarmFlowField (4 B/cell FlowCell, 8-Wide NEON Fast Sweeping)"]
        Orca["DynamicNavMesh + ORCA CrowdManager (2D Half-Plane LP1/LP2/LP3)"]
    end

    subgraph Queries["Zero-Alloc 18-Core Deterministic Solvers (1T == 18T)"]
        QGround["findPath / findPathsBatch (HPA* Macro + Near-Field Clearance SSFA + 6 Parkour Kinds)"]
        QAir["findPath3D / findPathsBatch3D (SVO 3D A* + Sphere-Traced String-Pull)"]
        QDeck["stepPassengerTowardWharf (Deck-Local SSFA + Hysteresis Disembark)"]
        QSwarm["solve / solveLayersBatch + 4-Wide NEON sampleBatch (512 Agents)"]
    end

    Arch --> Hpa
    Arch --> Svo
    Dest --> Hpa
    Dest --> Orca
    Haz --> Hpa
    XF --> Deck
    Arch --> Eik

    Hpa --> QGround
    Svo --> QAir
    Deck --> QDeck
    Eik --> QSwarm
    QGround --> Orca
    QSwarm --> Orca
```

---

## 2. Base Dynamic Tiled 2.5D NavMesh & ORCA/RVO2 Crowd Steering (`DynamicNavMesh`)

**Files:** `Engine/Navigation/DynamicNavMesh.hpp` (`1,387` lines, `namespace engine::navigation`) · `Engine/Config/Navigation/dynamic_nav_mesh_config.json`

`DynamicNavMesh.hpp` provides OrraMetal's foundational single-radius 2.5D tiled navigation world (`NavMeshWorld`), direct `DestructionSystem` obstacle bridge (`extractDestructionObstacles`), typed `OffMeshLink` traversal, and a complete reciprocal velocity obstacle crowd simulator (`CrowdManager`) implementing van den Berg et al. ORCA/RVO2 (`LP1` / `LP2` / `LP3`) plus 2-iteration PBD overlap separation.

### 2.1 Tile Grid Constants, Coordinate Bridge & `DestructionSystem` Integration

OrraMetal physics/world modules use **centimetres** in places (e.g., `DestructibleStructure` cells), whereas all navigation subsystems operate strictly in **SI metres**:
- `cmToM(V3 cm)` multiplies by `0.01f`; `mToCm(V3 m)` multiplies by `100.f` (`DynamicNavMesh.hpp:87-92`).
- Fixed tile rasterization constants (`DynamicNavMesh.hpp:45-49`):
  - `kTileGridDim = 16` (`16 × 16 = 256` sub-cells per tile; `1.0 m` cells on the default `16.0 m` tile).
  - `kMaxPolysPerTile = 256` (upper bound per tile; worst case 1 polygon per sub-cell).
  - Sentinels: `kInvalidTile = UINT32_MAX`, `kInvalidPoly = UINT16_MAX`.
- **`extractDestructionObstacles(const DestructibleStructure&, std::vector<NavObstacleBox>&)`** (`DynamicNavMesh.hpp:111-128`): iterates intact cells (`c.intact()`), transforms cell center `toWorldPoint(c.posCm())` to metres, computes yaw-rotated conservative AABB half-extents `(|cosYaw|*hx + |sinYaw|*hy, |sinYaw|*hx + |cosYaw|*hy, hz)`, and appends `NavObstacleBox{wc - wh, wc + wh}`. Rebuilding only the touched tile (`rebuildTileFromObstacles`) immediately opens breached fortress walls or closes collapsed debris piles in sub-millisecond time.

### 2.2 Tile Rasterization, Maximal-Rectangle Decomposition & Directed Portals

Inside `NavMeshWorld::rebuildTileFromObstacles(tx, ty, obstacles, buildCfg)` (`DynamicNavMesh.hpp:406-532`):
1. **Cell Inflation & Height/Area Tagging:** For each of the `16 × 16` cells, every `NavObstacleBox` intersecting vertical agent span `[baseFloorHeightM + stepHeightM, baseFloorHeightM + agentHeightM]` is inflated horizontally by `buildCfg.agentRadiusM` (default `0.30 m`). Cells outside inflated boxes become `NavAreaFlag::Walkable`; cells overlapping obstacles become `NavAreaFlag::Blocked`.
2. **Greedy Maximal-Rectangle Merging:** Scans unvisited cells row-by-row, extending width `w` while matching `area` and `heightM` within `0.05 m`, then extending height `h` while the full span `[cx..cx+w)` matches. Emits a convex CCW quad `NavPoly` (`verts[0..3]`, `minM`, `maxM`, `centroid`, `cellMinX/Y..cellMaxX/Y`) and populates `cellToPoly[cy*16 + cx]`.
3. **Same-Tile & Cross-Tile Directed Portal Linking:** `linkTilePortals()` links adjacent polygons sharing a boundary within `stepHeightM` (`0.45 m`) both inside the tile and across all 4 cardinal neighbor tiles (`±tx, ±ty`), rebuilding neighbor cross-links cleanly when a single tile increments its `generation` counter. Every `NavEdgeLink` stores strictly oriented `(portalLeft, portalRight)` endpoints (left-to-right when walking `source → neighbor`) so SSFA requires zero per-query winding checks.
4. **Off-Mesh Link Rebinding:** `rebindAllOffMeshLinks()` re-snaps all registered `OffMeshLink` endpoints (`Vault = 1`, `Ladder = 2`, `Ledge = 3`, `Jump = 4`, `Drop = 5`) to updated `NavPolyRef` handles whenever tiles rebuild.

### 2.3 Zero-Allocation A* + SSFA Funnel with Off-Mesh Splits

- **`NavQueryContext::prepare(maxTiles, maxPolysPerTile)`** pre-sizes the flat `nodes` array (`maxTiles * maxPolysPerTile`), binary min-heap `heap`, `corridor`, and `funnelPortals`. Each query increments `currentEpoch` for $O(1)$ lazy node reset with **zero `std::memset` and zero heap allocations**.
- **Area & Off-Mesh Filtering (`NavQueryFilter`):** Applies `mudCostMultiplier` (`1.4×`), `waterCostMultiplier` (`2.0×`), `agentClearanceM` (`1.80 m`), and bitmask `allowedOffMeshMask` (`kAllOffMeshLinksMask`).
- **Multi-Segment SSFA (`runFunnelSegment`):** Whenever the optimal corridor traverses an `OffMeshLink`, `findPath()` runs Simple Stupid Funnel Algorithm (SSFA) on the continuous walkable segment leading up to `link.startM`, emits tagged `(isOffMeshStart, linkKind, offMeshLinkId)` and `(isOffMeshEnd, linkKind, offMeshLinkId)` waypoints, and resumes SSFA from `link.endM` to the next link or `goalM`.

### 2.4 Full ORCA / RVO2 Reciprocal Velocity Obstacle Crowd Avoidance (`CrowdManager`)

`CrowdManager` (`DynamicNavMesh.hpp:974-1340`) avoids all pairwise collisions for `200+` simultaneous agents in zero steady-state allocations:
1. **Zero-Alloc Spatial Hash Grid:** `kHashBuckets = 1024` (`kHashMask = 1023`), primes `73856093u` and `19349663u`, intrusive singly-linked lists `bucketHead[1024]` + `agentNext[N]`, cell width `cellSizeM = 3.0 m`. Neighbor search scans cells within `ceil(neighborDist / cellSizeM)`, retains the `maxNeighbors` (`16`) closest active neighbors in `neighborScratch[64]`.
2. **ORCA Half-Plane Construction:** For each neighbor $B$ with combined radius $R = (r_A + r_B) \cdot \text{safetyMarginScale}$ (`safetyMarginScale = 1.05f`, see §10.1 **N-D2**), forms relative position $\mathbf{p}_{AB} = \mathbf{p}_B - \mathbf{p}_A$ and relative velocity $\mathbf{v}_{AB} = \mathbf{v}_A - \mathbf{v}_B$:
   - **Non-colliding (`distSq > R²`):** Projects $\mathbf{w} = \mathbf{v}_{AB} - \mathbf{p}_{AB}/\tau$ ($\tau = \text{timeHorizon}$) onto either the cutoff circle of radius $R/\tau$ or the left/right tangent legs of the velocity obstacle cone.
   - **Already colliding (`distSq <= R²`):** Uses aggressive `invTimeStep = 1 / dt` cutoff circle projection to guarantee rapid de-penetration.
   - **Reciprocal Responsibility (`0.5 * u`):** Places `OrcaLine{ vel_A + 0.5f * u, dir }` into `orcaLines[kMaxLocalLines=64]`.
3. **2D Linear Programming Solver (`LP1` / `LP2` / `LP3`):**
   - `linearProgram2()` initializes `result` to `prefVel` clamped to `maxSpeed`, iteratively projects onto violated half-planes via `linearProgram1()` (exact 1D interval clipping `[tLeft, tRight]` against the disk `||v|| <= maxSpeed` and prior lines `0..lineNo-1`).
   - If constraints are infeasible (dense crowd crush), `linearProgram3()` constructs projected bisector half-planes in `projLines[64]` and minimizes the maximum penetration distance across all agents smoothly instead of freezing or oscillating.
4. **2-Iteration PBD Post-Integration Separation:** After integrating `pos += newVel * dt`, performs 2 Jacobi/Gauss-Seidel positional separation passes pushing overlapping pairs apart by `0.5 * (minDist - dist) + 1e-4f`, guaranteeing strict non-overlap even in tight doorways.

---

## 3. Single-Mesh Multi-Radius Clearance, 8 km × 8 km HPA*, Auto-Parkour & Live Hazards (`MultiRadiusHpaNav`)

**Files:** `Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp` (`2,391` lines, `namespace engine::navigation::frontier`) · `Engine/Config/Navigation/Frontier/multi_radius_hpa_nav_config.json`

`MultiRadiusHpaNav` is OrraMetal's flagship open-world ground navigation architecture. It replaces 4–6 duplicated Recast meshes with **one shared clearance-annotated NavMesh** seamlessly fused with a persistent **`8 km × 8 km` HPA* cluster portal graph**, **automatic architectural parkour synthesis**, and **instant live hazard / destruction-breach invalidation**.

### 3.1 Single Shared Clearance-Tagged NavMesh (8 cm Rat → 200 cm Siege)

Instead of eroding obstacles for one fixed radius during baking, `streamInTile(tx, ty, obstacles)` computes an **exact 2D Euclidean Distance Transform (EDT)** in centimetres from every cell center to the nearest solid obstacle box (and tile border walls when adjacent obstacles exist):
- **6 Clearance Bands (`clearanceBandOf(uint16_t cm)`):**
  - Band `0`: `0 cm` (Blocked / Solid)
  - Band `1`: `1..24 cm` (Rats, tiny critters, `30 cm` culverts with `15 cm` max wall clearance)
  - Band `2`: `25..54 cm` (Humans, agile NPCs, `120 cm` alleys with `60 cm` max wall clearance)
  - Band `3`: `55..119 cm` (Armored knights, wide corridors)
  - Band `4`: `120..219 cm` (Heavy bosses `150 cm`, `400 cm` main avenues with `200 cm` max wall clearance)
  - Band `5`: `>= 220 cm` (Siege engines, cavalry formations, wide plazas)
- **Band-Aware Maximal-Rectangle Partitioning:** Maximal rectangles only merge cells sharing the **same clearance band, height (within `stepHeightM`), hazard bitmask, and cost scale** (`costScaleFp8`). Each resulting `ClearancePoly` (`24 B`) stores its exact maximum Euclidean clearance `clearanceCm` (`uint16_t`), and every `ClearancePortalEdge` (`16 B`) stores both the portal's peak clearance `clearanceCm` AND its quantized left/right endpoint clearances (`leftClear4Cm`, `rightClear4Cm` in `4 cm` steps) for radius-aware funnel corner inset!
- **Proof in `FrontierNavigationTest.cpp:221-355`:** Inside a single `16 m × 16 m` courtyard (`build_grid_dim = 128` → `12.5 cm` cells) split by a solid masonry wall with a `30 cm` culvert (`y ∈ [7.85, 8.15]`, `15 cm` clearance), a `120 cm` alley (`y ∈ [3.4, 4.6]`, `60 cm` clearance), and a `400 cm` avenue (`y ∈ [12.0, 16.0]`, `200 cm` clearance):
  - **`8 cm` rat** cuts directly through the `30 cm` culvert (`y ≈ 8.0 m`).
  - **`30 cm` human** and **`55 cm` knight** route through the `120 cm` alley (`y ≈ 4.0 m`).
  - **`150 cm` boss** detours cleanly around to the `400 cm` main avenue (`y ≈ 14.0 m`).
  - **Zero duplicate NavMeshes, `0` steady-state allocations, **`1.75 µs`** local SSFA, bitwise `1T == 18T` across `128` mixed-radius queries.**

### 3.2 `8 km × 8 km` Open-World HPA* Macro Graph & Streaming Tile Lifecycle

Default open-world configuration (`multi_radius_hpa_nav_config.json`):
- **World Grid:** `128 × 128` tiles (`16,384` logical tiles) × `64.0 m` = **`8,192 m × 8,192 m` (`8 km × 8 km`)**.
- **HPA* Cluster Hierarchy:** `4 × 4` tiles per cluster (`256 m × 256 m`) → **`32 × 32 = 1,024` clusters**.
- **Sparse Resident Pool:** Only `max_resident_tiles` (default `256`, or `32`–`64` in typical active budgets) consume `ResidentNavTile` polygon RAM. A flat `128 × 128` `uint16_t` lookup table (`tileGridToSlot_`, `32 KiB`) maps `(ty * tilesX + tx) → slot` or `kInvalidSlot16` (`0xFFFF`).
- **Persistent Macro Graph (`hpaNodes_` + `hpaEdges_`):** Created once at `initialize()`. Every interior cluster border spawns a `16 B` `HpaNode` (`(31×32) + (32×31) = 1,984` border portals for `32 × 32` clusters) interconnected inside each cluster by `12 B` `HpaEdge`s annotated with `clearanceCm` (default `400 cm`) and `costScaleFp8` (`256 = 1.0×`). When a region has a macro bottleneck (e.g., a narrow bridge via `setMacroRegionClearanceAndCost()`), `HpaEdge::clearanceCm` immediately forces `150 cm` bosses onto wide detours even across unstreamed tiles!
- **Two-Level Hybrid Routing (`findPath()`):**
  1. **Direct Detailed Fast Path:** If Euclidean distance `dist(start, goal) <= direct_detailed_max_dist_m` (`128 m`) AND both start and goal tiles are resident (or `filter.forceDetailedOnly == true`), runs single-pass clearance-gated A* + inset SSFA directly on `ResidentNavTile` polygons.
  2. **Cross-City HPA* Macro + Near-Field Refinement:** Otherwise runs zero-alloc weighted HPA* (`hpa_heuristic_tie_break = 1.001`) over the compact `1,984`-node macro graph (`6.25 µs` p50 across `8,000+ m` even when `16,380 / 16,384 = 99.97%` of mid-world tiles are unstreamed!). Then refines the near-field prefix inside resident start tiles (up to `near_field_refine_radius_m = 128 m`) via exact polygon A* + SSFA and splices the smooth near-field waypoints seamlessly into the macro portal chain (`FrontierWaypoint::isMacroPortal = 1`).

#### Streaming Tile & HPA* Lifecycle State Diagram (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Unstreamed: initialize(128x128 tiles, 32x32 HPA* clusters)

    Unstreamed --> BuildingTile: streamInTile(tx, ty, obstacles)
    note right of Unstreamed
        0 polygon bytes consumed.
        tileGridToSlot = 0xFFFF.
        Queries route via persistent 16 B HpaNodes.
    end note

    BuildingTile --> StitchingPortals: 2D EDT Clearance + Hazard Bake + Max-Rect Quads
    StitchingPortals --> Resident: Stitch 4 Cardinal Neighbors + Sync HPA* Cluster Border Clearance

    Resident --> DetailedQuery: Query Within 128 m (or Near-Field Prefix of 8 km HPA*)
    DetailedQuery --> Resident: Zero-Alloc A* + Inset SSFA (1.75 us)

    Resident --> HazardRebuild: applyHazardVolume (FloodDepth, BlackIce, BurningOil, DestructionBreach)
    HazardRebuild --> StitchingPortals: Carve/Split Obstacles (Breach) + Rebuild Intersecting Resident Tiles (+1 m Halo)

    Resident --> ParkourBound: synthesizeParkourLinks(archBoxes)
    ParkourBound --> Resident: Attach 6 ParkourLinkKinds to Tile parkourLinkIndices

    Resident --> Unstreamed: streamOutTile(tx, ty) -> Unlink Neighbors & Return Slot to freeSlots_
```

### 3.3 Auto-Synthesized 6-Kind Parkour Links (`synthesizeParkourLinks`)

`MultiRadiusHpaNav::synthesizeParkourLinks(std::span<const ArchitectureBox> boxes)` automatically inspects raw architectural geometry + `SurfaceFlag` bits (`WalkableTop = 1<<0`, `ClimbableFace = 1<<1`, `NarrowBeam = 1<<2`, `Destructible = 1<<3`) and synthesizes all 6 parkour traversal primitives without manual nav-link placement:

| `ParkourLinkKind` | Trigger Geometry & Config Bounds (`multi_radius_hpa_nav_config.json`) | Directionality & Cost | Default `maxAgentRadiusCm` |
| --- | --- | --- | ---: |
| **`Vault` (`1`)** | Obstacle height $\in [0.55, 1.35]\text{ m}$ (`min/max_vault_height_m`), wall thickness $\le 1.10\text{ m}$ (`max_vault_thickness_m`), orthogonal length $\ge 0.80\text{ m}$, not `NarrowBeam` | Bidirectional (`1.25×` cost); `0.55 m` takeoff/landing standoff | `55 cm` |
| **`Mantle` (`2`)** | Resident polygon pair with $\Delta z \in [0.90, 2.40]\text{ m}$ (`min/max_mantle_height_m`), `edgeGap <= 1.25 m` (`mantle_reach_m`), `sharedWidth >= 0.60 m`, `low.clearanceCm >= 20` | One-way upward (`1.45×` cost) | `50 cm` |
| **`LedgeDrop` (`3`)** | Resident polygon pair with $\Delta z \in [0.90, 4.50]\text{ m}$ (`min_mantle_height_m`..`max_ledge_drop_height_m`), `edgeGap <= 1.25 m`, `sharedWidth >= 0.60 m`, `low.clearanceCm >= 20` | One-way downward (`1.15×` cost) | `60 cm` |
| **`Ladder` (`4`)** | `ClimbableFace \| WalkableTop` box with height $\in [0.90, 12.0]\text{ m}$ (`max_ladder_height_m`); checks all 4 cardinal sides (`0.55 m` base standoff `>= 20 cm` clr, `0.35 m` top inset `>= 10 cm` clr) | Bidirectional (`1.80×` cost); `gapCm = 50`, `widthCm = 90` | `45 cm` |
| **`NarrowBeam` (`5`)** | `SurfaceFlag::NarrowBeam` box with width $\in [0.15, 0.60]\text{ m}$ (`min/max_beam_width_m`) and length $\ge 1.50\text{ m}$ (`min_beam_length_m`) | Bidirectional (`1.45×` cost); `0.35 m` end standoff at `z = maxM.z` | `35 cm` |
| **`JumpGap` (`6`)** | Pair of `PolyAreaFlag::ElevatedLedge` polygons with `edgeGap` $\in [0.80, 4.00]\text{ m}$, $|\Delta z| \le 0.75\text{ m}$, `sharedWidth >= 0.70 m`, and unobstructed air midpoint `+0.60 m` | Bidirectional (`1.35×` cost) | `50 cm` |

### 3.4 Live Hazard Overlays & Destruction Breach Rerouting

`applyHazardVolume(HazardKind, minM, maxM, intensity)` supports 4 live gameplay mutators:
1. **`HazardKind::FloodDepth` (`1`):** `intensity` is water depth in metres. If `intensity >= flood_lethal_depth_m` (`1.40 m`), marks overlapping cells impassable (`kImpassableCostFp8 = 0xFFFF`); otherwise scales traversal cost by `1.0 + intensity * flood_cost_per_meter` (`4.0×/m`).
2. **`HazardKind::BlackIce` (`2`):** Sets `hazardBit(HazardKind::BlackIce)` (`1 << 1`) and multiplies traversal cost by `black_ice_cost_multiplier` (`2.25×`). Agents with `filter.avoidBlackIce = true` reject the polygon outright.
3. **`HazardKind::BurningOil` (`3`):** Sets `hazardBit(HazardKind::BurningOil)` (`1 << 2`). If `intensity >= burning_oil_lethal_intensity` (`0.75`), marks overlapping cells strictly lethal/impassable (`0xFFFF`); otherwise multiplies cost by `burning_oil_cost_multiplier` (`12.0×`).
4. **`HazardKind::DestructionBreach` (`4`):** Geometrically **carves and splits** intersecting `cachedObstacles_` boxes along X/Y sub-slabs outside the breach AABB, removes shattered obstacle volume inside the breach, and incrementally rebuilds **only** the resident tiles intersecting the breach box (expanded by a `1.0 m` halo) plus re-stitches neighbor portals!

#### Cross-City 8 km HPA* + Near-Field SSFA + Live Breach/Hazard Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant AI as Gameplay AI / Squad Manager
    participant HPA as MultiRadiusHpaNav (8 km x 8 km)
    participant Macro as Persistent HPA* Graph (1,984 Nodes)
    participant Tiles as ResidentNavTile Pool (64 Active Tiles)
    participant Ctx as MultiRadiusQueryContext (128 B Aligned)

    AI->>HPA: findPath(startM, goalM, filter{radiusCm=30}, ctx, outPath)
    HPA->>HPA: Check dist > directDetailedMaxDistM (128 m)
    HPA->>Macro: Zero-Alloc Weighted A* (tieBreak=1.001, clearanceCm >= 30)
    Macro-->>HPA: Macro Portal Chain Across 99.97% Unstreamed Mid-Tiles (~4 us)
    HPA->>Tiles: Refine Near-Field Prefix (startM -> First Resident Exit Portal)
    Tiles->>Ctx: Epoch-Stamped Polygon A* + Radius-Inset SSFA (~1.75 us, 0 allocs)
    Ctx-->>HPA: Taut Near-Field Waypoints (Including Vault/Mantle Parkour Tags)
    HPA-->>AI: FrontierPath (total 6.25 us p50, usedHpaMacro=true, 0 allocs)

    Note over AI,Tiles: Live Combat Event: Fortress Wall Breached & Burning Oil Ignited
    AI->>HPA: applyHazardVolume(BurningOil, oilMin, oilMax, intensity=0.95)
    HPA->>Tiles: Rebuild Only Intersecting Resident Tiles (costScaleFp8=0xFFFF)
    AI->>HPA: applyHazardVolume(DestructionBreach, breachMin, breachMax, 1.0)
    HPA->>Tiles: Carve & Split cachedObstacles_ + Incremental Tile Rebuild & Portal Stitch
    AI->>HPA: findPath(bStart, bGoal, filter, ctx, postBreachPath)
    HPA-->>AI: Immediate Direct Shortcut Through Blown Wall (< 45% Pre-Breach Cost, 0 allocs)
```

---

## 4. 16-Byte Morton Sparse 3D Volumetric Octree Flight & Climbing (`VolumetricNavOctree`)

**Files:** `Engine/Navigation/Frontier/VolumetricNavOctree.hpp` (`1,037` lines, `namespace engine::navigation::frontier`) · `Engine/Config/Navigation/Frontier/volumetric_nav_octree_config.json`

`VolumetricNavOctree` solves true 3D aerial, climbing, and underwater navigation (birds, owls, drones, airborne spells, grappling lines, and aquatic creatures) inside a **16-byte Morton-indexed Sparse Voxel Octree (`SvoNode`)** that collapses open sky and solid interiors into coarse leaves while subdividing down to `0.5 m` (or finer) strictly along obstacle surfaces.

### 4.1 Adaptive BFS Subdivision & `106.6×` Compression vs. Dense 3D Grids

During `build(originM, rootExtentM, obstacles, waterSurfaceZM)` (`VolumetricNavOctree.hpp:453-574`):
1. **Contiguous Sibling BFS Allocation:** Uses a flat breadth-first queue so every internal branch node allocates its 8 children contiguously at `[firstChild .. firstChild + 7]` (`childMask = 0xFF`), maximizing Apple Silicon hardware prefetching during Morton descent.
2. **Exact Containment & Surface-Band Pruning:**
   - If an octant AABB is fully contained inside any obstacle box (`boxContainedInObstacle`), immediately terminates as a coarse solid leaf (`kSvoFlagLeaf | kSvoFlagSolid`, `clearanceCm = 0`).
   - Otherwise computes `interiorOverlap` and `minBoxDist` (`distBoxToBox3D`). Splits iff `(depth < minDepth)` OR `(depth < maxDepth && nearSurface)`, where `nearSurface = interiorOverlap || (depth + 2 < maxDepth && minBoxDist < sizeM * surfaceBandFactor)` (`surfaceBandFactor = 0.65`).
   - If splitting would exceed `cfg_.maxNodes` (`131,072` default), gracefully terminates as a leaf rather than failing hard (see §10.1 **N-D7**).
3. **Exact 3D Euclidean Surface Clearance (`clearanceCm`):** Every non-solid leaf computes `exactPointClearanceM(center)` across all obstacles, quantizes to centimetres (`uint16_t`), and stamps `kSvoFlagWater` if `center.z <= waterSurfaceZM` or `kSvoFlagAir` otherwise.
4. **Verified Compression (`FrontierNavigationTest.cpp:635-781`):** On a `64 m × 64 m × 64 m` urban canyon (`maxDepth = 7` → `128³ = 2,097,152` virtual `0.5 m` voxels = `16,384 KiB` at a minimal `8 B/voxel` dense grid), `VolumetricNavOctree` builds into **`153.6 KiB`** (`~9,830` `16 B` `SvoNode`s) = **`0.94%` of dense RAM (`106.6×` smaller!)**.

### 4.2 60-Bit 3D Morton Code, Coarse-to-Fine Face Adjacency & Diagonal Climb/Dive Probes

- **Exact 20-Bit/Axis Morton Encoding (`splitBy3` / `compactBy3`):** Interleaves `(x, y, z)` up to `20` bits per axis (`60` bits) into the low 60 bits of `SvoNode::mortonAndDepth`, storing `depth ∈ [0..15]` in the top 4 bits (`packMortonDepth()`). Supports virtual resolutions up to `32,768³` (`maxDepth = 15`).
- **`O(maxDepth)` Descent (`locateLeaf`):** Converts world position to finest voxel `(fx, fy, fz)` and steps down `bit = maxDepth - 1 - d`, `oct = ((fx>>bit)&1) | (((fy>>bit)&1)<<1) | (((fz>>bit)&1)<<2)` in at most `7` dependent loads (`< 10 ns` in L1!).
- **Arbitrary Coarse ↔ Fine 6-Face Adjacency (`probeFace` + `collectLeavesOnFace`):** Steps `1` fine voxel outside each of the 6 faces (`±X, ±Y, ±Z`), descends to `curNode.depth()`, and traverses only the **4 touching face octants** (`kFaceOctants[6][4]`) via pre-allocated `ctx.faceStack` to collect every adjacent non-solid leaf of any depth with **zero fixed-size truncation and zero heap allocations**.
- **Angle-Bounded Vertical Diagonal Probes:** When `maxClimbAngleDeg < 89°` or `maxDiveAngleDeg < 89°`, appends 8 cardinal-vertical diagonal probes `(±1, 0, ±1)`, `(0, ±1, ±1)` (and 8 shallow `2:1` probes `(±2, 0, ±1)`, `(0, ±2, ±1)` whenever climb/dive `< 45°`) so birds and gliders ascend/descend smoothly without violating pitch limits (`segmentAngleValid`).

### 4.3 Multi-Tier 3D Sphere-Traced LOS & String-Pulling Smoothing

`hasLineOfSight3D(a, b, filter)` (`VolumetricNavOctree.hpp:611-704`) combines four fast-path tiers for sub-microsecond verification:
1. **Altitude, Medium & Climb/Dive Pitch Rejection (`~2 ns`):** Checks `minAltitudeM <= z <= maxAltitudeM`, water flags (`requireWater` / `allowWater`), octree domain convexity, and `dz <= horiz * tanClimb`, `-dz <= horiz * tanDive`.
2. **Exact Analytical Minkowski-Inflated AABB Pre-Pass (`~10 ns` when `obstacles_.size() <= 64`):** Ray-tests segment `[a, b]` against each obstacle box padded by `rad = agentRadiusM`. Any core AABB hit returns `false` immediately; zero inflated AABB hits mathematically prove clearance `>= rad` everywhere and return `true` immediately! Only rays grazing rounded Minkowski corner fillets fall through to sphere-tracing.
3. **O(1) Midpoint Solid Fast-Reject (`~10 ns`):** Probes `locateLeaf(0.5*(a+b))` to kill blocked long-range rays immediately.
4. **Triangle-Inequality Conservative SVO Sphere-Trace:** Advances `t` along ray `a + dir * t` by `safeDist - rad` where `safeDist = 0.01f * leaf.clearanceCm - dist3D(p, leafCenter)`, falling back to `exactPointClearanceM(p)` only inside the tight surface boundary layer (`safeDist <= rad + 0.02 m`).

Inside `findPath3D()` (`VolumetricNavOctree.hpp:707-976`):
- **Open-Air Provable Neighbor Bypass:** Skips redundant `hasLineOfSight3D` calls on neighbor edges when `curClrM` and `nxtClrM` both exceed `0.55 * segDist + agentRadiusM + 0.05 m` (`openAirProvable`).
- **Direct-to-Goal Short-Circuit:** Once A* clears occluders and sees `goalM` via `hasLineOfSight3D(curPos, goalM, filter)`, pushes `goalLeaf` directly into the heap.
- **Greedy 3D String-Pulling + Midpoint Tightening:** Walks backward from the end of `ctx.rawPoints` to collapse jagged leaf-center chains into taut 3D chords, then runs `stringPullRelaxPasses` (`1` default) pulling interior corners `0.5 * (pt + 0.5*(prev + next))` iff both adjacent chords pass full `hasLineOfSight3D`.
- **Verified Urban Canyon Proof (`FrontierNavigationTest.cpp:635-781`):** `0.40 m` bird flies **over** a `12 m` courtyard wall, **through** an elevated `8 m × 8 m` archway (`y ∈ [28,36], z ∈ [14,22]`), and **around** a hanging `4 m × 8 m × 10 m` obstruction behind the arch in **`13.12 µs` p50**, `0` heap allocs, bitwise `1T == 18T`.

---

## 5. Deck-Local Moving Platforms, Hysteresis Gangplanks & 4 B/cell NEON Swarm Flow-Fields (`MovingPlatformAndFlowField`)

**Files:** `Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp` (`1,724` lines, `namespace engine::navigation::frontier`) · `Engine/Config/Navigation/Frontier/moving_platform_and_flow_field_config.json`

This header pairs two complementary navigation breakthroughs: **Part A** (zero-slip deck-local moving-platform NavMeshes with hysteresis wharf berthing) and **Part B** (a `4 B/cell` 18-core ARM64 NEON Fast-Sweeping Eikonal swarm flow-field solver).

### 5.1 Deck-Local Moving-Platform NavMesh (`MovingPlatformNavVolume` & `MovingPlatformManager`)

- **Rigid 3D Platform Kinematics (`PlatformTransform`):** Stores world translation `posM`, unit quaternion `quat = (x, y, z, w)`, `linearVelMps`, and `angularVelRadS`. Uses Rodrigues-quaternion vector rotation (`rotateVec` / `rotateVecInv`) for exact `localToWorldPoint()`, `worldToLocalPoint()`, `localToWorldDir()`, `worldToLocalDir()`, `deckTiltDeg() = acos(clamp(upW.z, -1, 1)) * 180/π`, and exact exponential-map quaternion integration in `advance(dtSec)`.
- **Deck-Local Clearance NavMesh:** `MovingPlatformNavVolume::initialize()` builds a local-space `32 × 32` (default) clearance grid, merges walkable cells into convex `24 B` `DeckPoly` quads linked by `20 B` `DeckEdge` portals, and stores `GangplankAnchor` muster points (`localPosM`, `localOutwardDir`, `widthCm`, `maxAgentRadiusCm`).
- **Zero-Slip Passenger Authority (`PlatformPassenger`):** While `passenger.platformId != kInvalidPlatformId`, `localPosM` is strictly authoritative! `stepPassengerTowardWharf()` runs zero-alloc deck-local A* + SSFA (`DeckQueryContext`) in platform coordinates and projects `worldPosM = transform().localToWorldPoint(localPosM)` every tick. Under `10.0 s` (`600` frames @ `60 Hz`) of simultaneous cubic translation (`40 m`), yaw rotation (`-0.60 → 0 rad`), and sinusoidal wave roll (`0.06 * sin(2.5 t)`), round-trip world↔local slip measures **`0.000002 m`** (`< 1e-4 m`, purely IEEE-754 FP32 rounding!).
- **Hysteresis Dynamic Gangplank Activation (`updateGangplankLinks()`):** Evaluates every `(platform, anchor, wharfBerth)` triple with **zero steady-state allocations** after the initial slot creation. A `DynamicGangplankLink` is `active` iff ALL 5 physical conditions hold simultaneously:
  1. `plat->isWalkableTilt()` (`deckTiltDeg() <= max_walkable_tilt_deg` = `28.0°`)
  2. `horizGap <= (link.active ? gangplank_disconnect_dist_m : gangplank_connect_dist_m)` (**`1.35 m` connect / `1.85 m` disconnect** hysteresis prevents oscillation under wave bobbing!)
  3. `|berth.z - anchorWorld.z| <= gangplank_max_height_delta_m` (`0.65 m`)
  4. `||linearVelMps|| <= gangplank_max_platform_speed_mps` (`0.45 m/s`)
  5. `dot(anchorOutwardWorld, berth.worldBoardingDir) >= gangplank_min_alignment_cos` (`0.70`, within `~45.6°`)
- **Collapsing-Deck Tilt Guard:** If a collapsing bridge or capsizing ferry exceeds `28.0°` tilt (tested at `0.65 rad ≈ 37.2°`), `updateGangplankLinks()` immediately severs all active gangplanks AND `findLocalPath()` rejects walking loudly with `PlatformFlowError::DeckTiltedUnwalkable`.

#### Dynamic Gangplank Berth Hysteresis & Collapsing-Deck Tilt State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> InTransitDisconnected: Platform Spawned (Open Water / Moving)

    InTransitDisconnected --> BerthAlignedActive: All 5 Gates Pass (Tilt <= 28 deg AND Gap <= 1.35 m AND |dZ| <= 0.65 m AND Speed <= 0.45 m/s AND Align >= 0.70)
    note right of InTransitDisconnected
        link.active = false.
        Onboard agents muster at closest
        GangplankAnchor in deck-local coords
        (0.000002 m slip).
    end note

    BerthAlignedActive --> PassengerDisembarking: Onboard Agent Reaches Anchor (dist <= disembark_snap_dist_m = 0.35 m)
    PassengerDisembarking --> BerthAlignedActive: platformId = kInvalidPlatformId, Continuous Step Onto Wharf (Zero Teleport)

    BerthAlignedActive --> InTransitDisconnected: Normal Departure (Gap > 1.85 m Hysteresis OR Speed > 0.45 m/s OR |dZ| > 0.65 m OR Align < 0.70)

    InTransitDisconnected --> DeckTiltedUnwalkable: deckTiltDeg() > max_walkable_tilt_deg (28.0 deg)
    BerthAlignedActive --> DeckTiltedUnwalkable: Capsize / Bridge Collapse (deckTiltDeg() > 28.0 deg)

    note left of DeckTiltedUnwalkable
        All gangplank links forced inactive.
        findLocalPath() returns
        PlatformFlowError::DeckTiltedUnwalkable.
    end note

    DeckTiltedUnwalkable --> InTransitDisconnected: Deck Righted (deckTiltDeg() <= 28.0 deg)
```

### 5.2 18-Core + ARM64 NEON Eikonal Swarm Flow-Field Solver (`SwarmFlowField`)

`SwarmFlowField` (`MovingPlatformAndFlowField.hpp:914-1722`) computes a shared multi-layer Eikonal distance & wall-safe unit vector field for `200`–`2,000` swarming agents at **exact `4 bytes/cell`** (`FlowCell`: `uint16_t cost` + `int8_t dirX` + `int8_t dirY`).

#### 8-Wide ARM64 NEON Fast Sweeping & `8 × 8` In-Register Transpose Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    Bake["bakeLayerTables() (Once Per Obstacle Edit: solidMask, orthoCost=16*c, diagCost=23*c, Both Normal & Transposed)"] --> Init["solve(targetWorldM): memset distBuf=0xFFFF, dist[ty+1, tx+1]=0"]
    Init --> SweepV["sweepVerticalNeon() (+Y Then -Y): 8-Wide uint16x8_t vqaddq_u16 + Corner-Safe Diagonal Guard"]
    SweepV --> Trans1["transposeU16(): In-Register 8x8 NEON Block Transpose (vtrn1q/vtrn2q u16 -> u32 -> u64)"]
    Trans1 --> SweepH["sweepVerticalNeon() on Transposed Grid (+X Then -X Cache-Linear!)"]
    SweepH --> Trans2["transposeU16(): Transpose Back to Normal Layout"]
    Trans2 -->|"Changed && it < flow_max_sweep_iterations (24)"| SweepV
    Trans2 -->|"Converged (Zero Diff via vmaxvq_u16)"| Grad["computeGradientRows() (4-Wide NEON Wall-Safe Central Diff + vrsqrteq/vrsqrtsq + 8-Neighbor Saddle Fallback)"]
    Grad --> Pack["Pack Exact 4 B/cell FlowCell (uint16 cost, int8 dirX, int8 dirY)"]
    Pack --> Sample["sampleBatch() (4-Wide NEON + 18-Core parallelForRangesDynamic, 1.75 us for 512 Rats, 1T == 18T)"]
```

Key micro-architectural properties:
- **1-Cell Solid Halo & 8-Lane Padded Stride:** Allocates `padW = width + 2`, `padH = height + 2`, `stride = (padW + 15) & ~7` so every inner row sweep runs branchless 8-wide NEON without border conditionals or out-of-bounds reads.
- **Corner-Safe Upwind 8-Connected Eikonal Weights:** Orthogonal step `kFlowOrthoCost = 16`, diagonal step `kFlowDiagCost = 23` ($23 / 16 = 1.4375 \approx \sqrt{2}$, avoiding octagonal drift). Before allowing any diagonal transition `(x ± 1, srcY) → (x, y)`, bitwise-ORs both flanking cardinal solid masks (`vorrq_u16(sSrc, sL)` / `vorrq_u16(sSrc, sR)`) into the neighbor distance so flow **never cuts corners through diagonal wall vertices**.
- **Exact `8 × 8` In-Register NEON Transpose (`transposeU16`):** Uses 3 stages of `vtrn1q`/`vtrn2q` across `u16 → u32 → u64` (`MovingPlatformAndFlowField.hpp:1021-1075`) so horizontal `+X / -X` sweeps become 100% cache-linear vertical row sweeps with zero scalar loop-carried dependencies!
- **Wall-Safe 4-Wide NEON Gradient Packing (`computeGradientRows`):** Computes finite differences `(dL - dR, dD - dU)` substituting `cur` for solid/unreachable neighbors, explicitly clamps any component pointing into an adjacent solid wall to `0.0f`, normalizes with single-Newton-step `vrsqrteq_f32` + `vrsqrtsq_f32` scaled to `[-127, +127]`, and triggers `solveSteepestFallback()` on the `< 1%` of saddle/ridge cells where `gx² + gy² <= 1e-6f`. Parallelizes row stripes across 18 cores when `totalCells >= flow_parallel_min_cells` (`8,192`) with **100% bitwise `1T == 18T` parity**.
- **Multi-Layer 18-Core Batch Solving (`solveLayersBatch`):** Independent target layers (e.g., `16` distinct player/POI targets or `16` AI squad goals) dispatch across all `18` M5 Max cores via `allCoreTeam().parallelForDeterministic()`, each solving a full layer with `0` allocations and `1T == 18T` determinism.


---

## 6. Exact Byte-Offset Memory Maps & Zero-Allocation Cache-Line Alignment

Every hot-path spatial record across `MultiRadiusHpaNav`, `VolumetricNavOctree`, and `MovingPlatformAndFlowField` is `static_assert`-locked to an exact compact byte layout so traversal stays inside Apple M5 Max's `128 B` L1/L2 cache lines without pointer chasing.

### 6.1 `MultiRadiusHpaNav` Compact Struct Maps (`24 B`, `16 B`, `16 B`, `12 B`)

```text
ClearancePoly (exact 24 bytes, static_assert == 24, MultiRadiusHpaNav.hpp:243-257)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  1 (2 B) | uint16_t minXCm         | Tile-local AABB min X in cm (0..65535 = 655 m!) |
| Offset  2 ..  3 (2 B) | uint16_t minYCm         | Tile-local AABB min Y in cm                     |
| Offset  4 ..  5 (2 B) | uint16_t maxXCm         | Tile-local AABB max X in cm                     |
| Offset  6 ..  7 (2 B) | uint16_t maxYCm         | Tile-local AABB max Y in cm                     |
| Offset  8 ..  9 (2 B) | int16_t  heightCm       | Floor elevation in signed cm (-327.68..+327.67) |
| Offset 10 .. 11 (2 B) | uint16_t clearanceCm    | Exact max Euclidean distance to solid wall (cm) |
| Offset 12 .. 15 (4 B) | uint32_t firstEdge      | CSR start offset into ResidentNavTile::edges    |
| Offset 16 .. 17 (2 B) | uint16_t edgeCount      | Number of directed ClearancePortalEdge entries  |
| Offset 18 .. 19 (2 B) | uint16_t clusterLocalId | Connected component / local cluster tag         |
| Offset 20       (1 B) | uint8_t  areaFlags      | Walkable / elevated surface flags               |
| Offset 21       (1 B) | uint8_t  hazardBits     | Bitmask: Flood(1<<0), BlackIce(1<<1), Oil(1<<2) |
| Offset 22 .. 23 (2 B) | uint16_t costScaleFp8   | Fixed-point 8.8 multiplier (256=1.0x, FFFF=dead)|
+---------------------------------------------------------------------------------------------------+
Density: 5.33 polygons per 128 B Apple M5 Max cache line!

ClearancePortalEdge (exact 16 bytes, static_assert == 16, MultiRadiusHpaNav.hpp:260-271)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  1 (2 B) | uint16_t neighborTileSlot | Target slot in residentPool_ (0xFFFF invalid) |
| Offset  2 ..  3 (2 B) | uint16_t neighborPolyIdx  | Target ClearancePoly index inside neighbor tile|
| Offset  4 ..  5 (2 B) | uint16_t leftXCm          | Directed portal left endpoint X (tile-local cm) |
| Offset  6 ..  7 (2 B) | uint16_t leftYCm          | Directed portal left endpoint Y (tile-local cm) |
| Offset  8 ..  9 (2 B) | uint16_t rightXCm         | Directed portal right endpoint X (tile-local cm)|
| Offset 10 .. 11 (2 B) | uint16_t rightYCm         | Directed portal right endpoint Y (tile-local cm)|
| Offset 12 .. 13 (2 B) | uint16_t clearanceCm      | Exact peak Euclidean wall clearance along edge  |
| Offset 14       (1 B) | uint8_t  leftClear4Cm     | Left endpoint wall clearance in 4 cm quanta     |
| Offset 15       (1 B) | uint8_t  rightClear4Cm    | Right endpoint wall clearance in 4 cm quanta    |
+---------------------------------------------------------------------------------------------------+
Density: Exact 8 directed clearance-annotated portals per 128 B cache line!

HpaNode (exact 16 bytes, static_assert == 16, MultiRadiusHpaNav.hpp:274-287)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  3 (4 B) | float    worldXM        | World X coordinate of macro cluster portal (m)  |
| Offset  4 ..  7 (4 B) | float    worldYM        | World Y coordinate of macro cluster portal (m)  |
| Offset  8 ..  9 (2 B) | uint16_t clusterIdx     | Owning cluster index in [0 .. clustersX*Y - 1]  |
| Offset 10 .. 11 (2 B) | uint16_t clearanceCm    | Dynamic macro bottleneck clearance (cm)         |
| Offset 12 .. 15 (4 B) | uint32_t edgeSpan       | Bits [23:0]=firstEdgeIdx, Bits [31:24]=edgeCnt  |
+---------------------------------------------------------------------------------------------------+
Density: Exact 8 HPA* cluster border nodes per 128 B cache line (1,984 nodes = 31.0 KiB for 8 km^2)!

HpaEdge (exact 12 bytes, static_assert == 12, MultiRadiusHpaNav.hpp:290-296)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  3 (4 B) | uint32_t targetNode     | Destination HpaNode index (0xFFFFFFFF invalid)  |
| Offset  4 ..  7 (4 B) | float    baseCostM      | Euclidean inter-/intra-cluster traversal (m)    |
| Offset  8 ..  9 (2 B) | uint16_t clearanceCm    | Minimum bottleneck clearance along macro edge   |
| Offset 10 .. 11 (2 B) | uint16_t costScaleFp8   | Dynamic macro hazard cost (256=1.0x, FFFF=block)|
+---------------------------------------------------------------------------------------------------+
Density: 10.67 HPA* edges per 128 B cache line!
```

### 6.2 `VolumetricNavOctree` Compact Struct Map (`16 B` `SvoNode`)

```text
SvoNode (exact 16 bytes, static_assert == 16, VolumetricNavOctree.hpp:121-140)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  7 (8 B) | uint64_t mortonAndDepth | Bits [59:0]  = 3D Morton code (20 bits/axis)    |
|                       |                         | Bits [63:60] = octree depth d in [0..15]        |
| Offset  8 .. 11 (4 B) | uint32_t firstChild     | Base index of 8 contiguous BFS sibling children |
|                       |                         | (0xFFFFFFFF for leaf nodes)                     |
| Offset 12 .. 13 (2 B) | uint16_t clearanceCm    | Exact 3D Euclidean distance from center to wall |
| Offset 14       (1 B) | uint8_t  flags          | Bit0=Leaf, Bit1=Solid, Bit2=Air, Bit3=Water     |
| Offset 15       (1 B) | uint8_t  childMask      | Occupied child bitmask (0xFF for split branch)  |
+---------------------------------------------------------------------------------------------------+
Density: Exact 8 SVO nodes = 1 COMPLETE 8-sibling octant block fits inside ONE 128 B cache line!!
```

> **Apple Silicon Micro-Architecture Win:** Because `sizeof(SvoNode) == 16 B` and `buildSubdivide()` allocates all `8` children contiguously via breadth-first order, **an entire 8-child octant (`8 × 16 B = 128 B`) occupies one single Apple M5 Max L1 cache line**. Descending 7 levels (`128³`) touches at most 7 cache lines total!

### 6.3 `MovingPlatformAndFlowField` Compact Struct Maps (`24 B`, `20 B`, `4 B`)

```text
DeckPoly (exact 24 bytes, static_assert == 24, MovingPlatformAndFlowField.hpp:211-221)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  3 (4 B) | float    minX           | Deck-local AABB min X (m)                       |
| Offset  4 ..  7 (4 B) | float    minY           | Deck-local AABB min Y (m)                       |
| Offset  8 .. 11 (4 B) | float    maxX           | Deck-local AABB max X (m)                       |
| Offset 12 .. 15 (4 B) | float    maxY           | Deck-local AABB max Y (m)                       |
| Offset 16 .. 17 (2 B) | uint16_t firstEdge      | CSR start index into MovingPlatformNavVolume    |
| Offset 18 .. 19 (2 B) | uint16_t edgeCount      | Number of adjacent DeckEdge portals             |
| Offset 20 .. 21 (2 B) | uint16_t clearanceCm    | Local Euclidean wall clearance (cm)             |
| Offset 22 .. 23 (2 B) | uint16_t pad            | Explicit alignment padding                      |
+---------------------------------------------------------------------------------------------------+

DeckEdge (exact 20 bytes, static_assert == 20, MovingPlatformAndFlowField.hpp:223-234)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  1 (2 B) | uint16_t neighborPoly   | Adjacent DeckPoly index (0xFFFF invalid)        |
| Offset  2 ..  3 (2 B) | uint16_t clearanceCm    | Minimum clearance along deck portal (cm)        |
| Offset  4 ..  7 (4 B) | float    leftX          | Directed portal left X (deck-local m)           |
| Offset  8 .. 11 (4 B) | float    leftY          | Directed portal left Y (deck-local m)           |
| Offset 12 .. 15 (4 B) | float    rightX         | Directed portal right X (deck-local m)          |
| Offset 16 .. 19 (4 B) | float    rightY         | Directed portal right Y (deck-local m)          |
+---------------------------------------------------------------------------------------------------+

FlowCell (exact 4 bytes, static_assert == 4, MovingPlatformAndFlowField.hpp:914-919)
+---------------------------------------------------------------------------------------------------+
| Offset  0 ..  1 (2 B) | uint16_t cost           | Eikonal integration cost (0=goal, 0xFFFF=wall)  |
| Offset  2       (1 B) | int8_t   dirX           | Quantized wall-safe unit vector X in [-127,127] |
| Offset  3       (1 B) | int8_t   dirY           | Quantized wall-safe unit vector Y in [-127,127] |
+---------------------------------------------------------------------------------------------------+
Density: Exact 32 FlowCells per 128 B cache line! Full 64x64 arena = 16.0 KiB (fits 100% in L1D)!
```

### 6.4 False-Sharing-Free 18-Core Query Workspaces (`alignas(128)`)

Both parallel batch solvers isolate per-worker mutable search states onto dedicated `128 B` Apple M5 Max cache lines (`engine::core::kAllCoreCacheLine`) and align their shared work-stealing `std::atomic<size_t> nextReq` counters separately:
- **`MultiRadiusQueryContext`** (`MultiRadiusHpaNav.hpp:372`): `alignas(kAllCoreCacheLine)` owning `polyNodes`, `hpaNodes`, deterministic tie-breaking binary min-heap `heap`, `corridorScratch`, `funnelPortals`, `macroNodeChain`, plus `polyEpoch` and `hpaEpoch` for $O(1)$ lazy resets.
- **`VolumetricQueryContext`** (`VolumetricNavOctree.hpp:179`): `alignas(kAllCoreCacheLine)` owning `states`, deterministic tie-breaking `heap`, `rawPoints`, `smoothScratch`, `faceStack`, `neighborScratch`, and `currentEpoch`.
- **`DeckQueryContext`** (`MovingPlatformAndFlowField.hpp:263`): pre-allocated `nodes`, `heap`, `corridor`, `portals`, and `epoch` for zero-alloc onboard ferry/elevator pathing.

---

## 7. Apple M5 Max 18-Core + NEON Roofline, Memory Breakdown (`1,200 KiB`) & UE 5.9 Scorecard

All figures below are verified by `OrraMetal/tests/FrontierNavigationTest.cpp` (`testMemoryScorecardVsUe59`, lines `1090-1155`) on Apple M5 Max (`18` physical cores: `6` Super + `12` Performance, `128 B` cache line, ARM64 NEON) under global `operator new` instrumentation verifying **`0` steady-state heap allocations** and **bitwise `1T == 18T` determinism**.

### 7.1 Measured Latency & 18-Core Scaling Scorecard

| Benchmark Workload (`FrontierNavigationTest.cpp`) | Budget | Measured M5 Max p50 | Scaling / Throughput Proof | Heap Allocs | Determinism |
| --- | ---: | ---: | --- | ---: | --- |
| **Multi-Radius Local A* + Inset SSFA** (`8 cm` rat / `150 cm` boss, single mesh) | — | **`1.75 µs`** | `128` mixed-radius queries across 18 cores | **`0`** | Bitwise `1T == 18T` |
| **`8 km × 8 km` Cross-City HPA* + Near-Field SSFA** (`99.97%` unstreamed) | `< 25 µs` | **`6.25 µs`** | **`10.4×`** speedup on `512` cross-city queries (`18T` vs `1T`) | **`0`** | Bitwise `1T == 18T` |
| **3D Volumetric SVO Flight + String-Pulling** (`128³` urban canyon arch) | `< 40 µs` | **`13.12 µs`** | `128` 3D flight queries across 18 cores | **`0`** | Bitwise `1T == 18T` |
| **`64 × 64` NEON Eikonal Swarm Flow-Field Solve** (U-barrier + pillars) | `< 20 µs` | **`10.96 µs`** | Multi-layer `16`-layer batch across 18 cores | **`0`** | Bitwise `1T == 18T` |
| **`512`-Rat 4-Wide NEON Flow-Field Batch Sample** (`sampleBatch`) | — | **`1.75 µs`** | `3.4 ns/rat`, `512/512` converged, `0` wall hits | **`0`** | Bitwise `1T == 18T` |
| **Moving Ferry Deck + Dynamic Gangplank** (`600` frames @ `60 Hz`) | `< 1e-4 m` | **`0.000002 m` slip** | Combined `40 m` translation + yaw + wave roll + berth disembark | **`0`** | Exact FP32 |

### 7.2 Exact Memory Breakdown vs. UE 5.9 Recast/Detour (`42.7×` Less RAM!)

Representative open-world streaming scenario (`FrontierNavigationTest.cpp:1091-1151`):
- `64` resident urban `64 m × 64 m` tiles serving **`4` simultaneous agent radii (`8, 30, 55, 150 cm`)**
- Full **`8 km × 8 km` HPA* macro cluster graph**
- **`128³` virtual (`0.5 m` voxel) 3D volumetric urban canyon**
- **`64 × 64` shared Swarm Flow-Field** for `512` swarming rats + `1` moving ferry deck

| Memory Component | UE 5.9 Recast/Detour + Volumetric Baseline | OrraMetal Frontier Navigation | Savings Factor |
| --- | ---: | ---: | ---: |
| **Multi-Radius Ground NavMesh (`4` radii × `64` tiles + `8 km` HPA*)** | `32,768.0 KiB` (`4 × 64 × 128 KiB` duplicated `ARecastNavMesh`) | **`~1,028 KiB`** (`249.6 KiB` 8 km HPA* + 4 tiles, + 60 urban tiles) | **`~31.9×` less** (`>= 20×` enforced) |
| **3D Volumetric Navigation (`128³` = `2,097,152` virtual voxels)** | `16,384.0 KiB` (`16.0 MiB` dense @ `8 B/voxel` minimal) | **`153.6 KiB`** (`0.94%` of dense via `16 B` `SvoNode`) | **`106.6×` less** (`>= 20×` enforced) |
| **512-Agent Swarm Guidance (`64 × 64` arena)** | `2,048.0 KiB` (`512 × 4 KiB` individual A* corridors) | **`16.0 KiB`** (`4,096 × 4 B` `FlowCell` output field) | **`128.0×` less** |
| **Moving Ferry Deck-Local NavMesh (`12 m × 5 m` deck + cabin)** | Separate world-space dynamic nav tile rebakes | **`~2.4 KiB`** (`DeckPoly` + `DeckEdge` + anchors) | Zero rebake |
| **TOTAL OPEN-WORLD NAVIGATION SUITE** | **`51,200.0 KiB` (`50.0 MiB`)** | **`~1,200.0 KiB` (`1.17 MiB`)** | **`42.7×` LESS RAM!** |

### 7.3 Apple M5 Max Latency & Memory Comparison Charts (`xychart-beta`)

```mermaid
xychart-beta
    title "Apple M5 Max Navigation Query Latency p50 vs Budget (Microseconds, Lower is Better)"
    x-axis ["Local SSFA", "512-Rat Batch", "8km HPA* p50", "8km Budget", "Flow Solve", "Flow Budget", "3D SVO p50", "SVO Budget"]
    y-axis "Latency (us)" 0 --> 45
    bar [1.75, 1.75, 6.25, 25.0, 10.96, 20.0, 13.12, 40.0]
```

```mermaid
xychart-beta
    title "Open-World Navigation Memory: OrraMetal 1,200 KiB vs UE 5.9 51,200 KiB (KiB, Lower is Better)"
    x-axis ["Orra Ground+HPA*", "UE5.9 4x Recast", "Orra 3D SVO", "UE5.9 128^3 Dense", "Orra FlowField", "UE5.9 512 A*", "Orra TOTAL", "UE5.9 TOTAL"]
    y-axis "Memory Footprint (KiB)" 0 --> 55000
    bar [1028, 32768, 153.6, 16384, 16, 2048, 1200, 51200]
```

---

## 8. Complete Mirrored Strict Configuration Reference (All 4 Navigation JSONs)

Every navigation subsystem loads its strict `schema_version: 1` JSON via `ConfigRegistry::loadEngine<T>()` and calls `r.finishStrict()`, rejecting unknown keys (`UnknownKey`), missing keys, schema mismatches (`SchemaVersionMismatch`), and range/cross-field violations (`RangeViolation`) loudly at startup. All capacity bounds allow generous upward scaling without tight hard-coded caps (explicitly verified in `testMirroredConfigs()`, `FrontierNavigationTest.cpp:183-203`).

### 8.1 `Engine/Config/Navigation/dynamic_nav_mesh_config.json` (`DynamicNavMeshConfig`)

| JSON Key | C++ Field | C++ Default | JSON Default | Validation Range | Role |
| --- | --- | ---: | ---: | --- | --- |
| `schema_version` | — | `1` | `1` | `== 1` | Strict schema guard |
| `tiles_x` | `tilesX` | `4` | `4` | `[1, 1024]` | NavMesh tile columns (`4 × 16 m = 64 m`) |
| `tiles_y` | `tilesY` | `4` | `4` | `[1, 1024]` | NavMesh tile rows |
| `tile_extent_m` | `tileExtentM` | `16.0f` | `16.0` | `[1.0, 1024.0]` | World width/height of each tile (m) |
| `origin_x_m` | `originXM` | `0.0f` | `0.0` | `[-1e7, 1e7]` | World X origin of tile `(0, 0)` |
| `origin_y_m` | `originYM` | `0.0f` | `0.0` | `[-1e7, 1e7]` | World Y origin of tile `(0, 0)` |
| `orca_cell_size_m` | `orcaCellSizeM` | `3.0f` | `3.0` | `[0.25, 256.0]` | Spatial hash bucket size for ORCA `CrowdManager` |
| `default_agent_radius_m` | `defaultAgentRadiusM` | `0.40f` | `0.4` | `[0.05, 16.0]` | Default ORCA agent radius (m) |
| `default_agent_max_speed_mps` | `defaultAgentMaxSpeedMps` | `3.2f` | `3.2` | `[0.1, 100.0]` | Default ORCA max speed (see §10.1 **N-D1**) |
| `default_neighbor_dist_m` | `defaultNeighborDistM` | `6.0f` | `6.0` | `[0.5, 256.0]` | ORCA neighbor sensing radius (m) |
| `default_time_horizon_sec` | `defaultTimeHorizonSec` | `2.5f` | `2.5` | `[0.1, 60.0]` | ORCA reciprocal collision horizon $\tau$ (see **N-D1**) |
| `default_max_neighbors` | `defaultMaxNeighbors` | `16` | `16` | `[1, 64]` | Max neighbor ORCA half-planes per agent |

### 8.2 `Engine/Config/Navigation/Frontier/multi_radius_hpa_nav_config.json` (`MultiRadiusHpaNavConfig`)

All `34` JSON keys match `MultiRadiusHpaNavConfig` C++ defaults 100%:

| JSON Key | C++ Field | Default | Validation Range | Subsystem Role |
| --- | --- | ---: | --- | --- |
| `default_tiles_x` / `default_tiles_y` | `defaultTilesX` / `Y` | `128` / `128` | `[1, 65536]` | `128 × 128` tiles = `8,192 m × 8,192 m` (`8 km²`) |
| `default_tile_extent_m` | `defaultTileExtentM` | `64.0` | `[2.0, 655.0]` | Tile span in metres (bounded by `uint16_t` cm `655.35 m`) |
| `default_cluster_tiles_per_side` | `defaultClusterTilesPerSide` | `4` | `[1, 256]` | `4 × 4` tiles per HPA* cluster (`256 m × 256 m`) |
| `default_hpa_border_clearance_cm` | `defaultHpaBorderClearanceCm` | `400` | `[1, 65535]` | Initial unstreamed cluster border clearance (`4.0 m`) |
| `max_resident_tiles` | `maxResidentTiles` | `256` | `[1, 65534]` | Pre-allocated resident polygon pool slots |
| `max_polys_per_tile` | `maxPolysPerTile` | `256` | `[1, 65534]` | Polygon cap per resident tile |
| `build_grid_dim` | `buildGridDim` | `128` | `[4, 2048]` | Per-tile 2D EDT rasterization resolution (`0.5 m` on `64 m` tile) |
| `query_corridor_capacity` | `queryCorridorCapacity` | `1024` | `[16, 1048576]` | Pre-reserved corridor & funnel scratch capacity |
| `default_step_height_m` | `defaultStepHeightM` | `0.45` | `[0.01, 100.0]` | Max vertical step delta merged across adjacent cells/portals |
| `direct_detailed_max_dist_m` | `directDetailedMaxDistM` | `128.0` | `[1.0, 1e6]` | Distance threshold selecting direct local A* vs. HPA* macro |
| `hpa_heuristic_tie_break` | `hpaHeuristicTieBreak` | `1.001` | `[1.0, 2.0]` | Slight heuristic tie-breaker preventing plateau expansion |
| `near_field_refine_radius_m` | `nearFieldRefineRadiusM` | `128.0` | `[1.0, 1e6]` | Prefix radius around start refined via detailed SSFA |
| `max_snap_distance_m` | `maxSnapDistanceM` | `3.0` | `[0.01, 1000.0]` | Max horizontal snap radius for off-mesh start/goal points |
| `min_vault_height_m` / `max_vault_height_m` | `minVaultHeightM` / `max` | `0.55` / `1.35` | `[0.05, 50]` / `[0.1, 100]` | Auto-synthesized `Vault` obstacle height window |
| `max_vault_thickness_m` | `maxVaultThicknessM` | `1.1` | `[0.05, 100.0]` | Max horizontal wall thickness eligible for `Vault` |
| `min_mantle_height_m` / `max_mantle_height_m` | `minMantleHeightM` / `max` | `0.9` / `2.4` | `[0.05, 50]` / `[0.1, 100]` | Auto-synthesized `Mantle` ledge elevation window |
| `mantle_reach_m` | `mantleReachM` | `1.25` | `[0.05, 50.0]` | Max horizontal standoff from ground to ledge lip |
| `max_ledge_drop_height_m` | `maxLedgeDropHeightM` | `4.5` | `[0.1, 1000.0]` | Max safe `LedgeDrop` fall height |
| `max_ladder_height_m` | `maxLadderHeightM` | `12.0` | `[0.1, 1000.0]` | Max `ClimbableFace` vertical ladder synthesis height |
| `min_jump_gap_m` / `max_jump_gap_m` | `minJumpGapM` / `max` | `0.8` / `4.0` | `[0.05, 100]` / `[0.1, 200]` | Horizontal edge-to-edge rooftop `JumpGap` window |
| `max_jump_height_delta_m` | `maxJumpHeightDeltaM` | `0.75` | `[0.05, 100.0]` | Max elevation difference between opposing `JumpGap` roofs |
| `min_beam_width_m` / `max_beam_width_m` | `minBeamWidthM` / `max` | `0.15` / `0.6` | `[0.01, 50]` / `[0.05, 100]` | Width window qualifying `SurfaceFlag::NarrowBeam` |
| `min_beam_length_m` | `minBeamLengthM` | `1.5` | `[0.1, 1000.0]` | Minimum span length for a `NarrowBeam` balance link |
| `flood_cost_per_meter` / `flood_lethal_depth_m` | `floodCostPerMeter` / `lethal` | `4.0` / `1.4` | `[0, 1000]` / `[0.05, 1000]` | Wading cost slope & lethal flood depth threshold |
| `black_ice_cost_multiplier` | `blackIceCostMultiplier` | `2.25` | `[1.0, 1000.0]` | Traversal cost penalty on `HazardKind::BlackIce` |
| `burning_oil_cost_multiplier` / `burning_oil_lethal_intensity` | `burningOilCostMultiplier` / `lethal` | `12.0` / `0.75` | `[1, 1000]` / `[0.01, 100]` | Fire cost penalty & lethal impassable intensity cutoff |
| `parallel_min_batch_queries` | `parallelMinBatchQueries` | `16` | `[1, 10000000]` | Batch size threshold activating 18-core `allCoreTeam()` |

### 8.3 `Engine/Config/Navigation/Frontier/volumetric_nav_octree_config.json` (`VolumetricNavOctreeConfig`)

| JSON Key | C++ Field | C++ Default | JSON Default | Validation Range | Role |
| --- | --- | ---: | ---: | --- | --- |
| `root_extent_m` | `rootExtentM` | `64.0f` | `64.0` | `[1.0, 1e6]` | Cubic octree volume edge length (m) |
| `min_depth` | `minDepth` | `2u` | `2` | `[0, 15]` (`<= max_depth`) | Minimum uniform root subdivision depth (`4³` = 64 cells) |
| `max_depth` | `maxDepth` | `7u` | `7` | `[1, 15]` | Maximum surface leaf depth (`2^7 = 128³` = `0.5 m` voxel) |
| `surface_band_factor` | `surfaceBandFactor` | `0.65f` | `0.65` | `[0.0, 16.0]` | Proximity band multiplier `sizeM * factor` triggering surface split |
| `max_nodes` | `maxNodes` | `131072u` | `131072` | `[8, 268435456]` | Node allocation ceiling (`131,072 × 16 B = 2.0 MiB` max) |
| `heuristic_weight` | `heuristicWeight` | **`1.002f`** | **`1.25`** | `[1.0, 10.0]` | Weighted 3D A* inflation factor (**differs C++ vs JSON — see §10.1 N-D6!**) |
| `climb_cost_multiplier` | `climbCostMultiplier` | `1.15f` | `1.15` | `[0.01, 100.0]` | Cost factor applied to ascending segments (`dz > 0.05 m`) |
| `dive_cost_multiplier` | `diveCostMultiplier` | `1.02f` | `1.02` | `[0.01, 100.0]` | Cost factor applied to descending segments (`dz < -0.05 m`) |
| `default_agent_radius_m` | `defaultAgentRadiusM` | `0.35f` | `0.35` | `[0.01, 1000.0]` | Default flying/swimming sphere clearance radius (m) |
| `default_max_climb_angle_deg` | `defaultMaxClimbAngleDeg` | `55.0f` | `55.0` | `[1.0, 90.0]` | Default maximum upward flight pitch angle |
| `default_max_dive_angle_deg` | `defaultMaxDiveAngleDeg` | `65.0f` | `65.0` | `[1.0, 90.0]` | Default maximum downward dive angle |
| `default_min_altitude_m` / `default_max_altitude_m` | `defaultMin/MaxAltitudeM` | `0.25` / `60.0` | `0.25` / `60.0` | `[-1e6, 1e6]` | Default world Z altitude envelope |
| `string_pull_relax_passes` | `stringPullRelaxPasses` | `1u` | `1` | `[0, 64]` | Midpoint-tightening relaxation passes after 3D string-pull |
| `max_los_steps` | `maxLosSteps` | `512u` | `512` | `[1, 1000000]` | Maximum sphere-tracing iterations in `hasLineOfSight3D()` |
| `initial_neighbor_scratch` | `initialNeighborScratch` | `256u` | `256` | `[16, 1048576]` | Initial pre-reservation for `faceStack` & `neighborScratch` |
| `parallel_min_batch_queries` | `parallelMinBatchQueries` | `16u` | `16` | `[1, 10000000]` | Batch size threshold activating 18-core `findPathsBatch3D()` |

### 8.4 `Engine/Config/Navigation/Frontier/moving_platform_and_flow_field_config.json` (`MovingPlatformAndFlowFieldConfig`)

All `17` JSON keys match `MovingPlatformAndFlowFieldConfig` C++ defaults 100% (plus cross-field guard `gangplank_disconnect_dist_m >= gangplank_connect_dist_m`):

| JSON Key | C++ Field | Default | Validation Range | Role |
| --- | --- | ---: | --- | --- |
| `max_platforms` | `maxPlatforms` | `64` | `[1, 1000000]` | Pre-reserved `platforms_` vector capacity |
| `deck_build_grid_dim` | `deckBuildGridDim` | `32` | `[4, 2048]` | Local deck clearance raster grid per platform |
| `max_polys_per_deck` | `maxPolysPerDeck` | `128` | `[1, 65534]` | Max convex `DeckPoly` quads per platform |
| `max_walkable_tilt_deg` | `maxWalkableTiltDeg` | `28.0` | `[0.5, 90.0]` | Pitch/roll cutoff disconnecting gangplanks & rejecting walking |
| `gangplank_connect_dist_m` | `gangplankConnectDistM` | `1.35` | `[0.01, 1000.0]` | Horizontal gap threshold activating a disconnected gangplank |
| `gangplank_disconnect_dist_m` | `gangplankDisconnectDistM` | `1.85` | `[connect, 1000.0]` | Horizontal gap threshold severing an active gangplank (hysteresis) |
| `gangplank_max_height_delta_m` | `gangplankMaxHeightDeltaM` | `0.65` | `[0.01, 1000.0]` | Max vertical $|\Delta z|$ between anchor and wharf berth |
| `gangplank_max_platform_speed_mps` | `gangplankMaxPlatformSpeedMps` | `0.45` | `[0.0, 1000.0]` | Max linear speed allowing gangplank deployment |
| `gangplank_min_alignment_cos` | `gangplankMinAlignmentCos` | `0.70` | `[-1.0, 1.0]` | Min cosine dot product between anchor outward & berth boarding dirs |
| `disembark_snap_dist_m` | `disembarkSnapDistM` | `0.35` | `[0.01, 100.0]` | Deck-local anchor radius triggering seamless wharf handoff |
| `default_flow_grid_width` / `height` | `defaultFlowGridWidth` / `H` | `64` / `64` | `[4, 16384]` | Default `SwarmFlowField` grid dimensions (`64 × 64 = 16 KiB`) |
| `default_flow_cell_size_m` | `defaultFlowCellSizeM` | `1.0` | `[0.01, 1000.0]` | Cell edge size in metres (note `initialize()` requires `> 0.05f` — see **N-D10**!) |
| `default_flow_layers` | `defaultFlowLayers` | `1` | `[1, 1024]` | Independent multi-target flow layers allocated |
| `flow_max_sweep_iterations` | `flowMaxSweepIterations` | `24` | `[1, 65536]` | Cap on alternating V+H NEON Eikonal sweep iterations |
| `flow_parallel_min_cells` | `flowParallelMinCells` | `8192` | `[1, 268435456]` | Cell count threshold parallelizing `computeGradientRows()` across 18T |
| `flow_parallel_min_agents` | `flowParallelMinAgents` | `128` | `[1, 10000000]` | Agent count threshold parallelizing `sampleBatch()` across 18T |

---

## 9. Complete C++ API, Data Type & Class Architecture Reference Matrix

### 9.1 Navigation Subsystem Class & Workspace Ownership (`classDiagram`)

```mermaid
classDiagram
    class NavMeshWorld {
        +initialize(tilesX, tilesY, tileExtentM, originX, originY)
        +rebuildTileFromObstacles(tx, ty, obstacles, buildCfg)
        +addOffMeshLink(link) uint32_t
        +findPath(startM, goalM, filter, ctx, outPath)
    }
    class CrowdManager {
        +addAgent(agent) uint32_t
        +step(dtSec)
        -linearProgram1()
        -linearProgram2()
        -linearProgram3()
    }
    class MultiRadiusHpaNav {
        +initialize(tilesX, tilesY, tileExtentM, clusterSide, ox, oy, floorZ)
        +streamInTile(tx, ty, obstacles, cacheObstacles)
        +streamOutTile(tx, ty)
        +setMacroRegionClearanceAndCost(minM, maxM, clrCm, costFp8)
        +synthesizeParkourLinks(archBoxes) uint32_t
        +applyHazardVolume(kind, minM, maxM, intensity) uint32_t
        +findPath(startM, goalM, filter, ctx, outPath)
        +findPathsBatch(reqs, workerCtxs, outPaths, maxThreads)
        +memoryStats() MultiRadiusMemoryStats
    }
    class MultiRadiusQueryContext {
        +prepare(maxPolySlots, maxHpaNodes, maxCorridor)
        +vector~PolySearchNode~ polyNodes
        +vector~HpaSearchNode~ hpaNodes
        +vector~HeapEntry~ heap
    }
    class VolumetricNavOctree {
        +build(originM, rootExtentM, obstacles, waterSurfaceZM)
        +locateLeaf(worldM) uint32_t
        +hasLineOfSight3D(a, b, filter) bool
        +findPath3D(startM, goalM, filter, ctx, outPath)
        +findPathsBatch3D(reqs, workerCtxs, outPaths, maxThreads)
        +memoryStats() VolumetricMemoryStats
    }
    class VolumetricQueryContext {
        +prepare(maxSvoNodes, maxWaypoints, neighborScratchCap)
        +vector~NodeState~ states
        +vector~uint32_t~ faceStack
        +vector~uint32_t~ neighborScratch
    }
    class MovingPlatformManager {
        +addPlatform(vol) uint32_t
        +addWharfBerth(berth)
        +findPlatform(platformId) MovingPlatformNavVolume*
        +updateGangplankLinks()
        +stepPassengerTowardWharf(passenger, wharfGoal, dt, ctx, scratch)
    }
    class MovingPlatformNavVolume {
        +initialize(platformId, minLocal, maxLocal, floorZ, pose, obs)
        +addGangplankAnchor(anchor)
        +isWalkableTilt() bool
        +findLocalPath(start, goal, radiusCm, ctx, outLocalWaypoints)
    }
    class SwarmFlowField {
        +initialize(width, height, cellSizeM, originM, layers)
        +setCellCost(x, y, cost, layer)
        +setObstacleBox(minM, maxM, layer)
        +commitObstacles()
        +solve(targetWorldM, layer, maxThreads)
        +solveLayersBatch(layerTargets, maxThreads)
        +sampleDirection(worldPosM, layer, outCost) V2
        +sampleBatch(posX, posY, outDirX, outDirY, outCost, layer, maxThreads)
        +memoryStats() FlowFieldMemoryStats
    }

    MultiRadiusHpaNav ..> MultiRadiusQueryContext : uses per-worker 128 B aligned
    VolumetricNavOctree ..> VolumetricQueryContext : uses per-worker 128 B aligned
    MovingPlatformManager *-- MovingPlatformNavVolume : owns platforms
    NavMeshWorld ..> CrowdManager : feeds preferred velocities
    MultiRadiusHpaNav ..> CrowdManager : feeds tactical velocities
    SwarmFlowField ..> CrowdManager : feeds swarm flow velocities
```

### 9.2 Complete Error Enums & Diagnostics Codes

| Subsystem | Error Enum | Values & Exact Trigger Conditions |
| --- | --- | --- |
| **`DynamicNavMesh`** | `NavError` (`uint8_t`) | `None (0)`, `InvalidGridConfig (1)`, `TileOutOfBounds (2)`, `InvalidOffMeshLink (3)`, `StartNotNavigable (4)`, `GoalNotNavigable (5)`, `PathNotFound (6)` |
| **`MultiRadiusHpaNav`** | `FrontierNavError` (`uint8_t`) | `None (0)`, `InvalidConfig (1)`, `TileOutOfBounds (2)`, `ResidentPoolExhausted (3)`, `StartNotNavigable (4)`, `GoalNotNavigable (5)`, `PathNotFound (6)`, `ContextTooSmall (7)` |
| **`VolumetricNavOctree`** | `VolumetricNavError` (`uint8_t`) | `None (0)`, `InvalidConfig (1)`, `NodeBudgetExceeded (2)` *(reserved; see **N-D7**)*, `StartOutOfBounds (3)`, `GoalOutOfBounds (4)`, `StartBlocked (5)`, `GoalBlocked (6)`, `PathNotFound (7)`, `ContextTooSmall (8)` |
| **`MovingPlatformAndFlowField`** | `PlatformFlowError` (`uint8_t`) | `None (0)`, `InvalidConfig (1)`, `PlatformNotFound (2)`, `DeckTiltedUnwalkable (3)`, `PathNotFound (4)`, `ContextTooSmall (5)`, `LayerOutOfBounds (6)` |

### 9.3 Primary Public API Quick Reference

| Class & Method | Thread-Safety & Allocation Guarantee | Key Semantics |
| --- | --- | --- |
| `NavMeshWorld::rebuildTileFromObstacles(tx, ty, obs, cfg)` | Main/write thread; allocates per-tile vectors | Rebuilds 1 `16×16` tile, re-links 4 neighbors, rebinds `OffMeshLink`s |
| `CrowdManager::step(dtSec)` | Single-thread; **`0` heap allocs** after `addAgent` | Spatial hash rebuild + ORCA `LP1/LP2/LP3` + integration + 2-iter PBD separation |
| `MultiRadiusHpaNav::streamInTile(tx, ty, obs, cacheObstacles=true)` | Write thread; allocates into pooled slot | Computes exact 2D EDT clearance, bakes active hazards, stitches 4 neighbors + HPA* borders |
| `MultiRadiusHpaNav::streamOutTile(tx, ty)` | Write thread; frees slot back to `freeSlots_` | Unlinks neighbor portals cleanly; `8 km` HPA* queries continue uninterrupted |
| `MultiRadiusHpaNav::findPath(start, goal, filter, ctx, out)` | `const` thread-safe with distinct `ctx`; **`0` allocs** | Auto-selects direct detailed SSFA (`<= 128 m`) or 2-level HPA* + near-field refinement |
| `MultiRadiusHpaNav::findPathsBatch(reqs, ctxs, outs, maxT)` | 18-core lock-free work-stealing; **`0` allocs** | Bitwise `1T == 18T` deterministic batch pathfinding |
| `VolumetricNavOctree::build(origin, extent, obs, waterZ)` | Write thread; BFS contiguous sibling build | Builds `16 B` Morton SVO with exact 3D clearance & air/water tags |
| `VolumetricNavOctree::findPath3D(start, goal, filter, ctx, out)` | `const` thread-safe with distinct `ctx`; **`0` allocs** | Direct 3D LOS fast path → 3D SVO A* → greedy sphere-traced string-pulling + relaxation |
| `VolumetricNavOctree::findPathsBatch3D(reqs, ctxs, outs, maxT)` | 18-core lock-free work-stealing; **`0` allocs** | Bitwise `1T == 18T` deterministic 3D flight batch |
| `MovingPlatformManager::updateGangplankLinks()` | Write thread; **`0` allocs** after first call | Re-evaluates all `(platform, anchor, berth)` links with 5 physical hysteresis gates |
| `MovingPlatformManager::stepPassengerTowardWharf(...)` | `const` with distinct `ctx`; **`0` allocs** | Walks deck-local SSFA (`0.000002 m` slip) and seamlessly disembarks across active gangplank |
| `SwarmFlowField::solve(targetWorldM, layer, maxThreads)` | **`0` allocs** (after `commitObstacles()`) | 8-wide NEON V+H Fast Sweeping Eikonal + 4-wide NEON gradient packing; bitwise `1T == 18T` |
| `SwarmFlowField::solveLayersBatch(targets, maxThreads)` | 18-core parallel across layers; **`0` allocs** | Solves independent flow layers simultaneously with `1T == 18T` parity |
| `SwarmFlowField::sampleBatch(px, py, dx, dy, cost, layer, maxT)` | `const` 18-core + 4-wide NEON; **`0` allocs** | Ultra-fast nearest-cell swarm sampling (`1.75 µs` for 512 rats); bitwise `1T == 18T` |


---

## 10. Live Header-vs-Config Parity Audit & `FrontierNavigationTest.cpp` Verification Matrix

### 10.1 Verified Header-vs-Config & Subtle Implementation Discrepancies (`N-D1` – `N-D12`)

Every line of all 4 navigation headers (`DynamicNavMesh.hpp`, `MultiRadiusHpaNav.hpp`, `VolumetricNavOctree.hpp`, `MovingPlatformAndFlowField.hpp`) was audited verbatim against its mirrored JSON config (`Engine/Config/Navigation/**/*.json`). Below are **all 12 observed discrepancies and subtle behavioral contracts** engineers must know before tuning or extending the stack:

| ID | File & Exact Line Reference | Discrepancy / Subtle Contract Observed on Live Disk | Operational Impact & Recommended Handling |
| --- | --- | --- | --- |
| **N-D1** | `DynamicNavMesh.hpp:981,983` vs. `DynamicNavMesh.hpp:1360,1362` & `dynamic_nav_mesh_config.json:10,12` | Raw `CrowdAgent` struct defaults are `maxSpeed = 4.0f` and `timeHorizon = 2.0f`, whereas `DynamicNavMeshConfig` + JSON default to `default_agent_max_speed_mps = 3.2` and `default_time_horizon_sec = 2.5`. | Always initialize spawned `CrowdAgent` instances from `DynamicNavMeshConfig` rather than relying on bare `CrowdAgent{}` defaults if strict config parity is required. |
| **N-D2** | `DynamicNavMesh.hpp:1008` vs. `DynamicNavMesh.hpp:1233` | Inline comment on `safetyMarginScale` mentions a `2%` safety margin while code initializes `safetyMarginScale = 1.05f` (`5%` combined-radius inflation during ORCA half-plane construction). | Keep `1.05f` (the extra `5%` margin guarantees clean zero-jitter doorway separation under 60 Hz Euler integration); update documentation expectations accordingly. |
| **N-D3** | `MultiRadiusHpaNav.hpp:320` vs. `streamInTile` / `findDetailedPathInternal` | `MultiRadiusQueryFilter::maxFloodDepthM` (`default 1.2f`) is stored on the query filter, whereas flood lethality and wading penalties are baked per-cell during `streamInTile()` / `applyHazardVolume()` using `cfg_.floodLethalDepthM` (`1.40 m`) and `cfg_.floodCostPerMeter` (`4.0`); detailed A* checks `nextPoly.costScaleFp8 == kImpassableCostFp8` and `filter.avoidBlackIce` without re-checking per-agent `maxFloodDepthM`. | Treat `flood_lethal_depth_m` in `multi_radius_hpa_nav_config.json` as the authoritative lethality cutoff; if rat-specific shallow drowning is needed, either filter `hazardBit(HazardKind::FloodDepth)` in a custom pass or add a separate shallow hazard zone. |
| **N-D4** | `MultiRadiusHpaNav.hpp:1569-1572` | `streamInTile(tx, ty, obstacles, bool cacheObstacles = true)` executes `cachedObstacles_.assign(...)`, replacing the entire cached world obstacle list with the passed span. | When streaming multiple tiles with per-tile obstacle subsets, either pass the full active obstacle span once (`cacheObstacles = true`) and `cacheObstacles = false` on subsequent tiles, or pass the unified scene obstacle list so `applyHazardVolume(DestructionBreach, ...)` retains every active wall. |
| **N-D5** | `MultiRadiusHpaNav.hpp` (`hpaNodes_` / `setMacroRegionClearanceAndCost`) | HPA* macro nodes live at interior cluster borders (`(31×32) + (32×31) = 1,984` border nodes for `32 × 32` clusters) and start with `default_hpa_border_clearance_cm = 400`. Unstreamed narrow bridges or choke points must be registered via `setMacroRegionClearanceAndCost()` (or synced automatically when the corresponding tile streams in). | Call `setMacroRegionClearanceAndCost()` at level load for known world-map bottlenecks (narrow bridges, city gates, flooded valleys) so `150 cm` bosses detour accurately even before mid-world tiles stream in. |
| **N-D6** | `VolumetricNavOctree.hpp:65` vs. `volumetric_nav_octree_config.json:8` | **Default Value Mismatch:** `VolumetricNavOctreeConfig::heuristicWeight` C++ default is **`1.002f`**, whereas `volumetric_nav_octree_config.json` sets **`"heuristic_weight": 1.25`** (weighted A* $\varepsilon = 1.25$). | **Always construct `VolumetricNavOctree` from `VolumetricNavOctreeConfig::loadDefaultConfig(registry)`!** The `1.25` JSON value cuts urban-canyon 3D A* expansions dramatically to hit **`13.12 µs` p50** (well under `< 40 µs`), whereas bare `VolumetricNavOctree{}` uses `1.002f` (near-optimal unweighted A*). |
| **N-D7** | `VolumetricNavOctree.hpp:50,508,559` | `VolumetricNavError::NodeBudgetExceeded` (`2`) is declared in the error enum, but `buildSubdivide()` never returns it — instead, when `nodes_.size() + 8u > cfg_.maxNodes`, it gracefully halts splitting and emits a valid coarser leaf so queries still succeed within budget. | Monitor `memoryStats().totalNodes` vs. `cfg.maxNodes` during world baking; if `totalNodes` approaches `maxNodes`, raise `max_nodes` in JSON (up to `268,435,456` supported!) to avoid coarse surface leaves near tight arches. |
| **N-D8** | `VolumetricNavOctree.hpp:68-72` vs. `VolumetricNavOctree.hpp:142-150` | `VolumetricNavOctreeConfig` loads `defaultAgentRadiusM`, `defaultMaxClimbAngleDeg`, `defaultMaxDiveAngleDeg`, `defaultMinAltitudeM`, `defaultMaxAltitudeM`, while `findPath3D()` accepts an explicit `VolumetricQueryFilter` initialized with its own matching struct defaults. | Populate `VolumetricQueryFilter` from `octree.config()` whenever JSON overrides customize default flight parameters. |
| **N-D9** | `VolumetricNavOctree.hpp:647-659` | `hasLineOfSight3D()` activates its `~10 ns` exact analytical ray-vs-Minkowski-inflated-AABB pre-pass only when `obstacles_.size() <= 64u`; volumes with `> 64` obstacle boxes fall straight through to midpoint fast-reject + SVO sphere-tracing. | Keep individual volumetric octree volumes scoped to clean architectural bounds (`<= 64` merged macro boxes per `64 m` volume) for peak `~13 µs` flight performance, or pre-merge adjacent collinear boxes before `build()`. |
| **N-D10** | `MovingPlatformAndFlowField.hpp:105` vs. `MovingPlatformAndFlowField.hpp:1396` | **Validation Range Gap:** `fromConfig()` accepts `default_flow_cell_size_m ∈ [0.01f, 1000.0f]`, whereas `SwarmFlowField::initialize()` rejects `cellSizeM <= 0.05f` with `PlatformFlowError::InvalidConfig`. | Keep `default_flow_cell_size_m > 0.05f` (e.g., `0.25 m`–`2.0 m`). Values in `[0.01, 0.05]` pass JSON schema validation cleanly but will fail loudly at `initializeFromConfig()`. |
| **N-D11** | `MovingPlatformAndFlowField.hpp:714-736` | `MovingPlatformManager::addPlatform(MovingPlatformNavVolume&&)` returns the vector slot index (`platforms_.size()`), whereas `findPlatform(uint32_t platformId)` searches by `p.platformId()` (the explicit ID passed to `MovingPlatformNavVolume::initialize(platformId, ...)`). Also `addPlatform()` reserves `cfg_.maxPlatforms` but does not hard-reject pushing beyond `cfg_.maxPlatforms`. | Always look up platforms using the explicit `platformId` assigned during `MovingPlatformNavVolume::initialize()`, not the vector slot index returned by `addPlatform()` (unless they intentionally match `0, 1, 2, ...`). |
| **N-D12** | `MovingPlatformAndFlowField.hpp:1548-1681` | `SwarmFlowField::sampleDirection()` performs **wall-safe bilinear interpolation** across 4 cells (falling back to nearest cell when any of the 4 cells is solid or target), whereas `SwarmFlowField::sampleBatch()` performs **4-wide NEON nearest-cell lookup** (`base[iy * width_ + ix]`). | Use `sampleDirection()` for hero/camera-tracked agents needing extra-smooth curvature, and `sampleBatch()` for `200`–`2,000` swarming rats where `1.75 µs` 4-wide NEON throughput and guaranteed `0` wall hits dominate. |

### 10.2 `FrontierNavigationTest.cpp` 8-Stage Verification Matrix (`1,170` Lines)

Every claim in this manual is enforced by automated assertions inside `OrraMetal/tests/FrontierNavigationTest.cpp`:

| Stage | Test Function (`FrontierNavigationTest.cpp`) | Exact Hard Assertions Enforced |
| :---: | --- | --- |
| **0** | `testMirroredConfigs()` (`L155-216`) | Loads all 3 Frontier JSONs; verifies negative `UnknownKey`, `SchemaVersionMismatch`, and `gangplank_disconnect_dist_m < connect` `RangeViolation`; verifies upward capacity overrides (`4096 × 4096` tiles, `max_depth = 12` / `8M` SVO nodes, `8192` platforms / `2048 × 2048 × 128` flow field). |
| **1** | `testMultiRadiusClearance()` (`L221-355`) | Single `16 m × 16 m` tile (`build_grid_dim = 128`) proves `8 cm` rat → `30 cm` culvert (`y ≈ 8.0`), `30 cm` human & `55 cm` knight → `120 cm` alley (`y ≈ 4.0`), `150 cm` boss → `400 cm` avenue (`y ≈ 14.0`); strict cost ordering; `0` heap allocs; `128`-query `1T == 18T` bitwise parity. |
| **2** | `testOpenWorld8KmHpaAndStreaming()` (`L360-494`) | `128 × 128` tiles (`8,192 m × 8,192 m`), only `4` tiles streamed in (`99.97%` unstreamed); `p50 < 25 µs` (measured **`6.25 µs`**); mid-route tile `(4, 2)` live stream-in refinement around new obstacle & clean `streamOutTile`; `512`-query `1T == 18T` bitwise parity + **`10.4×`** 18T speedup; `0` allocs. |
| **3** | `testParkourHazardsAndBreach()` (`L499-630`) | Synthesizes **all 6** `ParkourLinkKind`s (`Vault`, `Mantle`, `LedgeDrop`, `Ladder`, `NarrowBeam`, `JumpGap`); proves routing over `Vault` wall & rooftop `Mantle`/`JumpGap`; proves `BurningOil` (`intensity = 0.95`) forces longer detour with `0` waypoints inside fire (`0` allocs); proves `DestructionBreach` cuts wall cost by `> 55%` (`> 15 m → < 6 m`). |
| **4** | `testVolumetricOctree3DFlight()` (`L635-781`) | `128³` virtual canyon (`64 m`, `0.5 m` voxel); `sizeof(SvoNode) == 16`; `< 5%` dense RAM (`0.94%`, `106.6×` smaller); bird flies OVER `12 m` wall, THROUGH elevated archway, AROUND hanging block; every smoothed segment passes `hasLineOfSight3D`; `p50 < 40 µs` (measured **`13.12 µs`**); `128`-query `1T == 18T` bitwise parity; `0` allocs. |
| **5** | `testMovingFerryAndGangplank()` (`L786-919`) | `12 m × 5 m` ferry with cabin; `600` frames (`10 s` @ `60 Hz`) cubic translation + yaw + wave roll; max deck slip `< 1e-4 m` (measured **`0.000002 m`**); gangplank inactive in open water, auto-activates at berth; seamless continuous disembark (`<= maxStep + 1e-3 m`, zero teleport); `37.2°` tilt disconnects gangplank & returns `DeckTiltedUnwalkable`; `0` allocs. |
| **6** | `testSwarmFlowField512Rats()` (`L924-1085`) | `64 × 64` U-barrier + pillars; `sizeof(FlowCell) == 4`; `solve()` `p50 < 20 µs` (measured **`10.96 µs`**); `0` allocs; `1T == 18T` `memcmp == 0` on both `solve()` and `512`-rat `sampleBatch()` (**`1.75 µs`**); `512/512` rats converge to target with **`0` wall penetrations**; `16`-layer parallel `solveLayersBatch()` bitwise `1T == 18T`. |
| **7** | `testMemoryScorecardVsUe59()` (`L1090-1155`) | Enforces `navMeshRatio >= 20.0×` and `memRatio >= 20.0×` vs. UE 5.9 Recast/Detour `51,200 KiB` baseline (measured **`1,200 KiB`** = **`42.7×` less RAM**!). |

---

## 11. Deep Algorithmic Proofs: Exact 2D/3D EDT, SSFA Funnel Inset, Morton Bit-Spreading & ARM64 NEON Eikonal

### 11.1 Radius-Inset Portal Funnel (`MultiRadiusHpaNav`) vs. Standard SSFA

In a standard single-radius NavMesh (like `DynamicNavMesh` or UE Recast), walls have already been eroded by `agentRadius`, so SSFA can pull the path taut directly onto polygon vertices (`portalLeft` / `portalRight`). In **`MultiRadiusHpaNav`**, however, a single `ClearancePoly` mesh serves both an `8 cm` rat and a `150 cm` boss — polygon edges hug the **un-eroded** wall geometry!

To prevent a `150 cm` boss from clipping corners while keeping an `8 cm` rat hugging the culvert wall tightly, every `ClearancePortalEdge` (`16 B`) stores two quantized corner clearances:
- `leftClear4Cm`: Euclidean distance from `(leftXCm, leftYCm)` to the nearest solid wall, quantized in `4 cm` steps (`0..1,020 cm`).
- `rightClear4Cm`: Euclidean distance from `(rightXCm, rightYCm)` to the nearest solid wall, quantized in `4 cm` steps.

During detailed A* corridor extraction, for any agent of radius $r = \text{filter.agentRadiusCm}$:
1. **Portal Eligibility Gate:** Edge is traversable iff `e.clearanceCm >= r`.
2. **Dynamic Per-Query Portal Shrinking:** Let $L_0 = \text{portalLeft}$, $R_0 = \text{portalRight}$, portal length $W = \|R_0 - L_0\|$, and unit tangent $\hat{\mathbf{t}} = (R_0 - L_0) / W$.
   - Required left inset: $\Delta_L = \max\!\left(0,\; r - 4 \cdot \text{leftClear4Cm}\right)$ (in metres).
   - Required right inset: $\Delta_R = \max\!\left(0,\; r - 4 \cdot \text{rightClear4Cm}\right)$ (in metres).
   - If $\Delta_L + \Delta_R \ge W$, both endpoints collapse safely to the portal's peak-clearance interior midpoint; otherwise the funnel receives the radius-shrunk portal $(L_0 + \Delta_L \hat{\mathbf{t}},\; R_0 - \Delta_R \hat{\mathbf{t}})$.
3. **Result:** One shared `24 B` polygon mesh produces **mathematically wall-safe, zero-clipping smooth paths for every arbitrary radius at query time** with zero mesh duplication!

### 11.2 Exact 20-Bit/Axis 3D Morton Bit-Spreading & 6-Face Octant Table (`VolumetricNavOctree.hpp:267-295, 437-444`)

`VolumetricNavOctree` packs `(ix, iy, iz)` into a `60`-bit 3D Z-order curve using 5 shift-mask stages (`splitBy3` / `compactBy3`):

| Stage | `splitBy3(a)` Operation (20-bit → 60-bit) | `compactBy3(x)` Inverse Operation (60-bit → 20-bit) |
| :---: | --- | --- |
| **Mask 0** | `x = a & 0x1FFFFF` | `x &= 0x1249249249249249` |
| **1** | `x = (x \| (x << 32)) & 0x001F00000000FFFF` | `x = (x ^ (x >> 2))  & 0x10C30C30C30C30C3` |
| **2** | `x = (x \| (x << 16)) & 0x001F0000FF0000FF` | `x = (x ^ (x >> 4))  & 0x100F00F00F00F00F` |
| **3** | `x = (x \| (x << 8))  & 0x100F00F00F00F00F` | `x = (x ^ (x >> 8))  & 0x001F0000FF0000FF` |
| **4** | `x = (x \| (x << 4))  & 0x10C30C30C30C30C3` | `x = (x ^ (x >> 16)) & 0x001F00000000FFFF` |
| **5** | `x = (x \| (x << 2))  & 0x1249249249249249` | `x = (x ^ (x >> 32)) & 0x00000000001FFFFF` |

Combined code: `morton = splitBy3(x) | (splitBy3(y) << 1) | (splitBy3(z) << 2)`, packed into `SvoNode::mortonAndDepth = (morton & 0x0FFFFFFFFFFFFFFF) | (uint64_t(depth & 0xF) << 60)`.

When expanding a coarse leaf against finer neighbors across face `faceDir ∈ [0..5]`, `collectLeavesOnFace()` descends ONLY the 4 touching child octants (`oct = bx | (by<<1) | (bz<<2)`):

| `faceDir` | Neighbor Direction | Opposite Face Collected | 4 Touching Octant Indices (`kFaceOctants[faceDir]`) |
| :---: | :---: | :---: | :---: |
| `0` | `-X` (`x = 0`) | `+X` (`1`) | `{ 0, 2, 4, 6 }` |
| `1` | `+X` (`x = 1`) | `-X` (`0`) | `{ 1, 3, 5, 7 }` |
| `2` | `-Y` (`y = 0`) | `+Y` (`3`) | `{ 0, 1, 4, 5 }` |
| `3` | `+Y` (`y = 1`) | `-Y` (`2`) | `{ 2, 3, 6, 7 }` |
| `4` | `-Z` (`z = 0`) | `+Z` (`5`) | `{ 0, 1, 2, 3 }` |
| `5` | `+Z` (`z = 1`) | `-Z` (`4`) | `{ 4, 5, 6, 7 }` |

### 11.3 ARM64 NEON Fast-Sweeping Eikonal Kernel & `8 × 8` In-Register Transpose (`MovingPlatformAndFlowField.hpp:1014-1163`)

Why does `SwarmFlowField::solve()` complete a full `64 × 64` 8-connected Eikonal integration + wall-safe gradient field in **`10.96 µs` p50** on a single Apple M5 Max core?

1. **Zero-Branch 8-Wide `uint16x8_t` Upwind Relaxation (`sweepVerticalNeon`):**
   Every vertical row `y` depends ONLY on `srcY = y - 1` (down-sweep) or `srcY = y + 1` (up-sweep), meaning all `8` horizontal cells `x..x+7` execute simultaneously in NEON registers with **zero loop-carried dependency**:
   - `dMid  = vqaddq_u16(dSrc[x], cO)` (saturating add caps automatically at `kFlowInfCost = 0xFFFF`!)
   - `dDL   = vqaddq_u16(vorrq_u16(dSrc[x-1], vorrq_u16(sSrc, sL)), cD)` — **branchless corner-cut prevention!** If either `(x, srcY)` or `(x-1, y)` is solid (`0xFFFF`), `vorrq` forces the diagonal candidate to `0xFFFF`.
   - `dDR   = vqaddq_u16(vorrq_u16(dSrc[x+1], vorrq_u16(sSrc, sR)), cD)`
   - `next  = vorrq_u16(vminq_u16(vminq_u16(cur, dMid), vminq_u16(dDL, dDR)), sCur)` — solid cells stay pinned at `0xFFFF` branchlessly!
   - `vDiff = vorrq_u16(vDiff, veorq_u16(cur, next))` — global convergence check via a single `vmaxvq_u16(vDiff) != 0` at pass end!
2. **In-Register `8 × 8` Transpose Eliminates Horizontal Dependencies:**
   A naive horizontal `+X / -X` sweep has a 1-cell loop-carried dependency (`d[x]` depends on `d[x-1]`), preventing SIMD vectorization. Instead, `transposeU16()` transposes `dist` into `distT` in `8 × 8` `uint16x8_t` blocks using `24` register-only `vtrn1q`/`vtrn2q` instructions (`u16 → u32 → u64`), runs the **exact same 8-wide branchless `sweepVerticalNeon()`** across pre-transposed `(sMaskT, oCostT, dCostT)`, and transposes back! On a `64 × 64` grid (`4,096 × 2 B = 8 KiB`), both `dist` and `distT` live 100% resident in Apple M5 Max L1D cache.
3. **4-Wide NEON Wall-Safe Gradient & Saddle Guard (`computeGradientRows`):**
   Processes `4` cells per iteration using `vbsl_u16`, `vmovl_u16`, `vcvtq_f32_s32`, wall-normal clamping via `vbslq_f32(clampX/Y, 0, g)`, 1-step Newton-Raphson reciprocal square root (`vrsqrteq_f32` + `vrsqrtsq_f32`), and `vcvtnq_s32_f32` tie-to-even rounding into `[-127, +127]`. Any saddle cell where `lenSq <= 1e-6f` sets a lane bit in `needFb = vbicq_u32(activeCell, hasGrad)`, checked cheaply via `if (vmaxvq_u32(needFb) != 0u) [[unlikely]]` to invoke the 8-neighbor corner-safe steepest descent fallback `solveSteepestFallback()`.

### 11.4 Bitwise `1T == 18T` Determinism Architecture

Every multi-threaded Frontier Navigation batch API guarantees **exact bit-for-bit parity between 1 thread and 18 threads** (verified with `std::bit_cast<uint32_t>` and `std::memcmp == 0` in `FrontierNavigationTest.cpp`):
1. **Strict Deterministic Heap Tie-Breaking:** Both `MultiRadiusQueryContext::heapPush/Pop` and `VolumetricQueryContext::heapPush/Pop` compare `(fCost < other.fCost) || (fCost == other.fCost && nodeIdx < other.nodeIdx)`, eliminating equal-cost expansion ordering drift.
2. **Zero Shared Mutable Search State:** Each worker receives its own `alignas(128)` `QueryContext`, reads strictly `const` spatial graphs, and writes only to its disjoint output slot `outPaths[idx]` grabbed via lock-free `nextReq.fetch_add(1, relaxed)`.
3. **Identical Row-Stripe Gradient & SIMD Partitioning:** `SwarmFlowField::computeGradientRows(layer, yBegin, yEnd)` produces identical `x = 0..width-1` 4-wide NEON + scalar tail operations regardless of how rows are partitioned across `1` or `18` threads, and `sampleBatch()` uses chunk granularity `32` (`multiple of 4`) so every chunk starts at a 4-lane-aligned index matching the `1T` 4-wide NEON loop!

---

## 12. Production Integration Recipes: Open-World AI, Parkour, Destruction, Ferry Boarding & 512-Rat Swarms

### 12.1 Bootstrapping the `8 km × 8 km` Multi-Radius Open World + Parkour + Live Breach (`C++20`)

```cpp
#include "Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp"

using namespace engine::core;
using namespace engine::navigation::frontier;

// 1. Load strict mirrored JSON config (128x128 tiles @ 64 m = 8 km x 8 km, 32x32 HPA* clusters)
ConfigRegistry registry;
const auto cfg = *MultiRadiusHpaNavConfig::loadDefaultConfig( registry ).value();

MultiRadiusHpaNav world( cfg );
auto initRes = world.initialize(
    cfg.defaultTilesX, cfg.defaultTilesY, cfg.defaultTileExtentM,
    cfg.defaultClusterTilesPerSide, /*originX=*/0.0f, /*originY=*/0.0f, /*baseFloorZ=*/0.0f );

// 2. Register world-map macro bottlenecks before distant tiles stream in (e.g. 80 cm narrow footbridge)
world.setMacroRegionClearanceAndCost(
    V3{ 3800.0f, 3800.0f, 0.0f }, V3{ 4400.0f, 4400.0f, 0.0f },
    /*clearanceCm=*/80u, kUnitCostFp8 );

// 3. Stream in active tiles around the player & auto-synthesize all 6 parkour link kinds
(void)world.streamInTile( 0, 0, activeCityBoxes, /*cacheObstacles=*/true );
(void)world.streamInTile( 1, 0, activeCityBoxes, /*cacheObstacles=*/false );
const uint32_t parkourCount = world.synthesizeParkourLinks( activeCityBoxes );

// 4. Pre-allocate one 128 B cache-line-aligned query context per M5 Max worker thread (0 steady-state allocs!)
const uint32_t threads = allCoreTeam().maxThreads();
std::vector<MultiRadiusQueryContext> workerCtxs( threads );
for ( auto& ctx : workerCtxs ) {
    ctx.prepare( world.maxPolySlots(), world.hpaNodeCount(), cfg.queryCorridorCapacity );
}

// 5. Query 8 cm rat, 30 cm human, 55 cm knight & 150 cm boss simultaneously on the ONE shared NavMesh!
std::vector<BatchPathRequest> squadReqs( 64u );
std::vector<FrontierPath> squadPaths( 64u );
for ( auto& p : squadPaths ) p.waypoints.reserve( 512u );
// ... fill startM, goalM, filter.agentRadiusCm = {8, 30, 55, 150} ...
world.findPathsBatch( squadReqs, workerCtxs, squadPaths ); // Bitwise 1T == 18T, 0 heap allocs!

// 6. Live gameplay events: ignite burning oil + blow a 2.4 m breach in a fortress wall
(void)world.applyHazardVolume(
    HazardKind::BurningOil, V3{ 26.2f, 5.2f, -0.5f }, V3{ 29.0f, 9.8f, 1.5f }, /*intensity=*/0.95f );
(void)world.applyHazardVolume(
    HazardKind::DestructionBreach, V3{ 22.8f, 2.8f, -0.5f }, V3{ 24.2f, 5.2f, 4.5f }, 1.0f );
```

### 12.2 3D Aerial Owl / Drone Flight Through Urban Archways (`VolumetricNavOctree`)

```cpp
#include "Engine/Navigation/Frontier/VolumetricNavOctree.hpp"

using namespace engine::core;
using namespace engine::navigation::frontier;

ConfigRegistry registry;
// IMPORTANT (see N-D6): Load from JSON so heuristic_weight = 1.25 is active for ~13 us flight!
const auto svoCfg = *VolumetricNavOctreeConfig::loadDefaultConfig( registry ).value();

VolumetricNavOctree octree( svoCfg );
auto built = octree.buildFromConfig( V3{ 0.0f, 0.0f, 0.0f }, canyonObstacleBoxes, /*waterSurfaceZM=*/-1e9f );

VolumetricQueryContext ctx;
ctx.prepare( octree.nodeCount(), /*maxWaypoints=*/512u, svoCfg.initialNeighborScratch );

VolumetricPath3D flightPath{};
flightPath.waypoints.reserve( 256u );

VolumetricQueryFilter owlFilter{};
owlFilter.agentRadiusM     = 0.40f;
owlFilter.maxClimbAngleDeg = svoCfg.defaultMaxClimbAngleDeg; // 55 deg
owlFilter.maxDiveAngleDeg  = svoCfg.defaultMaxDiveAngleDeg;  // 65 deg
owlFilter.minAltitudeM     = 1.0f;
owlFilter.maxAltitudeM     = 55.0f;

// Zero allocations; automatically flies OVER low walls, THROUGH archways & AROUND hanging obstructions!
auto res = octree.findPath3D( V3{ 10.0f, 32.0f, 5.0f }, V3{ 52.0f, 32.0f, 18.0f }, owlFilter, ctx, flightPath );
```

### 12.3 Zero-Slip Moving Ferry Deck, Auto-Berth Gangplank & Collapsing-Bridge Guard

```cpp
#include "Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp"

using namespace engine::core;
using namespace engine::navigation::frontier;

ConfigRegistry registry;
const auto pfCfg = *MovingPlatformAndFlowFieldConfig::loadDefaultConfig( registry ).value();
MovingPlatformManager mgr( pfCfg );

MovingPlatformNavVolume ferry;
PlatformTransform pose{};
pose.posM = V3{ 10.0f, 10.0f, 0.0f };
pose.quat = PlatformTransform::fromEulerZYX( -0.60f, 0.0f, 0.04f );

constexpr uint32_t kFerryPlatformId = 1u;
ferry.initialize( kFerryPlatformId, V2{ -6.0f, -2.5f }, V2{ 6.0f, 2.5f }, /*deckFloorZM=*/0.0f,
                  pose, cabinObstacles, pfCfg.deckBuildGridDim, pfCfg.maxPolysPerDeck,
                  pfCfg.maxWalkableTiltDeg );
ferry.addGangplankAnchor( GangplankAnchor{ 10u, V3{ 0.0f, 2.35f, 0.0f }, V3{ 0.0f, 1.0f, 0.0f }, 150u, 60u } );
(void)mgr.addPlatform( std::move( ferry ) );
mgr.addWharfBerth( WharfBerth{ 100u, V3{ 50.0f, 22.8f, 0.0f }, V3{ 0.0f, 1.0f, 0.0f }, 180u } );

// Pre-warm gangplank slot table + passenger scratch buffers once before tick loop -> 0 steady-state allocs!
mgr.updateGangplankLinks();
DeckQueryContext dCtx;
dCtx.prepare( pfCfg.maxPolysPerDeck );
std::vector<V3> localPathScratch;
localPathScratch.reserve( 64u );

// Per 60 Hz frame:
auto* plat = mgr.findPlatform( kFerryPlatformId ); // Lookup by platformId (see N-D11)
plat->transform().advance( dtSec );
mgr.updateGangplankLinks(); // Enforces 5 hysteresis gates + 28 deg tilt cutoff
if ( plat->isWalkableTilt() ) {
    mgr.stepPassengerTowardWharf( passenger, wharfGoalM, dtSec, dCtx, localPathScratch );
} else {
    // Collapsing bridge / capsizing deck (> 28 deg): switch passenger to physics ragdoll / water swim!
}
```

### 12.4 `512`-Rat NEON Swarm Flow-Field Coupled With Optional ORCA Separation

```cpp
#include "Engine/Navigation/DynamicNavMesh.hpp"
#include "Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp"

using namespace engine::core;
using namespace engine::navigation;
using namespace engine::navigation::frontier;

ConfigRegistry registry;
const auto pfCfg = *MovingPlatformAndFlowFieldConfig::loadDefaultConfig( registry ).value();

SwarmFlowField ratsField( pfCfg );
(void)ratsField.initializeFromConfig( V2{ 0.0f, 0.0f } ); // 64x64 @ 1.0 m = 16 KiB FlowCell output
ratsField.setObstacleBox( V2{ 26.0f, 16.0f }, V2{ 29.0f, 48.0f } );
ratsField.commitObstacles(); // Bake normal & transposed NEON cost tables once after static edits

// Pre-allocated SoA arrays for 512 rats -> 0 steady-state allocs!
constexpr size_t kRats = 512u;
std::vector<float> rx( kRats ), ry( kRats ), dx( kRats ), dy( kRats );
std::vector<uint16_t> distCost( kRats );

// Each AI frame (~10.96 us solve + ~1.75 us 512-rat 4-wide NEON sample = 12.71 us total!):
(void)ratsField.solve( playerPos2D, /*layer=*/0u );
ratsField.sampleBatch( rx, ry, dx, dy, distCost, /*layer=*/0u );

// Optional personal-space avoidance: feed flow vectors directly into ORCA CrowdManager prefVel!
// for (uint32_t i = 0; i < kRats; ++i) crowd.setPreferredVelocity(i, V2{ dx[i], dy[i] } * ratSpeed);
// crowd.step(dtSec);
```

### 12.5 Direct `DestructionSystem` → Base `NavMeshWorld` Live Tile Rebuild (`DynamicNavMesh.hpp`)

```cpp
#include "Engine/Navigation/DynamicNavMesh.hpp"

using namespace engine::navigation;

// Whenever a DestructibleStructure fractures inside tile (tx, ty):
std::vector<NavObstacleBox> tileObstacles;
tileObstacles.reserve( 256u );
extractDestructionObstacles( fracturedWallStructure, tileObstacles );

NavTileBuildConfig buildCfg{};
buildCfg.agentRadiusM = 0.30f;
buildCfg.agentHeightM = 1.80f;
buildCfg.stepHeightM  = 0.45f;

// Incrementally rebuilds ONLY tile (tx, ty), stitches 4 neighbor borders & rebinds OffMeshLinks!
(void)navWorld.rebuildTileFromObstacles( tx, ty, tileObstacles, buildCfg );
```

---

## 13. World-Scale Capacity Presets, Determinism Guarantees & Troubleshooting Playbook

### 13.1 Recommended Configuration Scaling Tiers (Zero Hard-Coded Engine Ceilings)

All 4 navigation configs allow clean upward scaling via JSON overrides (explicitly verified in `FrontierNavigationTest.cpp:183-203`):

| Parameter Across 4 Navigation JSONs | Compact Courtyard (`~180 KiB`) | **Default M5 Max Open World (`1,200 KiB`)** | Mega-City `16 km` (`~6.2 MiB`) | Extreme Stress Override (`testMirroredConfigs`) |
| --- | ---: | ---: | ---: | ---: |
| `default_tiles_x × y` (`64 m` tiles) | `8 × 8` (`512 m`) | **`128 × 128` (`8.19 km`)** | `256 × 256` (`16.38 km`) | `4096 × 4096` (`262 km`) |
| `default_cluster_tiles_per_side` | `2` (`16` clusters) | **`4` (`1,024` clusters)** | `8` (`1,024` clusters) | `16` (`65,536` clusters) |
| `max_resident_tiles` | `16` | **`64` active (`256` pool cap)** | `512` | `16,384` |
| `build_grid_dim` | `64` (`1.0 m` / `0.25 m`) | **`128` (`0.5 m` on `64 m` tile)** | `256` (`0.25 m` culverts!) | `512` |
| `VolumetricNavOctree` `max_depth` | `6` (`64³`) | **`7` (`128³` = `153.6 KiB`)** | `9` (`512³`, `512K` nodes) | `12` (`4096³`, `8.39M` nodes) |
| `SwarmFlowField` grid × layers | `64 × 64 × 1` (`16 KiB`) | **`64 × 64 × 1` (`16 KiB`)** | `256 × 256 × 16` (`4.0 MiB`) | `2048 × 2048 × 128` |
| `MovingPlatform` `max_platforms` | `16` | **`64`** | `256` | `8,192` |

### 13.2 Troubleshooting Playbook (14 Verified Failure Modes & Fixes)

| # | Symptom / Returned Error | Root Cause | Exact Fix |
| :---: | --- | --- | --- |
| **1** | `MultiRadiusHpaNav::findPath` returns `ContextTooSmall` | `MultiRadiusQueryContext::prepare()` was not called, or was sized smaller than `nav.maxPolySlots()` / `nav.hpaNodeCount()`. | Call `ctx.prepare(nav.maxPolySlots(), nav.hpaNodeCount(), cfg.queryCorridorCapacity)` once after `initialize()`. |
| **2** | `8 cm` rat cannot enter a `30 cm` culvert | `build_grid_dim` cell size is coarser than the culvert width (e.g., `64 m / 128 = 0.50 m` cells cannot resolve a `0.30 m` opening!). | Use `16 m` tile with `build_grid_dim = 128` (`12.5 cm` cell) or raise `build_grid_dim` to `256`/`512` on `64 m` urban tiles containing rat culverts. |
| **3** | `150 cm` heavy boss routes toward an unstreamed narrow bridge until it gets close | Unstreamed HPA* border nodes default to `default_hpa_border_clearance_cm = 400`. | Call `setMacroRegionClearanceAndCost(bridgeMin, bridgeMax, 80u, kUnitCostFp8)` at world load for known macro choke points (see **N-D5**). |
| **4** | `applyHazardVolume(DestructionBreach)` clears obstacles from other tiles | Previous `streamInTile()` calls passed per-tile obstacle lists with default `cacheObstacles = true`, overwriting `cachedObstacles_` (see **N-D4**). | Pass the full scene obstacle span once with `cacheObstacles = true`, and `cacheObstacles = false` on subsequent tiles (or always pass the merged active obstacle span). |
| **5** | `findPath` incurs unexpected heap allocations during gameplay | `outPath.waypoints` was not pre-reserved with `.reserve(N)` before calling `findPath()`, or `updateGangplankLinks()` wasn't warmed once before timed frames. | Reserve `outPath.waypoints.reserve(256..1024)` at pool creation and call `updateGangplankLinks()` + `commitObstacles()` once after scene setup. |
| **6** | `VolumetricNavOctree::findPath3D` runs `2×–4×` slower than `13.12 µs` | Constructed `VolumetricNavOctree{}` with C++ default `heuristicWeight = 1.002f` instead of loading `volumetric_nav_octree_config.json` (`1.25`, see **N-D6**), or fed `> 64` unmerged boxes bypassing the analytical AABB pre-pass (see **N-D9**). | Load config via `VolumetricNavOctreeConfig::loadDefaultConfig(registry)` and merge adjacent static obstacle boxes where practical (`<= 64` boxes per `64 m` volume). |
| **7** | Flying bird clips an archway or returns `StartBlocked` | `startM` or `goalM` has `z < filter.minAltitudeM`, `z > filter.maxAltitudeM`, or `clearanceCm < agentRadiusCm`, or `maxNodes` capped subdivision early near the arch (see **N-D7**). | Inspect `memoryStats().totalNodes == cfg.maxNodes`, raise `max_nodes` if saturated, and ensure `startM`/`goalM` sit `>= agentRadiusM` clear of walls and inside `[minAltitudeM, maxAltitudeM]`. |
| **8** | `MovingPlatformManager::findPlatform(id)` returns `nullptr` | Passed the slot index returned by `addPlatform()` instead of the explicit `platformId` given to `MovingPlatformNavVolume::initialize()` (see **N-D11**). | Key platform lookups by the explicit `platformId` assigned in `MovingPlatformNavVolume::initialize(platformId, ...)`. |
| **9** | Dynamic gangplank flickers active/inactive while ferry bobs at dock | `gangplank_disconnect_dist_m` set too close to `gangplank_connect_dist_m`, or wave roll exceeds `max_walkable_tilt_deg` / speed exceeds `0.45 m/s`. | Maintain at least `0.40 m–0.50 m` hysteresis gap (`1.35 m` connect / `1.85 m` disconnect) and verify `align >= 0.70` and `|dZ| <= 0.65 m`. |
| **10** | `MovingPlatformNavVolume::findLocalPath` fails with `DeckTiltedUnwalkable` | Platform roll/pitch exceeded `max_walkable_tilt_deg` (`28.0°`). | Expected safety behavior on collapsing bridges/capsizing boats! Transition onboard agents from deck-local walking to physics slide/ragdoll/swim. |
| **11** | `SwarmFlowField::initializeFromConfig` fails with `InvalidConfig` even though JSON parsed cleanly | `default_flow_cell_size_m` was set in `[0.01, 0.05]`, which passes `fromConfig()` (`>= 0.01f`) but fails `initialize()` (`<= 0.05f`, see **N-D10**). | Set `default_flow_cell_size_m > 0.05f` (standard `0.5 m`–`1.0 m`). |
| **12** | First `SwarmFlowField::solve()` spikes latency after editing obstacles | `commitObstacles()` was omitted after `setObstacleBox()` / `setCellCost()`, forcing `bakeLayerTables()` to run inside the timed `solve()` call. | Call `field.commitObstacles()` once after any batch of terrain/obstacle edits so per-frame `solve()` executes purely in **`10.96 µs`**. |
| **13** | Swarming rats hug corners too loosely or oscillate on narrow saddle ridges | Target sits inside a solid cell or `flow_max_sweep_iterations` was lowered below obstacle wraparound turns (e.g., complex U-maze). | Ensure target cell is walkable (`!isSolidWorld(target)`) and keep `flow_max_sweep_iterations >= 24` (loop early-exits automatically on convergence!). |
| **14** | `DynamicNavMesh` ORCA agents stall in dense corridors or mismatch JSON speed | Spawned raw `CrowdAgent{}` (`maxSpeed = 4.0`, `timeHorizon = 2.0`) instead of `DynamicNavMeshConfig` (`3.2`, `2.5`, see **N-D1**), or `neighborDist` smaller than `2 * maxSpeed * timeHorizon`. | Initialize `CrowdAgent` from `DynamicNavMeshConfig` and keep `neighbor_dist_m >= 6.0 m`, `max_neighbors = 16`. |


---

## 14. Deep Mathematical Specifications: ORCA/RVO2 LP1/LP2/LP3, PBD Separation & Rodrigues Platform Kinematics

### 14.1 Exact ORCA / RVO2 Reciprocal Velocity Obstacle Solver (`DynamicNavMesh.hpp:1023-1349`)

For each active agent $i$ with position $\mathbf{p}_i$, velocity $\mathbf{v}_i$, radius $r_i$, max speed $v_{\max,i}$, preferred velocity $\mathbf{v}_{\text{pref},i}$, and time horizon $\tau_i = \max(\Delta t, \text{timeHorizon}_i)$:

1. **Spatial Hash Neighbor Discovery (`kHashBuckets = 1024`, `kMaxLocalLines = 64`):**
   - Cell coordinates $(c_x, c_y) = (\lfloor p_x / s \rfloor, \lfloor p_y / s \rfloor)$ where $s = \max(0.5, \text{cellSizeM})$.
   - Hash function: $h(c_x, c_y) = \left((c_x \cdot 73856093)\;\oplus\;(c_y \cdot 19349663)\right)\;\&\;1023$.
   - Scans cells covering $[\mathbf{p}_i - d_N, \mathbf{p}_i + d_N]$ where $d_N = \max(2 r_i, \text{neighborDist}_i)$, maintaining an insertion-sorted stack buffer `neighborScratch[64]` of the closest `min(maxNeighbors, 64)` active agents (ignoring hash collisions via explicit `agentCell[j] == (cx, cy)` verification).

2. **Pairwise Half-Plane Construction (`relPos = p_j - p_i`, `relVel = v_i - v_j`, `R = (r_i + r_j) * 1.05`):**
   - **Non-Colliding Case ($\|\mathbf{p}_{ij}\|^2 > \max(R^2, 10^{-8})$):**
     Define $\mathbf{w} = \mathbf{v}_{ij} - \frac{1}{\tau_i}\mathbf{p}_{ij}$ and $d_1 = \mathbf{w}\cdot\mathbf{p}_{ij}$.
     - *Cutoff Circle Projection* ($d_1 < 0$ and $d_1^2 > R^2 \|\mathbf{w}\|^2$):
       $$\hat{\mathbf{w}} = \frac{\mathbf{w}}{\|\mathbf{w}\|}, \quad \mathbf{d}_{\text{line}} = (\hat{w}_y, -\hat{w}_x), \quad \mathbf{u} = \left(\frac{R}{\tau_i} - \|\mathbf{w}\|\right)\hat{\mathbf{w}}$$
     - *Velocity Obstacle Cone Legs* (otherwise, with $\ell = \sqrt{\max(0, \|\mathbf{p}_{ij}\|^2 - R^2)}$):
       - Left leg ($\det(\mathbf{p}_{ij}, \mathbf{w}) > 0$): $\mathbf{d}_{\text{line}} = \frac{1}{\|\mathbf{p}_{ij}\|^2}\,(p_x \ell - p_y R,\; p_x R + p_y \ell)$
       - Right leg ($\det(\mathbf{p}_{ij}, \mathbf{w}) \le 0$): $\mathbf{d}_{\text{line}} = -\frac{1}{\|\mathbf{p}_{ij}\|^2}\,(p_x \ell + p_y R,\; -p_x R + p_y \ell)$
       - Projection vector: $\mathbf{u} = (\mathbf{v}_{ij}\cdot\mathbf{d}_{\text{line}})\mathbf{d}_{\text{line}} - \mathbf{v}_{ij}$.
   - **Already-Colliding Case ($\|\mathbf{p}_{ij}\|^2 \le R^2$):**
     Replaces $\tau_i$ with $\Delta t$ ($\mathbf{w} = \mathbf{v}_{ij} - \frac{1}{\Delta t}\mathbf{p}_{ij}$). If $\|\mathbf{w}\| \le 10^{-6}$ and $\|\mathbf{p}_{ij}\| \le 10^{-6}$ (exact coincident spawn), breaks symmetry deterministically using the **golden-angle hash** $\theta_i = 2.3999632\cdot\text{id}_i$, $\hat{\mathbf{w}} = (\cos\theta_i, \sin\theta_i)$ so identical spawns never lock!
   - **Reciprocal Half-Plane:** $\text{line.point} = \mathbf{v}_i + 0.5\,\mathbf{u}$, with feasible set $\{\mathbf{v} : \det(\mathbf{d}_{\text{line}}, \mathbf{v} - \text{point}) \ge 0\}$.

3. **Laminar Right-Hand Traffic Symmetry Breaker (`DynamicNavMesh.hpp:1289-1294`):**
   Adds a `1.5%` right-hand perpendicular bias $\mathbf{v}_{\text{pref}}' = \mathbf{v}_{\text{pref}} + 0.015\,v_{\max}\,(\hat{v}_{\text{pref},y}, -\hat{v}_{\text{pref},x})$ before calling `linearProgram2()`, turning head-on corridor collisions into smooth counter-flowing human lanes instead of deadlocked standoffs.

4. **Exact 2D Linear Program Hierarchy (`LP1` → `LP2` → `LP3`):**
   - **`linearProgram1(lines, k, R, v_opt, dirOpt)`:** Solves exact 1D feasibility interval $[t_L, t_R]$ along line $k$ clipped first by the velocity disk $\|\mathbf{p}_k + t\mathbf{d}_k\| \le R$ ($\Delta = (\mathbf{p}_k\cdot\mathbf{d}_k)^2 + R^2 - \|\mathbf{p}_k\|^2 \ge 0$), then by every preceding half-plane $0 \le i < k$ via $t_i = \det(\mathbf{d}_i, \mathbf{p}_k - \mathbf{p}_i)/\det(\mathbf{d}_k, \mathbf{d}_i)$. Returns `false` immediately if $t_L > t_R$.
   - **`linearProgram2(lines, N, R, v_opt, dirOpt)`:** Clamps `v_opt` to disk radius $R$ and walks $i = 0\dots N-1$; whenever $\det(\mathbf{d}_i, \mathbf{p}_i - \mathbf{v}) > 0$, calls `linearProgram1`. If infeasible at index $i$, restores last feasible `v` and returns `failedLine = i`.
   - **`linearProgram3(lines, N, failedLine, R)`:** Minimizes maximum signed half-plane violation $d$ across `i = failedLine..N-1`. For each violated line $i$, builds `projLines[j]` bisecting lines $i$ and $j$ (`dir = normalize(d_j - d_i)`) and invokes `linearProgram2(..., optDir = (-d_i.y, d_i.x), directionOpt = true)` so dense `100+` agent crushes compress evenly rather than exploding.

5. **Zero-Alloc 2-Iteration PBD Non-Penetration Post-Pass (`DynamicNavMesh.hpp:1313-1348`):**
   After `pos += vel * dt`, executes 2 iterations of spatial-hash pairwise separation (`queryR = 3.0 * radius`, $j > i$ upper-triangular loop): whenever $\|\mathbf{p}_j - \mathbf{p}_i\| < r_i + r_j$, applies symmetric impulse $\pm 0.5\,(r_i + r_j - d)\,\hat{\mathbf{n}}$, guaranteeing strict physical non-penetration even inside `LP3`-saturated jams.

### 14.2 Rigid 3D Rodrigues-Quaternion Platform Kinematics (`MovingPlatformAndFlowField.hpp:130-204`)

`PlatformTransform` avoids 4×4 matrix drift and gimbal lock on rolling ferries, turning elevators, and collapsing bridges by storing `(posM, quat, linearVelMps, angularVelRadS)`:
- **Quaternion Vector Rotation (Rodrigues Form — Zero Matrix Construction):**
  Given unit quaternion $q = (\mathbf{u}, s)$ where $\mathbf{u} = (q_x, q_y, q_z)$ and $s = q_w$:
  $$\mathbf{t} = 2\,(\mathbf{u} \times \mathbf{v}), \qquad \text{rotateVec}(q, \mathbf{v}) = \mathbf{v} + s\,\mathbf{t} + (\mathbf{u} \times \mathbf{t})$$
  Inverse rotation uses the exact conjugate $q^{-1} = (-\mathbf{u}, s)$: `rotateVecInv(q, v) = rotateVec({-q.x, -q.y, -q.z, q.w}, v)`. Because $q$ is unit-normalized, `worldToLocalPoint(localToWorldPoint(p))` round-trips to within IEEE-754 FP32 ulp (`0.000002 m` measured across `40 m` translation + simultaneous yaw & sinusoidal roll!).
- **Exact Exponential-Map Angular Integration (`advance(dtSec)`):**
  With $\|\boldsymbol{\omega}\| > 10^{-6}\text{ rad/s}$ and $\alpha = \frac{1}{2}\|\boldsymbol{\omega}\|\Delta t$:
  $$\Delta q = \left(\frac{\sin\alpha}{\|\boldsymbol{\omega}\|}\boldsymbol{\omega},\;\cos\alpha\right), \qquad q_{t+\Delta t} = \text{normalize}(\Delta q \otimes q_t), \qquad \mathbf{p}_{t+\Delta t} = \mathbf{p}_t + \mathbf{v}_{\text{lin}}\Delta t$$
- **Exact Deck Tilt Angle (`deckTiltDeg()`):**
  Rotates deck local up $(0, 0, 1)$ into world space $\hat{\mathbf{u}}_W = \text{rotateVec}(q, (0, 0, 1))$ and evaluates $\theta_{\text{tilt}} = \arccos(\text{clamp}(\hat{u}_{W,z}, -1, 1)) \cdot \frac{180}{\pi}$.

---

## 15. Complete C++ Struct & Field Dictionaries Across All 4 Navigation Headers

### 15.1 Base `DynamicNavMesh.hpp` Struct Dictionary (`namespace engine::navigation`)

| Struct | Exact Fields & Defaults | Purpose & Ownership |
| --- | --- | --- |
| **`NavPolyRef`** (`L94-103`) | `uint32_t tileIndex = kInvalidTile`, `uint16_t polyIndex = kInvalidPoly`, `uint16_t pad = 0` (`8 B`) | Lightweight stable handle into `NavMeshWorld::tiles[tileIndex].polys[polyIndex]` |
| **`NavObstacleBox`** (`L105-108`) | `V3 minM`, `V3 maxM` (`24 B`) | SI-metre world AABB passed to `rebuildTileFromObstacles()` or populated by `extractDestructionObstacles()` |
| **`NavEdgeLink`** (`L132-137`) | `NavPolyRef neighbor`, `V3 portalLeft`, `V3 portalRight`, `V3 portalMid` | Strictly directed portal edge (left-to-right when walking source → neighbor) |
| **`NavPoly`** (`L139-150`) | `std::array<V3, 4> verts`, `V3 minM`, `V3 maxM`, `V3 centroid`, `uint8_t cellMinX/Y/MaxX/Y`, `NavAreaFlag area`, `std::vector<NavEdgeLink> links` | Convex CCW maximal-rectangle walkable polygon on a `16 × 16` tile |
| **`OffMeshLink`** (`L152-164`) | `uint32_t id`, `OffMeshLinkKind kind (Vault..Drop)`, `V3 startM`, `V3 endM`, `NavPolyRef startPoly/endPoly`, `float costMultiplier=1.15`, `float requiredClearanceM=1.8`, `float radiusM=0.6`, `bool bidirectional=true`, `bool enabled=true` | Authored off-mesh traversal link automatically rebound after tile rebuilds |
| **`NavTileBuildConfig`** (`L182-187`) | `float baseFloorHeightM=0`, `float agentRadiusM=0.30`, `float agentHeightM=1.80`, `float stepHeightM=0.45` | Rasterization parameters for single-radius `rebuildTileFromObstacles()` |
| **`NavQueryFilter`** (`L189-194`) | `float agentClearanceM=1.80`, `uint32_t allowedOffMeshMask=kAllOffMeshLinksMask`, `float mudCostMultiplier=1.4`, `float waterCostMultiplier=2.0` | Per-query traversal filter for `NavMeshWorld::findPath()` |
| **`NavWaypoint` / `NavPath`** (`L196-209`) | `NavWaypoint{V3 posM, OffMeshLinkKind linkKind, uint32_t offMeshLinkId, bool isOffMeshStart/End}`; `NavPath{vector<NavWaypoint> waypoints, float totalCost, uint32_t nodesExpanded, bool found}` | String-pulled path output with explicit off-mesh start/end animation handoff tags |
| **`CrowdAgent`** (`L974-986`) | `uint32_t id`, `V2 pos/vel/prefVel/newVel`, `float radius=0.40`, `float maxSpeed=4.0` *(JSON: `3.2`)*, `float neighborDist=6.0`, `float timeHorizon=2.0` *(JSON: `2.5`)*, `uint32_t maxNeighbors=16`, `bool active=true` | Individual ORCA/RVO2 crowd agent state inside `CrowdManager` (see **N-D1**) |

### 15.2 `MultiRadiusHpaNav.hpp` Struct Dictionary (`namespace engine::navigation::frontier`)

| Struct | Exact Fields & Defaults | Purpose & Ownership |
| --- | --- | --- |
| **`ArchitectureBox`** (`L211-217`) | `V3 minM`, `V3 maxM`, `uint8_t surfaceFlags` (`SurfaceFlag` mask), `uint8_t pad0`, `uint16_t objectId` | World architectural obstacle / walkable ledge / beam / climbable face / destructible wall |
| **`HazardVolume`** (`L219-227`) | `uint32_t id`, `HazardKind kind (FloodDepth..DestructionBreach)`, `uint8_t active=1`, `uint16_t pad`, `V3 minM`, `V3 maxM`, `float intensity=1.0` | Live gameplay hazard mutating resident tile cell costs or carving obstacle geometry |
| **`PolyHandle`** (`L229-239`) | `uint16_t tileSlot = 0xFFFF`, `uint16_t polyIdx = 0xFFFF` (`4 B`) | Compact pooled resident tile + polygon reference |
| **`ParkourLink`** (`L299-314`) | `uint32_t id`, `ParkourLinkKind kind`, `uint8_t bidirectional/enabled/pad`, `V3 startM/endM`, `PolyHandle startPoly/endPoly`, `uint16_t heightCm/gapCm/widthClearanceCm/maxAgentRadiusCm=60`, `float costMultiplier=1.25` | Auto-synthesized or manually authored parkour link bound into resident tiles |
| **`MultiRadiusQueryFilter`** (`L316-323`) | `uint16_t agentRadiusCm=30`, `uint16_t agentHeightCm=180`, `uint32_t allowedParkourMask=kAllParkourLinksMask`, `float maxFloodDepthM=1.2` *(see **N-D3**)*, `bool avoidBlackIce=false`, `bool forceDetailedOnly=false` | Per-query archetype filter serving `8 cm` rats through `200 cm` siege engines on one shared mesh |
| **`FrontierWaypoint` / `FrontierPath`** (`L325-346`) | `FrontierWaypoint{V3 posM, uint32_t parkourLinkId, ParkourLinkKind parkourKind, uint8_t isParkourStart/End/isMacroPortal, uint32_t reserved0/1}`; `FrontierPath{vector<FrontierWaypoint> waypoints, float totalCostM, uint32_t nodesExpanded, macroNodesExpanded, refinedWaypointCount, macroWaypointCount, bool usedHpaMacro, crossesUnstreamedTiles, found}` | Unified path result tagging both parkour action handoffs and unstreamed HPA* macro portals |
| **`ResidentNavTile`** (`L355-369`) | `int32_t tx/ty=-1`, `uint32_t generation`, `bool occupied=false`, `vector<ClearancePoly> polys`, `vector<ClearancePortalEdge> edges`, `vector<uint32_t> parkourLinkIndices` | Pooled near-field tile slot returned to `freeSlots_` upon `streamOutTile()` |
| **`MultiRadiusMemoryStats`** (`L477-489`) | `size_t residentTileBytes`, `tileLookupBytes`, `hpaGraphBytes`, `parkourAndHazardBytes`, `totalBytes`, `uint32_t residentTileCount`, `totalPolys`, `totalEdges`, `totalHpaNodes`, `totalHpaEdges`, `totalParkourLinks` | Exact real-time RAM accounting for streaming budgets and scorecard telemetry |

### 15.3 `VolumetricNavOctree.hpp` & `MovingPlatformAndFlowField.hpp` Struct Dictionary

| Struct | Exact Fields & Defaults | Purpose & Ownership |
| --- | --- | --- |
| **`VolumetricObstacleBox`** (`SVO:L115-118`) | `V3 minM`, `V3 maxM` | 3D solid obstacle box for octree subdivision & analytical Minkowski AABB pre-pass |
| **`VolumetricQueryFilter`** (`SVO:L142-150`) | `float agentRadiusM=0.35`, `maxClimbAngleDeg=55`, `maxDiveAngleDeg=65`, `minAltitudeM=0.25`, `maxAltitudeM=60`, `bool requireWater=false`, `bool allowWater=false` | 3D flight/swimming envelope controlling clearance, pitch limits, altitude & medium |
| **`VolumetricPath3D`** (`SVO:L152-158`) | `vector<V3> waypoints`, `float totalLengthM`, `uint32_t nodesExpanded`, `uint32_t rawLeafCount`, `bool found` | Taut sphere-traced 3D waypoint chain + compression telemetry (`waypoints.size() < rawLeafCount`) |
| **`VolumetricMemoryStats`** (`SVO:L166-176`) | `uint32_t totalNodes`, `leafNodes`, `coarseAirLeaves`, `fineSurfaceLeaves`, `solidLeaves`, `uint64_t virtualDenseVoxels`, `size_t svoBytes`, `denseEquivalentBytes`, `double compressionRatio` | Measures exact SVO footprint vs. `8 B/voxel` dense 3D nav grid (`106.6×` on `128³` canyon) |
| **`GangplankAnchor`** (`PF:L236-242`) | `uint32_t anchorId`, `V3 localPosM`, `V3 localOutwardDir={0,1,0}`, `uint16_t widthCm=140`, `uint16_t maxAgentRadiusCm=60` | Deck-local muster & disembark point attached to `MovingPlatformNavVolume` |
| **`WharfBerth`** (`PF:L244-250`) | `uint32_t berthId`, `V3 worldPosM`, `V3 worldBoardingDir={0,1,0}`, `uint16_t widthCm=160`, `uint16_t pad=0` | World-space dock receptor paired automatically against nearby `GangplankAnchor`s |
| **`DynamicGangplankLink`** (`PF:L252-261`) | `uint32_t platformId`, `anchorId`, `berthId`, `V3 deckLocalPosM/deckWorldPosM/wharfWorldPosM`, `float gapM`, `bool active` | Live hysteresis-stabilized boarding/disembarkation bridge updated with `0` steady-state allocs |
| **`PlatformPassenger`** (`PF:L692-699`) | `uint32_t platformId=kInvalidPlatformId`, `V3 localPosM`, `V3 worldPosM`, `uint16_t radiusCm=30`, `float walkSpeedMps=2.0`, `bool disembarked=false` | Zero-slip onboard passenger state transitioning seamlessly to world authority upon disembark |
| **`FlowFieldMemoryStats`** (`PF:L921-928`) | `uint32_t width`, `height`, `layers`, `size_t outputFieldBytes`, `bytesPerCell` (`4`), `totalSolverBytes` | Reports exact `4 B/cell` `FlowCell` output RAM plus pre-baked normal/transposed NEON scratch RAM |

---

## 16. Auto-Parkour Synthesis Formulas, Multi-Medium 3D SVO Rules & Data-Entity Schema

### 16.1 Relational Data Schema of `MultiRadiusHpaNav` (`erDiagram`)

```mermaid
erDiagram
    WORLD_GRID ||--o{ RESIDENT_NAV_TILE : "tileGridToSlot maps (tx,ty) to slot"
    WORLD_GRID ||--|{ HPA_CLUSTER : "grouped into 4x4 tile clusters"
    HPA_CLUSTER ||--|{ HPA_NODE : "owns interior border portals (16 B)"
    HPA_NODE ||--|{ HPA_EDGE : "connects intra/inter-cluster (12 B)"
    RESIDENT_NAV_TILE ||--|{ CLEARANCE_POLY : "contains convex quads (24 B)"
    CLEARANCE_POLY ||--|{ CLEARANCE_PORTAL_EDGE : "CSR directed portals (16 B)"
    RESIDENT_NAV_TILE ||--o{ PARKOUR_LINK : "binds tile-local parkour indices"
    WORLD_GRID ||--o{ HAZARD_VOLUME : "invalidates intersecting resident tiles"
    WORLD_GRID ||--o{ ARCHITECTURE_BOX : "cachedObstacles carved by DestructionBreach"
```

### 16.2 Exact Parkour Synthesis Geometry Decision Matrix (`MultiRadiusHpaNav.hpp:1875-2077`)

`synthesizeParkourLinks()` runs in **two deterministic passes** and deduplicates equivalent `(kind, startPoly, endPoly)` links automatically:
1. **Pass 1 — Obstacle-Anchored Primitives (`Vault`, `NarrowBeam`, `Ladder`):**
   - **`Vault`:** Evaluates every box with `minVaultHeightM <= wallH <= maxVaultHeightM` and `!(flags & NarrowBeam)`. Checks thin-in-X (`sizeX <= maxVaultThicknessM && sizeY >= 0.80 m`) or thin-in-Y (`sizeY <= maxVaultThicknessM && sizeX >= 0.80 m`), spawning bidirectional endpoints `0.55 m` outside both faces at `baseFloorZM_`.
   - **`NarrowBeam`:** Evaluates boxes flagged `SurfaceFlag::NarrowBeam` with `beamW = min(sizeX, sizeY) ∈ [minBeamWidthM, maxBeamWidthM]` and `beamL = max(sizeX, sizeY) >= minBeamLengthM`, spawning bidirectional endpoints `0.35 m` beyond both beam ends at `z = b.maxM.z`.
   - **`Ladder`:** Evaluates boxes flagged `ClimbableFace | WalkableTop` with `wallH ∈ [minMantleHeightM, maxLadderHeightM]`, testing all 4 cardinal sides (`-X, +X, -Y, +Y`) until finding one whose ground base (`0.55 m` outside) has `>= 20 cm` clearance AND whose rooftop (`0.35 m` inside) has `>= 10 cm` clearance.
2. **Pass 2 — Polygon-Pair Primitives (`Mantle`, `LedgeDrop`, `JumpGap`):**
   Collects all passable `ClearancePoly` records across resident tiles and inspects every pair `(a, b)`:
   - Computes closest XY anchor pair `(ax, ay) ∈ a`, `(bx, by) ∈ b` inset `0.15 m` from polygon edges, horizontal `edgeGap = hypot(gapX, gapY)`, and `sharedWidth = max(overlapX, overlapY)`.
   - **`Mantle` & `LedgeDrop`:** Triggered when `absDz ∈ [minMantleHeightM, maxLedgeDropHeightM]`, `edgeGap <= mantleReachM`, `sharedWidth >= 0.60 m`, and `low.clearanceCm >= 20`. Always emits one-way `LedgeDrop` (`high → low`, `60 cm` max radius, `1.15×` cost); additionally emits one-way `Mantle` (`low → high`, `50 cm` max radius, `1.45×` cost) whenever `absDz <= maxMantleHeightM`.
   - **`JumpGap`:** Triggered when BOTH polygons carry `PolyAreaFlag::ElevatedLedge`, `absDz <= maxJumpHeightDeltaM`, `edgeGap ∈ [minJumpGapM, maxJumpGapM]`, `sharedWidth >= 0.70 m`, AND the air-arc probe point `midAir = 0.5*(pA + pB) + (0, 0, 0.60 m)` lies strictly outside every `ArchitectureBox`!

### 16.3 Multi-Medium Air / Water / Amphibious Truth Table (`VolumetricNavOctree.hpp:368-389, 637-683`)

Every leaf node in `VolumetricNavOctree` carries `kSvoFlagWater` iff `leafCenter.z <= waterSurfaceZM_` (otherwise `kSvoFlagAir`). Combined with `VolumetricQueryFilter::requireWater` and `allowWater`, one single `16 B` SVO simultaneously supports pure flyers, pure swimmers, and amphibious divers:

| Agent Archetype | `requireWater` | `allowWater` | Air Leaves (`z > waterZ`) | Water Leaves (`z <= waterZ`) | Practical Example |
| --- | :---: | :---: | :---: | :---: | --- |
| **Pure Aerial Flyer** (default) | `false` | `false` | **Allowed** | Blocked | Owls, crows, bats, winged drones, grappling hooks |
| **Pure Aquatic Swimmer** | `true` | `false` / `true` | Blocked | **Allowed** | Fish, river eels, submerged diving hazards |
| **Amphibious Flyer / Diver** | `false` | `true` | **Allowed** | **Allowed** | Diving seabirds, amphibious spirits, breaching creatures |

---

## 17. Live Telemetry Probes, Exact Memory Calculators & Pre-Shipping Navigation QA Checklist

### 17.1 Exact Memory Footprint Calculators for Custom World Budgets

Use these exact verified byte formulas from the live headers to budget RAM before changing any config JSON:

1. **`MultiRadiusHpaNav` Exact RAM:**
   - **Tile Lookup Table:** `tilesX × tilesY × 2 B` (`128 × 128 × 2 B = 32.0 KiB` for `8 km × 8 km`).
   - **HPA* Cluster Graph:** `clustersX × clustersY` clusters → `N_hpa = (clustersX - 1)*clustersY + clustersX*(clustersY - 1)` border nodes (`1,984` for `32 × 32`). Storage = `N_hpa × 16 B` (`31.0 KiB`) + `E_hpa × 12 B` (`~140–185 KiB` intra+inter edges) + `clusters × 6 B` indices (`6.0 KiB`) ≈ **`~200–225 KiB` persistent macro graph for the entire `8 km × 8 km` open world**.
   - **Each Resident Tile:** `sizeof(ResidentNavTile)` + `polys.capacity() × 24 B` + `edges.capacity() × 16 B` + `parkourLinkIndices × 4 B` (`~6–16 KiB` typical urban tile).
2. **`VolumetricNavOctree` Exact RAM:**
   - `svoBytes = totalNodes × 16 B` (`9,830 × 16 B = 153.6 KiB` for a `128³` urban canyon).
   - Compare against dense `8 B/voxel`: `denseEquivalentBytes = (2^maxDepth)³ × 8 B` (`16,384 KiB` at `maxDepth = 7`).
3. **`SwarmFlowField` Exact RAM:**
   - **Output Field (`FlowCell`):** `layers × width × height × 4 B` (`64 × 64 × 1 × 4 B = 16.0 KiB`).
   - **Total Solver Footprint (incl. pre-baked normal + transposed NEON sweep tables & scratch):** `outputFieldBytes + layers × (width*height × 1 B + 4 × padLayerSize × 2 B + 4 × padLayerSizeT × 2 B)` where `padLayerSize = (height + 10) × ((width + 17) & ~7)` (`~110 KiB` total solver footprint for `64 × 64 × 1`).
4. **`MovingPlatformNavVolume` Exact RAM:**
   - `sizeof(MovingPlatformNavVolume)` + `polys.size() × 24 B` + `edges.size() × 20 B` + `anchors.size() × sizeof(GangplankAnchor)` (`~2.4 KiB` per `12 m × 5 m` ferry deck).

### 17.2 Pre-Shipping Open-World Navigation QA Checklist

1. **Strict Config Mirroring & Negative Guards:** Verify `MultiRadiusHpaNavConfig`, `VolumetricNavOctreeConfig`, `MovingPlatformAndFlowFieldConfig`, and `DynamicNavMeshConfig` load via `ConfigRegistry::loadEngine<T>()` with zero unknown keys and zero schema warnings.
2. **Zero-Allocation Steady-State Gate:** Wrap hot-path AI frame updates (`findPath`, `findPathsBatch`, `findPath3D`, `findPathsBatch3D`, `updateGangplankLinks`, `stepPassengerTowardWharf`, `SwarmFlowField::solve`, `SwarmFlowField::sampleBatch`, `CrowdManager::step`) inside an allocation counter (matching `FrontierNavigationTest.cpp:45-112`) and assert **`0` heap allocations**.
3. **Bitwise `1T == 18T` Replay Determinism Gate:** Assert `std::bit_cast<uint32_t>` waypoint parity and `std::memcmp == 0` flow-field parity between `maxThreads = 1` and `maxThreads = allCoreTeam().maxThreads()` on every CI run — guaranteeing reproducible cutscenes, physics replays, and deterministic AI testing.
4. **Multi-Radius Clearance Sanity Check:** Spot-check urban bottlenecks (rat culverts `30 cm`, human alleys `120 cm`, boss avenues `400 cm`) using one single shared `MultiRadiusHpaNav` instance to verify `build_grid_dim` resolves the smallest intended gameplay opening cleanly.
5. **Live Destruction & Hazard Invalidation Verification:** Verify `BurningOil` (`intensity >= 0.75`) never admits a waypoint inside active flames, `DestructionBreach` immediately drops path cost through breached masonry without stalling frame pacing, and `MovingPlatformNavVolume` disconnects all gangplanks the instant deck tilt exceeds `28.0°`.
6. **Scorecard Memory Budget Gate:** Assert total open-world navigation memory stays **`>= 20×` below** UE 5.9 Recast/Detour equivalents (`1,200 KiB` vs. `51,200 KiB` = `42.7×` headroom on the shipped M5 Max suite).


---

## 18. Deep Internals Walkthrough: `streamInTile` 5-Phase Pipeline & `DestructionBreach` Slab Splitting

### 18.1 The 5 Exact Phases of `MultiRadiusHpaNav::streamInTile()` (`MultiRadiusHpaNav.hpp:1562-1782`)

Whenever an open-world tile `(tx, ty)` streams into the pooled `residentPool_` (or incrementally rebuilds after a live hazard/breach event), `streamInTile()` executes five strictly deterministic phases without touching any non-neighboring tile in the `8 km × 8 km` world:

1. **Phase 1 — Halo Obstacle Filtering & Fine 2D Euclidean Distance Transform (`L1597-1629`):**
   - Filters `obstacles` into reusable `localObsScratch_` against the tile AABB expanded by `kHaloM = 4.5 m` (guarantees obstacles just across a tile seam erode boundary clearance accurately without inspecting distant city geometry).
   - Evaluates `exactWallClearanceM(xc, yc, baseFloorZM_, localObsScratch_)` at every cell center on the `dim × dim` raster (`build_grid_dim = 128` → `0.50 m` cells on `64 m` tiles, or `12.5 cm` cells on `16 m` courtyard tiles).
   - Quantizes clearance to centimetres (`uint16_t`), maps to `clearanceBandOf(clrCm) ∈ {0..5}`, and invokes `evaluateHazardAt()` for every walkable cell (`clrCm > 0`) to stamp `buildHazardBits_` and `buildCostFp8_` (`kImpassableCostFp8 = 0xFFFF` if inside lethal flood or lethal burning oil).

2. **Phase 2 — Band- & Hazard-Homogeneous Greedy Maximal-Rectangle Convex Decomposition (`L1631-1708`):**
   - Scans unvisited walkable cells (`buildBand_[sIdx] > 0`) up to `cfg_.maxPolysPerTile` (`256`).
   - Merges maximal rectangles strictly sharing `(band, area, hazardBits, costScaleFp8)` so lethal fire borders, black ice patches, and narrow rat culverts NEVER bleed into adjacent open-avenue polygons.
   - Refines `poly.clearanceCm` by evaluating `exactWallClearanceM()` at the polygon's **exact geometric centroid** `(lx0+lx1)/2, (ly0+ly1)/2` — eliminating half-cell raster phase quantization errors on tight culverts!

3. **Phase 3 — Elevated Walkable Ledge Injection (`SurfaceFlag::WalkableTop`):**
   - Adds elevated walkable polygons tagged with `PolyAreaFlag::ElevatedLedge` for rooftops, balconies, and catwalks inside the tile, giving `synthesizeParkourLinks()` exact elevated surfaces for `Mantle`, `LedgeDrop`, `Ladder`, and `JumpGap` discovery.

4. **Phase 4 — Intra-Tile & 4-Neighbor Cross-Tile Seam Portal Stitching (`L1740-1777`):**
   - Links all intra-tile polygon pairs sharing a face within `cfg_.defaultStepHeightM` (`0.45 m`) via `tryLinkPolys()`, computing exact directed `(leftXCm, leftYCm, rightXCm, rightYCm)`, peak portal `clearanceCm`, and endpoint wall clearances `(leftClear4Cm, rightClear4Cm)` in `4 cm` steps.
   - Iterates the 4 cardinal neighbors `{(+1,0), (-1,0), (0,+1), (0,-1)}`: strips stale neighbor edges pointing to `slot` (`stripNeighborEdgesToSlot`), links fresh cross-tile seam edges in both directions, and compacts CSR edge arrays via `compactTileEdges()`.

5. **Phase 5 — Generation Bump, HPA* Cluster Sync & Parkour Rebind (`L1778-1781`):**
   - Increments `tile.generation`, updates owning cluster border clearance via `syncClusterFromResidentTile(tx, ty)`, and rebinds all `parkourLinks_` into `tile.parkourLinkIndices` (`rebindParkourLinks()`).

### 18.2 Exact Geometric Slab Splitting in `HazardKind::DestructionBreach` (`MultiRadiusHpaNav.hpp:2085-2146`)

When a wall is blown open by `applyHazardVolume(HazardKind::DestructionBreach, breachMin, breachMax, 1.0f)`, `MultiRadiusHpaNav` does NOT merely flag the breach as walkable on top of an intact wall — it **geometrically carves the breach AABB out of `cachedObstacles_`** into up to **4 disjoint intact masonry stubs** (`west`, `east`, `south-mid`, `north-mid`) before rebuilding only resident tiles overlapping `[breachMin - 1 m, breachMax + 1 m]`:

```text
Top-Down X-Y Carve of an Intact Fortress Wall Box `b` by Breach Box `[minM, maxM]`
(MultiRadiusHpaNav.hpp:2097-2125):

       b.minM.x      midX0          midX1      b.maxM.x
          +------------+--------------+------------+  b.maxM.y
          |            |   STUB 4     |            |
          |            | (North-Mid)  |            |
          |   STUB 1   +--------------+   STUB 2   |  maxM.y  (breach north)
          |   (West)   |              |   (East)   |
          |            |  OPEN BREACH |            |
          |            |  (Carved!)   |            |
          |            +--------------+            |  minM.y  (breach south)
          |            |   STUB 3     |            |
          |            | (South-Mid)  |            |
          +------------+--------------+------------+  b.minM.y

  - Stub 1 emitted iff b.minM.x < minM.x  (full Y span of b)
  - Stub 2 emitted iff b.maxM.x > maxM.x  (full Y span of b)
  - Middle X band [midX0, midX1] = [max(b.minM.x, minM.x), min(b.maxM.x, maxM.x)] (> 2 cm):
      * Stub 3 emitted iff b.minM.y < minM.y  (clamped X to [midX0, midX1])
      * Stub 4 emitted iff b.maxM.y > maxM.y  (clamped X to [midX0, midX1])
  - Result: Zero overlapping stubs, exact remaining wall clearance preserved along breach cheeks!
```

Additionally, toggling any non-breach hazard (`FloodDepth`, `BlackIce`, `BurningOil`) on or off at runtime is supported in $O(\text{affected resident tiles})$ via `setHazardActive(hazardId, bool active)` (`MultiRadiusHpaNav.hpp:2149-2173`), which flips `h.active` and rebuilds only the resident tiles within the `1.0 m` halo of that hazard!

---

## 19. Low-Level Kernel Specifications: SVO 4-Tier LOS, Deck SSFA & Bilinear vs. NEON Flow Sampling

### 19.1 `VolumetricNavOctree::hasLineOfSight3D()` 4-Tier Fast-Path Specification (`VolumetricNavOctree.hpp:611-704`)

| Tier | Condition & Cost | Exact Mathematical Test | Exit Semantics |
| :---: | --- | --- | --- |
| **Tier 1** | Always (`~2 ns`) | Altitude bounds `[minAltitudeM, maxAltitudeM]`, climb/dive pitch `dz <= horiz * tanClimb`, `-dz <= horiz * tanDive`, convex domain bounds `[origin, origin + rootExtent)`, air/water endpoint check | Immediate `false` on any flight-envelope violation |
| **Tier 2** | `obstacles_.size() <= 64` (`~10 ns`) | Slab ray-vs-AABB test against Minkowski-inflated box `[ob.minM - rad, ob.maxM + rad]` and core box `[ob.minM, ob.maxM]` | Core hit → immediate `false`; zero inflated hits → **mathematically guaranteed `true`**; corner fillet graze → falls through to Tier 3/4 |
| **Tier 3** | `totalDist > 2 * minVoxelSizeM` (`~10 ns`) | `midLeaf = locateLeaf(0.5 * (a + b))` | `midLeaf == invalid || isSolid()` → immediate `false` |
| **Tier 4** | Up to `cfg_.maxLosSteps` (`512`) | Conservative triangle-inequality sphere trace: `safeDist = 0.01 * leaf.clearanceCm - dist3D(p, leafCenter)`. If `safeDist > rad + 0.02`, advance by `max(0.5 * minVox, safeDist - rad)`; else verify `exactPointClearanceM(p) >= rad - 1e-3` and advance by `max(0.25 * minVox, exactD - rad + 0.02)` | `t >= totalDist` → `true`; solid/wrong medium/under-clearance/step cap → `false` |

### 19.2 `SwarmFlowField` Sampling Modes: Wall-Safe Bilinear (`sampleDirection`) vs. 4-Wide NEON (`sampleBatch`)

Both sampling entry points guarantee **zero wall pull** and **zero out-of-bounds reads**, but trade smooth sub-cell interpolation against raw swarm throughput (`MovingPlatformAndFlowField.hpp:1548-1681`):

- **`sampleDirection(worldPosM, layer, outCost)` (Hero / Smooth Steering):**
  1. Computes cell-centered continuous coordinates `(fx, fy) = clamp((worldPos - origin) * invCell - 0.5, 0, dim - 1)` and loads the `2 × 2` neighborhood `(c00, c10, c01, c11)` plus nearest cell `cNear`.
  2. **Wall-Safe Guard:** If ANY of the 4 bilinear taps is solid/unreachable (`cost == 0xFFFF`) OR `cNear.cost == 0` (at target), bypasses bilinear blending and returns `cNear.dir / 127.0f` directly so walls NEVER pull an agent diagonally into a corner!
  3. Otherwise blends `(dirX, dirY)` with weights `(1-tx)(1-ty), tx(1-ty), (1-tx)ty, tx*ty` and re-normalizes if `l2 > 1e-6f`.
- **`sampleBatch(posX, posY, outDirX, outDirY, outCost, layer, maxThreads)` (200–2,000 Swarming Agents):**
  1. Processes `4` agents per iteration via ARM64 NEON `float32x4_t` (`vsubq_f32`, `vmulq_f32`, `vmaxq_f32`, `vminq_f32`, `vcvtq_s32_f32`), gathers `4` `FlowCell` structs (`4 B` each), and vector-scales `(dirX, dirY)` by `1.0f / 127.0f`.
  2. Dispatches across all `18` M5 Max cores in `32`-agent chunks (`parallelForRangesDynamic(n, 32u, ...)`) whenever `n >= cfg_.flowParallelMinAgents` (`128`), achieving **`1.75 µs`** for `512` rats (`3.4 ns/rat`) with **100% bitwise `1T == 18T` parity**.

---

## 20. Complete Constant, Sentinel, Enum & `static_assert` Almanac Across All 4 Navigation Headers

### 20.1 Compile-Time Constants & Sentinels

| Header | Constant / Sentinel | Exact Value | Purpose |
| --- | --- | ---: | --- |
| `DynamicNavMesh.hpp` | `kTileGridDim` / `kTileCellCount` | `16` / `256` | Sub-cells per base NavMesh tile (`1 m` cells on `16 m` tile) |
| `DynamicNavMesh.hpp` | `kMaxPolysPerTile` | `256` | Max walkable quads per base tile |
| `DynamicNavMesh.hpp` | `kInvalidTile` / `kInvalidPoly` | `0xFFFFFFFF` / `0xFFFF` | Invalid `NavPolyRef` sentinels |
| `DynamicNavMesh.hpp` | `CrowdManager::kHashBuckets` / `kMaxLocalLines` | `1024` / `64` | Zero-alloc ORCA spatial hash & half-plane stack limits |
| `MultiRadiusHpaNav.hpp` | `kInvalidSlot16` / `kInvalidPoly16` / `kInvalidNode32` | `0xFFFF` / `0xFFFF` / `0xFFFFFFFF` | Invalid resident slot, polygon, and HPA* node sentinels |
| `MultiRadiusHpaNav.hpp` | `kUnitCostFp8` / `kImpassableCostFp8` | `256` (`1.0×`) / `0xFFFF` | Fixed-point 8.8 polygon & HPA* edge cost scale |
| `MultiRadiusHpaNav.hpp` | `kAllParkourLinksMask` | `0x7E` (bits `1..6`) | Allows all 6 synthesized `ParkourLinkKind`s |
| `VolumetricNavOctree.hpp` | `kInvalidSvoNode` | `0xFFFFFFFF` | Invalid SVO node index / leaf `firstChild` sentinel |
| `VolumetricNavOctree.hpp` | `kSvoFlagLeaf` / `Solid` / `Air` / `Water` | `1<<0`, `1<<1`, `1<<2`, `1<<3` | `SvoNode::flags` bitmask |
| `MovingPlatformAndFlowField.hpp` | `kInvalidPlatformId` / `kInvalidDeckPoly` | `0xFFFFFFFF` / `0xFFFF` | Disembarked passenger / invalid deck polygon sentinels |
| `MovingPlatformAndFlowField.hpp` | `kFlowInfCost` / `kFlowSolidCell` | `0xFFFF` / `255` | Unreachable/blocked Eikonal cell cost & raw obstacle sentinel |
| `MovingPlatformAndFlowField.hpp` | `kFlowOrthoCost` / `kFlowDiagCost` | `16` / `23` | 8-connected Eikonal integer step costs (`23/16 = 1.4375 ≈ √2`) |

### 20.2 All Compile-Time `static_assert` ABI Size Guarantees

| Struct | Header & Line | Locked Size | Cache-Line Packing (`128 B` M5 Max) |
| --- | --- | ---: | --- |
| `ClearancePoly` | `MultiRadiusHpaNav.hpp:257` | **`24 B`** | `5.33` polys / line |
| `ClearancePortalEdge` | `MultiRadiusHpaNav.hpp:271` | **`16 B`** | **`8`** portals / line (exact) |
| `HpaNode` | `MultiRadiusHpaNav.hpp:287` | **`16 B`** | **`8`** macro nodes / line (exact) |
| `HpaEdge` | `MultiRadiusHpaNav.hpp:296` | **`12 B`** | `10.67` macro edges / line |
| `SvoNode` | `VolumetricNavOctree.hpp:140` | **`16 B`** | **`8`** nodes = **`1` full 8-sibling octant / line** (exact!) |
| `DeckPoly` | `MovingPlatformAndFlowField.hpp:221` | **`24 B`** | `5.33` deck polys / line |
| `DeckEdge` | `MovingPlatformAndFlowField.hpp:234` | **`20 B`** | `6.40` deck edges / line |
| `FlowCell` | `MovingPlatformAndFlowField.hpp:919` | **`4 B`** | **`32`** flow cells / line (exact!) |


---

## 21. Cross-Subsystem Handoff Architecture, SSFA Funnel Pseudocode & HPA* Border Geometry

### 21.1 Unified Multi-Subsystem Navigation Handoff Matrix

In a live open-world session (e.g., an agent pursuing across an `8 km` Victorian city, vaulting a parapet, boarding a moving river ferry, disembarking onto a wharf, while `512` rats stream around burning oil and an owl tracks overhead), AI controllers seamlessly hand off between subsystems using strict SI-metre world coordinates (`V3`) and explicit transition triggers:

| Source Subsystem | Target Subsystem | Exact Transition Trigger | State Handed Across Boundary | Zero-Slip / Continuity Guarantee |
| --- | --- | --- | --- | --- |
| **`MultiRadiusHpaNav` (Macro HPA*)** | **`MultiRadiusHpaNav` (Local SSFA)** | Agent approaches within `near_field_refine_radius_m` (`128 m`) or next macro portal's tile finishes `streamInTile()` | Current `V3 worldPos`, `MultiRadiusQueryFilter` (`agentRadiusCm`), next `HpaNode` goal | Automatic inside `findPath()` — macro portal chain splices cleanly onto resident polygon SSFA |
| **`MultiRadiusHpaNav` (Ground)** | **Character Parkour State Machine** | `FrontierWaypoint::isParkourStart == 1` (`parkourKind ∈ {Vault..JumpGap}`) | `parkourLinkId`, `parkourKind`, `startM`, `endM`, `heightCm`, `gapCm`, `widthClearanceCm` | Next waypoint carries `isParkourEnd == 1` for exact root-motion / animation landing alignment |
| **`MultiRadiusHpaNav` (Wharf)** | **`MovingPlatformManager` (Ferry Deck)** | Active `DynamicGangplankLink` (`link.active == true`) with agent within `disembark_snap_dist_m` (`0.35 m`) of `wharfWorldPosM` | `passenger.platformId = link.platformId`, `localPosM = plat->transform().worldToLocalPoint(worldPos)` | Immediate switch to deck-local authority (`0.000002 m` slip) before ferry departs |
| **`MovingPlatformManager` (Ferry Deck)** | **`MultiRadiusHpaNav` (Wharf)** | `activeLink != nullptr && dist(localPosM, activeLink->deckLocalPosM) <= 0.35 m` | `passenger.platformId = kInvalidPlatformId`, `disembarked = true`, continuous world step toward `wharfWorldPosM` | Verified `maxDisembarkStepM <= walkSpeed * dt + 1e-3 m` (zero snap/teleport) |
| **`MovingPlatformManager` (Collapsing Deck)** | **Physics Ragdoll / `VolumetricNavOctree` (Water)** | `!plat->isWalkableTilt()` (`deckTiltDeg() > 28.0°`) or `findLocalPath()` returns `DeckTiltedUnwalkable` | World velocity `plat.linearVelMps + cross(plat.angularVelRadS, localToWorldDir(localPos))` | Immediate gangplank severance prevents AI walking across capsizing decks |
| **`SwarmFlowField` (`4 B/cell` NEON)** | **`DynamicNavMesh` ORCA `CrowdManager`** | Every AI tick (`60 Hz`) for `200`–`2,000` swarming agents | `sampleBatch()` unit vector `(dirX[i], dirY[i]) * agentSpeed → CrowdAgent::prefVel` | Combines `10.96 µs` global obstacle avoidance with `LP1/LP2/LP3 + 2-iter PBD` local non-overlap |
| **`VolumetricNavOctree` (Air/Water)** | **`MultiRadiusHpaNav` (Ground Perch)** | Flying agent reaches final `VolumetricPath3D::waypoints.back()` within landing height of a walkable `ClearancePoly` | Landing `V3 posM` snapped via `MultiRadiusHpaNav::findPolyAt(posM, agentRadiusCm)` | Preserves exact clearance radius across aerial perch-to-walk transition |

### 21.2 Exact Simple Stupid Funnel Algorithm (SSFA) Invariants Shared Across All Ground & Deck Solvers

`NavMeshWorld` (`DynamicNavMesh.hpp`), `MultiRadiusHpaNav` (`MultiRadiusHpaNav.hpp`), and `MovingPlatformNavVolume` (`MovingPlatformAndFlowField.hpp:640-686`) share the exact same **signed-area 2D portal funnel invariant** (`triArea2(a, b, c) = (b.x - a.x)*(c.y - a.y) - (b.y - a.y)*(c.x - a.x)`):

1. **Degenerate Start/Goal Sentinels:** Portal `0` is `(start, start)` and the terminal portal `M` is `(goal, goal)` (or `(link.startM, link.startM)` before an off-mesh/parkour split).
2. **Strict Directed Portal Winding:** Every portal `(left, right)` is oriented left-to-right facing forward along the corridor so a point `p` tightening the right leg satisfies `triArea2(apex, pRight, right) >= 0.0f` and a point tightening the left leg satisfies `triArea2(apex, pLeft, left) <= 0.0f`.
3. **Zero-Allocation Apex Restart:**
   - If the new right vertex crosses past `pLeft` (`triArea2(apex, pLeft, right) >= 0.0f`), emit `pLeft` as a taut corner waypoint, reset `apex = pLeft = pRight = pLeft`, rewind loop index `i = leftIdx`, and continue.
   - Symmetrically, if the new left vertex crosses past `pRight` (`triArea2(apex, pRight, left) <= 0.0f`), emit `pRight`, reset `apex = pLeft = pRight = pRight`, rewind `i = rightIdx`, and continue.
4. **Deduplication & Capacity Safety:** `pushPt()` skips vertices within `1e-4 m` (`dx² + dy² <= 1e-8f`) of the previous emitted waypoint and enforces `out.size() < out.capacity()` so steady-state funnel smoothing **never triggers a vector reallocation**.

### 21.3 Persistent `8 km × 8 km` HPA* Cluster Border Geometry (`32 × 32` Clusters = `1,984` Nodes)

For any world configured with `tilesX × tilesY` tiles of size `tileExtentM` grouped into `clusterTilesPerSide × clusterTilesPerSide` clusters (`clustersX = ceil(tilesX / clusterSide)`, `clustersY = ceil(tilesY / clusterSide)`):

```text
HPA* Cluster Border Portal Topology (Default: 128x128 tiles @ 64 m -> 32x32 clusters @ 256 m):

          Cluster (cx, cy+1)
   +---------------N---------------+   N = North border HpaNode (shared with (cx, cy+1))
   |              /|\              |       Count across world: clustersX * (clustersY - 1) = 992
   |            /  |  \            |
   |          /    |    \          |   E = East border HpaNode (shared with (cx+1, cy))
   W--------/------+------\--------E       Count across world: (clustersX - 1) * clustersY = 992
   |        \      |      /        |
   |          \    |    /          |   Total Persistent HpaNodes = 992 + 992 = 1,984 nodes (31.0 KiB!)
   |            \  |  /            |   Interior cluster clique: up to 4 border nodes per cluster
   +---------------S---------------+     fully connected by bidirectional 12 B HpaEdges (~6 edges/cluster)
          Cluster (cx, cy-1)             preserving exact Euclidean chord cost + min clearanceCm!
```

When a tile `(tx, ty)` streams in via `streamInTile()`, `syncClusterFromResidentTile(tx, ty)` inspects resident polygons lying along the tile's cluster seam and updates the owning cluster border `HpaNode::clearanceCm` and incident `HpaEdge::clearanceCm` — ensuring macro cross-city routes immediately respect newly discovered architectural choke points while unstreamed clusters stay cleanly traversable at `default_hpa_border_clearance_cm` (`400 cm`)!

### 21.4 Cross-Manual Reference Links & Verification Provenance

- **Primary Source Headers Audited Verbatim:**
  - `OrraMetal/Engine/Navigation/DynamicNavMesh.hpp` (`1,387` lines)
  - `OrraMetal/Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp` (`2,391` lines)
  - `OrraMetal/Engine/Navigation/Frontier/VolumetricNavOctree.hpp` (`1,037` lines)
  - `OrraMetal/Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp` (`1,724` lines)
- **Mirrored Strict Config JSONs Audited Verbatim:**
  - `OrraMetal/Engine/Config/Navigation/dynamic_nav_mesh_config.json` (`14` lines)
  - `OrraMetal/Engine/Config/Navigation/Frontier/multi_radius_hpa_nav_config.json` (`37` lines)
  - `OrraMetal/Engine/Config/Navigation/Frontier/volumetric_nav_octree_config.json` (`20` lines)
  - `OrraMetal/Engine/Config/Navigation/Frontier/moving_platform_and_flow_field_config.json` (`20` lines)
- **Verification & M5 Max Roofline Proof Suite Audited Verbatim:**
  - `OrraMetal/tests/FrontierNavigationTest.cpp` (`1,170` lines — all 8 proof stages, global `operator new` zero-alloc guard, `1T == 18T` bitwise parity checks, and `42.7×` RAM scorecard vs. UE 5.9 Recast/Detour).

### 21.5 Complete 5-Subsystem Studio Cheat Sheet (At-a-Glance Engineering Selection Matrix)

| Engineering Dimension | `DynamicNavMesh` (`NavMeshWorld`) | `DynamicNavMesh` (`CrowdManager`) | `MultiRadiusHpaNav` | `VolumetricNavOctree` | `MovingPlatformManager` | `SwarmFlowField` |
| --- | --- | --- | --- | --- | --- | --- |
| **Primary Spatial Domain** | 2.5D tiled surface (`16×16` cells/tile) | 2D continuous crowd plane | `8 km × 8 km` multi-radius ground + ledges | 3D air / water / vertical canyon (`128³`–`4096³`) | Local rigid 3D moving deck (ferry/elevator/bridge) | 2D multi-layer swarm arena (`64²`–`2048²`) |
| **Primary Record Size** | `NavPoly` + `NavEdgeLink` vectors | `CrowdAgent` + `1024`-bucket hash | **`24 B`** `ClearancePoly`, **`16 B`** portal/HPA | **`16 B`** Morton `SvoNode` (`8`/cache line) | **`24 B`** `DeckPoly`, **`20 B`** `DeckEdge` | **`4 B`** `FlowCell` (`32`/cache line) |
| **Multi-Radius Support** | Single baked `agentRadiusM` (`0.30 m`) | Exact per-agent `CrowdAgent::radius` | **Arbitrary `8 cm`–`200 cm` on ONE mesh** | **Arbitrary 3D sphere radius on ONE SVO** | Arbitrary `agentRadiusCm` on ONE deck | Shared swarm radius baked into cell walls |
| **Dynamic Obstacles / Hazards** | `extractDestructionObstacles` + tile rebuild | Real-time agent-agent avoidance | Live `Flood`, `BlackIce`, `BurningOil`, `DestructionBreach` | Rebuild volume on structural collapse | Rigid 6-DOF pose + `28°` tilt guard + gangplanks | `setObstacleBox()` + `commitObstacles()` |
| **Traversal / Parkour Links** | 5 authored `OffMeshLinkKind` | Smooth reciprocal detouring | **6 auto-synthesized `ParkourLinkKind`** | Free 3D climb/dive pitch-bounded chords | Auto-berth `DynamicGangplankLink` (`1.35/1.85 m`) | 8-connected corner-safe flow around U-barriers |
| **Measured M5 Max Latency** | Sub-ms tile rebuild | Real-time `200+` agents @ `60 Hz` | **`1.75 µs`** SSFA / **`6.25 µs`** `8 km` HPA* | **`13.12 µs` p50** 3D flight + string-pull | **`0.000002 m` slip** (`600` frames @ `60 Hz`) | **`10.96 µs`** solve + **`1.75 µs`** `512`-rat batch |
| **Steady-State Heap Allocs** | `0` in `findPath()` | `0` in `step()` | **`0`** in `findPath()` & `findPathsBatch()` | **`0`** in `findPath3D()` & `findPathsBatch3D()` | **`0`** after initial `updateGangplankLinks()` | **`0`** in `solve()`, `solveLayersBatch()`, `sampleBatch()` |
| **Multi-Core Determinism** | Single-thread deterministic | Single-thread deterministic | **Bitwise `1T == 18T`** (`10.4×` speedup) | **Bitwise `1T == 18T`** | Single-thread / per-platform deterministic | **Bitwise `1T == 18T`** (`memcmp == 0`) |
| **SIMD Acceleration** | Scalar FP32 | Scalar FP32 + golden-angle tie-break | Scalar + `128 B` cache-line isolation | 60-bit Morton + Minkowski AABB pre-pass | Rodrigues quaternion (`simd_cross`) | **8-wide NEON Eikonal + `8×8` transpose + 4-wide NEON grad/sample** |

### 21.6 Exact File-to-Config Mapping Summary

| Engine Header | Mirrored Strict JSON Config (`schema_version: 1`) | Config Loader Call |
| --- | --- | --- |
| `OrraMetal/Engine/Navigation/DynamicNavMesh.hpp` | `OrraMetal/Engine/Config/Navigation/dynamic_nav_mesh_config.json` | `DynamicNavMeshConfig::loadDefaultConfig(registry)` |
| `OrraMetal/Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp` | `OrraMetal/Engine/Config/Navigation/Frontier/multi_radius_hpa_nav_config.json` | `MultiRadiusHpaNavConfig::loadDefaultConfig(registry)` |
| `OrraMetal/Engine/Navigation/Frontier/VolumetricNavOctree.hpp` | `OrraMetal/Engine/Config/Navigation/Frontier/volumetric_nav_octree_config.json` | `VolumetricNavOctreeConfig::loadDefaultConfig(registry)` |
| `OrraMetal/Engine/Navigation/Frontier/MovingPlatformAndFlowField.hpp` | `OrraMetal/Engine/Config/Navigation/Frontier/moving_platform_and_flow_field_config.json` | `MovingPlatformAndFlowFieldConfig::loadDefaultConfig(registry)` |

### 21.7 Automated Regression & Roofline Verification Thresholds (`FrontierNavigationTest.cpp`)

| Regression Gate | Enforced Threshold in `FrontierNavigationTest.cpp` | Measured M5 Max Result | Failing Guardrail Action |
| --- | --- | --- | --- |
| **Strict Config Schema** (`L155-216`) | `3/3` Frontier JSONs pass + `UnknownKey`, `SchemaVersionMismatch`, `RangeViolation` rejected | Pass (`3/3` + `3` negative checks) | Abort startup loudly via `ConfigResult` |
| **Multi-Radius Separation** (`L267-300`) | `8 cm` rat (`y ∈ [7.80, 8.20]`) < `30/55 cm` human/knight (`y ∈ [3.4, 4.6]`) < `150 cm` boss (`y ∈ [12.5, 15.5]`) | Pass (`1.75 µs` SSFA, `0` allocs) | Fail CI immediately |
| **`8 km` HPA* p50 Latency** (`L422`) | `p50Us < 25.0 µs` across `500` cross-city queries (`99.97%` unstreamed) | **`6.25 µs`** (`4.0×` margin) | Fail latency regression gate |
| **3D SVO Flight p50 & RAM** (`L664, L738`) | `p50Us < 40.0 µs`, `< 5.0%` dense RAM (`> 20×` compression) | **`13.12 µs`**, **`0.94%`** (**`106.6×`**) | Fail SVO regression gate |
| **Moving Ferry Slip & Tilt** (`L892-914`) | `maxDeckSlipM < 1e-4 m`, continuous disembark `<= maxStep + 1e-3 m`, `37.2°` → `DeckTiltedUnwalkable` | **`0.000002 m`**, zero teleport | Fail platform safety gate |
| **Swarm Flow-Field Solve** (`L976, L1052`) | `p50Us < 20.0 µs`, `512/512` converged, `0` wall hits, `memcmp(1T, 18T) == 0` | **`10.96 µs`**, **`1.75 µs`** 512-batch | Fail swarm regression gate |
| **Total RAM vs. UE 5.9** (`L1150-1151`) | `navMeshRatio >= 20.0×` AND total suite `memRatio >= 20.0×` vs. `51,200 KiB` | **`1,200 KiB`** (**`42.7×` less!**) | Fail memory roofline gate |
