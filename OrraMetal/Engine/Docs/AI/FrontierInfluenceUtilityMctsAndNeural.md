# OrraMetal Frontier AI: Influence Maps, Adaptive Utility, MCTS Lookahead & Tiny Neural Policies — Studio Engineering Reference

> **Scope:** Exhaustive C++20 reference manual for OrraMetal's opt-in Wave-2A frontier AI stack: sparse quantized `InfluenceMapDistrict` & Bayesian unseen-target search (`InfluenceMap.hpp`), NEON response-curve `UtilityScorer` & fairness-capped `64 B` `OpponentHabitModel` (`UtilityAdaptiveAI.hpp`), bounded zero-alloc multi-ply MCTS / Alpha-Beta `TacticalLookaheadPlanner` (`TacticalLookahead.hpp`), and deterministic ARM64 NEON INT8/FP16 MLP/GRU `TinyNeuralEngine` & checksummed `ImitationReplayBuffer` (`TinyNeuralAI.hpp`).  
> **Target Platform:** Apple Silicon M5 Max (`18` cores via `allCoreTeam()` + ARM64 NEON / DotProd / FP16), **100% bitwise `1T == 18T` deterministic**, **`0` steady-state heap allocations**, **`25–73×` smaller RAM footprint than Unreal Engine 5.9**.  
> **Mirror Path:** `OrraMetal/Engine/Docs/AI/FrontierInfluenceUtilityMctsAndNeural.md` mirrors `OrraMetal/Engine/AI/`.  
> **Companion AI Manuals:** [HtnPlannerAndCoreTactics.md](HtnPlannerAndCoreTactics.md) · [LivingWorldALifeAndArena.md](LivingWorldALifeAndArena.md) · [ComposableFiveSensesAndCortex.md](Senses/ComposableFiveSensesAndCortex.md)

---

## Executive Summary & Frontier AI Atlas

OrraMetal's frontier AI layer adds four high-impact modern AAA capabilities—**Bayesian stealth hunting** (TLOU2 / Splinter Cell grade), **infinite-axis response-curve utility & fair habit adaptation** (MGSV / Sekiro grade), **emergent multi-ply adversarial lookahead** (F.E.A.R. / tactical MCTS grade), and **sub-microsecond quantized neural micro-control** (MLP/GRU footwork & locomotion style modulation)—without burdening a single simple entity with unwanted RAM or CPU cycles.

| Subsystem | Live Header | Mirrored Config JSON | Opt-In ECS Components | Instance / Unit Footprint | Shared Pool / Resource | M5 Max Measured Cost | Reduction vs. UE 5.9 |
|---|---|---|---|---|---|---|---|
| **Influence Maps & Bayesian Search** | `Engine/AI/InfluenceMap.hpp` | `Engine/Config/AI/influence_map_config.json` | `InfluenceEmitterComponent` (`24 B`), `SearchSectorClaimComponent` (`24 B`) | `512 B` per active `(tile, layer)`; `56 B` `TileMeta` | **`49.4 KiB`** full `128 m × 128 m` 5-layer district | **`2.24 µs/tick`** (NEON + 18C) | **`25.9×`** smaller (vs. `1,280 KiB` dense FP32) |
| **Utility Scorer & Habit Model** | `Engine/AI/UtilityAdaptiveAI.hpp` | `Engine/Config/AI/utility_adaptive_ai_config.json` | `UtilityBrainComponent` (`32 B`), `OpponentModelComponent` (`64 B`) | **`24 B`** `UtilitySelectorState` + **`64 B`** `OpponentHabitModel` | `UtilityActionSet` (`52 B` `ResponseCurve`) | 4-wide NEON curve batch + `0`-alloc HTN sync | **`56.9×`** combined opt-in agent state (`216 B` vs `12 KiB`) |
| **Tactical Lookahead (MCTS & α-β)** | `Engine/AI/TacticalLookahead.hpp` | `Engine/Config/AI/tactical_lookahead_config.json` | `TacticalLookaheadComponent` (`24 B`) | **`32 B/MctsNode`** (`4` per 128 B cache line) | **`8.0 KiB`** stack `FixedNodePool` per root (`256` nodes) | **`8.35 µs`** (root-parallel 18C 3-ply MCTS) | **`32.0×`** smaller (vs. `256 KiB` UObject pool) |
| **Tiny Neural Policies & Replay** | `Engine/AI/TinyNeuralAI.hpp` | `Engine/Config/AI/tiny_neural_ai_config.json` | `NeuralPolicyComponent` (`144 B`) | **`128 B`** `GruHiddenState` (`1` cache line); `120 B` `ImitationSample` | **`~7.0 KiB`** shared INT8 GRU (`<= 32 KiB`) | **`0.15 µs`** MLP / **`0.21 µs`** GRU (`1` agent) | **`73.1×`** smaller (vs. `512 KiB` NNE FP32 arena) |

---

## 1. Strict Opt-In Frontier Composition & Roofline Architecture

### 1.1 Zero-Cost Pay-For-What-You-Use Isolation

Every frontier subsystem exposes independent value-type C++20 engines alongside lightweight, trivially copyable Decima ECS components (`TraitsList<...>` + open `Messages<...>`) and pure `engine::fx::Effect` helpers:

- **Plain Entities Pay `0 B` and `0 Cycles`:** Entities that do not attach `InfluenceEmitterComponent`, `SearchSectorClaimComponent`, `UtilityBrainComponent`, `OpponentModelComponent`, `TacticalLookaheadComponent`, or `NeuralPolicyComponent` store **zero bytes** in any frontier pool and immediately return `engine::ecs::Delivery::Unhandled` on message dispatch.
- **Zero Forced Header Coupling:** None of the four frontier headers `#include` `Perception.hpp`, `SquadDirector.hpp`, `CrowdSteering.hpp`, or `AnimationRuntime.hpp`. `UtilityScorer` writes optional goal tuples directly into `htn::WorldState` (`rel 30`), `InfluenceMapDistrict` optionally samples `NavMeshWorld` walkability, and `TinyNeuralEngine` returns a standalone `LocomotionStyleModulation` struct value-compatible with `MotionMatcher`.
- **Combined Boss Opt-In Footprint = `216 B`:** Attaching ALL THREE per-agent frontier runtime states (`UtilitySelectorState` `24 B` + `OpponentHabitModel` `64 B` + `GruHiddenState` `128 B`) costs exactly **`216 B/agent`** (`1.69` M5 Max cache lines)—**`56.9×` smaller** than UE 5.9's `12,288 B/agent` StateTree + Blackboard + NNE tensor instance footprint.

### 1.2 Decision Tree: Selecting Frontier Intelligence Layers

```mermaid
flowchart TD
    Start["Select Frontier AI Layers for Archetype"] --> QStealth{"Do enemies hunt players after Line-of-Sight breaks?"}
    QStealth -- "Yes" --> LInf["Enable InfluenceMapDistrict (49.4 KiB/district, 2.24 us/tick, 64-sector Bayesian deconfliction)"]
    QStealth -- "No" --> QUtil

    LInf --> QUtil{"Needs smooth continuous multi-axis goal selection without thrash?"}
    QUtil -- "Yes" --> LUtil["Attach UtilityScorer + UtilityBrainComponent (24 B state / 32 B comp, 6 NEON curves, geo-mean comp -> HTN Goal rel 30)"]
    QUtil -- "No (pure HTN priority)" --> QHabit

    LUtil --> QHabit{"Elite/Boss should counter repeated player habits without input-reading?"}
    QHabit -- "Yes" --> LHabit["Attach OpponentHabitModel (64 B) (EMA over observed actions only, strictly fairness-capped counters)"]
    QHabit -- "No" --> QMcts

    LHabit --> QMcts{"Must discover emergent 2-4 ply combos (BreachCover->Punish, Feint->Punish, Flank->Bypass) without scripting?"}
    QMcts -- "Yes" --> LMcts["Attach TacticalLookaheadPlanner (32 B/MctsNode, 8 KiB stack pool, 8.35 us 18C MCTS or Alpha-Beta)"]
    QMcts -- "No" --> QNN

    LMcts --> QNN{"Needs fluid micro-spacing footwork or MotionMatcher style modulation?"}
    QNN -- "Yes" --> LNN["Attach TinyNeuralEngine (INT8/FP16) (128 B GruHiddenState, ~7 KiB shared, 0.15 us MLP / 0.21 us GRU)"]
    QNN -- "No" --> Done["Exact Frontier Budget Locked (0 B paid for omitted traits)"]
    LNN --> QRec{"Collecting training trajectories for offline RL / imitation?"}
    QRec -- "Yes" --> LRec["Attach ImitationReplayBuffer (120 B/sample ring + ORNP FNV-1a binary)"]
    QRec -- "No" --> Done
    LRec --> Done
```

### 1.3 Closed-Loop Frontier Dataflow Pipeline

```mermaid
flowchart LR
    Obs["Observed World & Combat Events (LKP, Player Actions, Threat Pos)"] --> IM["InfluenceMapDistrict (5 Sparse Q16 Layers + — Bayesian Search Field)"]
    Obs --> OM["OpponentHabitModel (64 B) (EMA Tracking of 10 Observed — Player Action Types)"]

    IM -->|"Composite Danger & — Highest-P Search Sector"| UT["UtilityScorer (6 NEON Curves + Geo-Mean + Hysteresis + Momentum)"]
    OM -->|"Fairness-Capped — TacticalCounterModifiers"| UT

    UT -->|"ActiveGoal (rel 30) -> htn::WorldState"| HTN["Compiled HTN / Boss Brain"]
    Obs -->|"AbstractEncounterState (Units, Cover, Tokens, Parry)"| MCTS["TacticalLookaheadPlanner (18C Root-Parallel MCTS — 2-4 Ply, 8 KiB/root)"]
    MCTS -->|"Best Setup/Punish Action (BreachCover / FeintHeavy / Flank)"| HTN

    HTN -->|"CombatFootworkObs (16D)"| NN["TinyNeuralEngine (INT8/FP16 MLP or GRU — 0.15-0.21 us/agent)"]
    NN -->|"CombatFootworkAction (6D) & LocomotionStyleModulation (8D)"| Act["CrowdSteering + MotionMatcher"]
    NN -.->|"Optional 0-Alloc Capture"| Rep["ImitationReplayBuffer (ORNP Binary + FNV-1a)"]
```

### 1.4 Verified M5 Max Roofline & UE 5.9 Memory Reduction Charts

```mermaid
xychart-beta
    title "Frontier AI Memory Reduction vs UE 5.9 (Reduction Factor X, Higher is Better)"
    x-axis ["District Grid (49.4 KiB)", "MCTS Pool (8 KiB)", "Opt-In Agent (216 B)", "Shared GRU (~7 KiB)"]
    y-axis "Smaller Than UE 5.9 (X)" 0 --> 80
    bar [25.9, 32.0, 56.9, 73.1]
```

```mermaid
xychart-beta
    title "Frontier AI M5 Max Steady-State Latency (Microseconds, Lower is Better)"
    x-axis ["INT8 MLP (1 ag)", "INT8 GRU (1 ag)", "InfluenceMap Tick", "MCTS 3-Ply (18C)"]
    y-axis "Latency (us)" 0 --> 10
    bar [0.15, 0.21, 2.24, 8.35]
```

---

## 2. `InfluenceMapDistrict` — Multi-Layer Sparse Quantized Fields & Bayesian Search

**Header:** `OrraMetal/Engine/AI/InfluenceMap.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/influence_map_config.json` (Registry key: `"AI/InfluenceMap"`)

`InfluenceMapDistrict` models a full **`128 m × 128 m` city district** (`4 × 4` tiles × `16 × 16` cells at `2.0 m/cell` = `4,096` spatial cells across all `5` layers) inside **`49.4 KiB`** (`< 64 KiB` budget, **`25.9×` smaller** than a `1,280 KiB` dense FP32 UE 5.9 spatial grid), ticking decay and flux-conserving Bayesian diffusion in **`2.24 µs/tick`** with **`0` heap allocations** and **100% bitwise `1T == 18T` determinism**.

### 2.1 Sparse Quantized Tile Pooling (`512 B` `LayerTileBlock` + `56 B` `TileMeta`)

Rather than allocating dense float grids for every layer on every tile, `InfluenceMapDistrict` maintains a fixed free-list pool of `max_active_layer_blocks` (`80`) quantized `uint16_t` tile blocks (`kInfluenceTileDim = 16`, `kInfluenceTileCells = 256`, `sizeof(LayerTileBlock) == 512 B`, `alignas(16)`). Empty `(tile, layer)` pairs hold `kEmptyLayerBlock = 0xFFFFu` and consume **`0` blocks**; whenever exponential decay or vision carving reduces a block's sum to `0`, `releaseTileLayerBlock()` returns it to `freeBlockStack_` in $O(1)$.

```text
TileMeta (sizeof == 56 B, trivially copyable; 16 tiles = 896 B for a 128m x 128m district)
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field                                                           |
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | int16_t  tx, ty (tile grid coordinates)                         |
| 0x04 | 10 B   | uint16_t layerBlock[5] (pool handle or 0xFFFFu if empty)        |
| 0x0E |  2 B   | uint16_t activeLayerMask (bit i set iff layerBlock[i] valid)    |
| 0x10 | 32 B   | uint64_t walkableBits[4] (256-bit exact cell walkability mask)  |
| 0x30 |  4 B   | uint32_t searchMassSum (sum of uint16_t Bayesian weights)       |
| 0x34 |  2 B   | uint16_t searchMaxCell (peak cell weight in tile)               |
| 0x36 |  2 B   | uint16_t pad                                                    |
+------+--------+-----------------------------------------------------------------+

LayerTileBlock (sizeof == 512 B, alignas(16), 4 Apple Silicon cache lines)
+------+--------+-----------------------------------------------------------------+
| 0x00 | 512 B  | uint16_t cells[256] (row-major 16x16 Q16 [0..65535])            |
+------+--------+-----------------------------------------------------------------+
```

#### Five Composable Layers (`InfluenceLayer`)
| Enum | Index | Default Decay (`s⁻¹`) | Semantics |
|---|---|---|---|
| `InfluenceLayer::Threat` | `0` | `0.25` | Enemy danger / combat heat (`stampRadial`) |
| `InfluenceLayer::LineOfFire` | `1` | `1.20` | Active firing lanes (`stampLineOfFire` capsule corridor) |
| `InfluenceLayer::AcousticResonance` | `2` | `0.85` | Recent gunshot / explosion sound heat (`stampRadial`) |
| `InfluenceLayer::WeatherHazard` | `3` | `0.15` | Flood, fire, lightning, or exposure hazard zones (`stampRadial`) |
| `InfluenceLayer::BayesianSearchProbability` | `4` | *(mass-conserving)* | Normalized posterior $P(\text{target in cell} \mid \text{cleared cones})$, $\sum P = 1.0$ |

- **`stampRadial(layer, centerM, radiusM, strength01, additive=false)`:** Stamps linear falloff `strength01 * (1 - d / radiusM)` quantized to `Q16`, taking either `max(cell, val)` or saturating `min(65535, cell + val)`.
- **`stampLineOfFire(fromM, toM, corridorHalfWidthM, strength01)`:** Projects every cell center onto the 2D segment `[fromM, toM]`, stamping linear cross-corridor falloff `strength01 * (1 - d_perp / halfWidth)` via `max`.
- **`sampleLayer(layer, worldPosM)` / `sampleComposite(worldPosM, InfluenceLayerWeights)`:** Returns `raw / 65535.0f` for standard layers and exact normalized probability `raw / totalSearchMass_` for `BayesianSearchProbability`.
- **Walkability Authoring:** Call `setAllWalkable(bool)`, `setCellWalkable(gx, gy, bool)`, `setWalkableRect(minM, maxM, bool)`, or `syncWalkabilityFromNavMesh(const engine::navigation::NavMeshWorld&)` so diffusion strictly respects architectural walls and obstacles.

### 2.2 Bayesian Unseen-Target Search Lifecycle & Flux-Conserving Neumann Diffusion

```mermaid
stateDiagram-v2
    [*] --> Dormant : "totalSearchMass == 0 (0 search blocks allocated)"
    Dormant --> Seeded : "seedBayesianSearch(LKP, vel, radius, coneHalf) -> BayesianSearchSeededEvent (sum P == 1.0)"
    Seeded --> Diffusing : "tick(dt): Neumann diffusion on walkable cells (zero wall leakage, mass conserved == 1.0)"
    Diffusing --> Diffusing : "rescaleSearchPrecisionIfNeeded() (keeps peak in [12288..57344] -> 40960)"
    Diffusing --> Carving : "carveVisionFrustum(eye, fwd, range, halfAngle, los) -> swept visible cells = 0, Bayes renormalize"
    Carving --> Diffusing : "remainingMass > 0 (unswept hiding spots spike!)"
    Carving --> Dormant : "All mass swept (totalSearchMass == 0, blocks auto-reclaimed) OR target re-acquired"
```

```mermaid
sequenceDiagram
    participant Perc as PerceptionSystem
    participant Dist as InfluenceMapDistrict
    participant Bus as EventBus
    participant Sq as 4-Agent Search Squad

    Perc->>Dist: Target breaks LOS at LKP (56, 64) moving (-4, 0) m/s
    Dist->>Dist: seedBayesianSearch(): Gaussian + forward velocity cone (walkable only)
    Dist->>Bus: publish(BayesianSearchSeededEvent{ targetId, LKP, vel, seededCells })

    loop Each Sim Tick (2.24 us)
        Dist->>Dist: tick(dt): 18x20 L1D halo stencil + 4-wide NEON Neumann flux across walkable neighbors
        Note over Dist: Zero flux across walkable==0 walls, sum(P) == 1.0 conserved!
    end

    Sq->>Dist: Agent 1 sweeps South (-Y) via carveVisionFrustum(eye, fwd, 26m, 0.9rad, los)
    Dist->>Dist: 4-wide NEON cone test + optional LOS wall check -> zero swept cells + rescale peak=40960
    Dist->>Bus: publish(SearchSectorClearedEvent{ observerId=11, cellsCleared, carvedMass, remainingMass })
    Note over Dist: Bayes renormalization automatically boosts probability in unswept North hiding spots!

    loop Agents 1..4 (Squad Deconfliction via 64-bit claimedMask)
        Sq->>Dist: findHighestProbabilitySearchTarget(agentPos, squadClaimedMask)
        Dist-->>Sq: Best unclaimed 4x4-cell sector (8m x 8m) + sectorBit
        Sq->>Sq: squadClaimedMask |= res.claimedBitMask
    end
```

#### Exact Mathematical Kernels Inside `InfluenceMapDistrict`
1. **Velocity-Biased Seeding (`seedBayesianSearch`):** Over walkable cells within `coneReach = radius + min(12.0, velSpeed * 1.5)`, computes isotropic Gaussian $w = \exp(-0.5 d^2 / (0.65 r)^2)$. When `velSpeed > 0.25 m/s`, cells inside the velocity cone ($\cos\alpha \ge \cos\theta_{\text{cone}}$) receive a forward-shifted anisotropic Gaussian multiplied by `coneBoost = 1 + 1.4 * (cosA - cosCone) / max(0.05, 1 - cosCone)`, while cells outside the cone beyond `radius` are zeroed (`0.35×` inside `radius`). Always guarantees at least the LKP cell receives `40960` if walkable, then rescales peak to `40960`.
2. **Flux-Conserving Neumann Diffusion (`diffuseSearchTile`):** Computes dimensionless diffusion rate $\alpha = \text{clamp}((\text{searchTargetSpeedMps} \cdot \Delta t) / \text{cellSizeM},\ 0,\ \text{searchDiffusionMaxAlpha})$ and per-neighbor coefficient $\beta = \alpha / 4 \le 0.20$ (strictly satisfying the 2D explicit 5-point CFL stability bound $\beta \le 0.25$). Copies the `16×16` interior plus 4 adjacent 1-cell border strips into a stack-allocated **`18 × 20` L1D halo buffer (`2.88 KiB`, `0` heap allocs)** and updates 4 cells per NEON vector:
   $$u'_{i,j} = w_{i,j} \cdot \left(u_{i,j} + \beta \sum_{(a,b) \in N_4(i,j)} w_{a,b} \cdot (u_{a,b} - u_{i,j})\right)$$
   Because every wall boundary has $w = 0$, the cross-boundary flux term $w_{i,j} w_{a,b} (u_{a,b} - u_{i,j})$ is identically zero and anti-symmetric for every walkable pair—guaranteeing **exact probability mass conservation** and **zero wall leakage**. Active tiles (plus their 4 neighbors) are diffused in parallel into `scratchBlocks_` and committed in deterministic tile order (`1T == 18T` exact).
3. **Precision Auto-Rescaling (`rescaleSearchPrecisionIfNeeded`):** Whenever `globalSearchMax_` drops below `12288` or rises above `57344` (or after carving), rescales all active search blocks via NEON so the peak sits at `40960`, preserving high Q16 dynamic range across hundreds of diffusion/carve cycles without altering relative probabilities $u_k / \sum u$.
4. **4-Wide NEON Vision Carving (`carveVisionFrustum`):** Handles both acute cones ($\cos\theta \ge 0$) and wide obtuse cones ($\cos\theta < 0$), tests optional `InfluenceLosCallback` per non-zero candidate cell (so walls protect hiding spots behind them!), zeros cleared cells, renormalizes, and emits `SearchSectorClearedEvent`.
5. **64-Sector Squad Search Deconfliction (`findHighestProbabilitySearchTarget`):** Maps global cells into `4 × 4`-cell tactical sectors (`8 m × 8 m` at default `2 m` cell size) wrapped onto an `8 × 8` = `64`-bit mask (`secBit = ((gy >> 2) & 7) << 3 | ((gx >> 2) & 7)`). Ranks each candidate by `score = prob / (1 + dist * distancePenaltyPerM)`, returning `bestUnclaimed` whenever any unclaimed sector holds positive mass, falling back to `bestAny` only when all probability sits inside claimed sectors.

### 2.3 Opt-In ECS Components & `influence_map_config.json` Reference

- **`InfluenceEmitterComponent` (`24 B`, `TraitsList<InfluenceEmitterTrait>`, `Handles = Messages<QueryInfluenceContributionMsg>`):** `{ float posRaw[3], float radiusM=6.f, float strength01=1.f, InfluenceLayer layer=Threat, uint8_t additive=0, enabled=1, pad }`.
- **`SearchSectorClaimComponent` (`24 B`, `TraitsList<BayesianSearcherTrait>`):** `{ uint64_t claimedBitMask, float targetPosRaw[3], uint8_t sectorBit, active, uint16_t pad }`.
- **Registration & Pure Effect:** `registerInfluenceMapComponents(Registry&)` (`InfluenceEmitterComponent` prio `10`, `SearchSectorClaimComponent` prio `15`); `sampleInfluenceEffect(worldPosM, layer)` returns `fx::Effect<float, fx::Never, InfluenceQueryServices>`.

#### `Engine/Config/AI/influence_map_config.json` (`InfluenceMapConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `tiles_x` | `tilesX` | `4` | `[1, 256]` | Horizontal `16×16` tile count (`4 × 16 × 2 m = 128 m`). |
| `tiles_y` | `tilesY` | `4` | `[1, 256]` | Vertical `16×16` tile count (`128 m`). |
| `cell_size_m` | `cellSizeM` | `2.0` | `[0.25, 64.0]` | Cell edge length in meters. |
| `max_active_layer_blocks` | `maxActiveLayerBlocks` | `80` | `[1, 65536]` | Fixed pool of `512 B` sparse layer blocks (`4×4×5 = 80`). |
| `max_scratch_blocks` | `maxScratchBlocks` | `16` | `[1, 16384]` | Double-buffer diffusion scratch blocks (`4×4 = 16`). |
| `threat_decay_per_sec` | `threatDecayPerSec` | `0.25` | `[0.0, 30.0]` | Exponential decay rate $\lambda$ for `Threat`. |
| `line_of_fire_decay_per_sec` | `lineOfFireDecayPerSec` | `1.20` | `[0.0, 30.0]` | Exponential decay rate $\lambda$ for `LineOfFire`. |
| `acoustic_decay_per_sec` | `acousticDecayPerSec` | `0.85` | `[0.0, 30.0]` | Exponential decay rate $\lambda$ for `AcousticResonance`. |
| `weather_decay_per_sec` | `weatherDecayPerSec` | `0.15` | `[0.0, 30.0]` | Exponential decay rate $\lambda$ for `WeatherHazard`. |
| `search_target_speed_mps` | `searchTargetSpeedMps` | `4.2` | `[0.1, 100.0]` | Assumed unseen target travel speed driving diffusion $\alpha$. |
| `search_diffusion_max_alpha` | `searchDiffusionMaxAlpha` | `0.72` | `[0.05, 0.80]` | CFL stability cap ($\beta = \alpha/4 \le 0.20 < 0.25$). |
| `search_default_claim_penalty_per_m` | `searchDefaultClaimPenaltyPerM` | `0.025` | `[0.0, 2.0]` | Default distance denominator penalty in `findHighestProbabilitySearchTarget`. |
| `search_velocity_cone_half_angle_rad` | `searchVelocityConeHalfAngleRad` | `0.65` | `[0.05, π]` | Default velocity-cone half-angle (`~37.2°`) in `seedBayesianSearch`. |
| `parallel_min_active_tiles` | `parallelMinActiveTiles` | `24` | `[1, 65536]` | Active diffusion tile threshold for `allCoreTeam()` dispatch. |

---

## 3. `UtilityAdaptiveAI` — NEON Response Curves, Hysteresis & 64 B `OpponentHabitModel`

**Header:** `OrraMetal/Engine/AI/UtilityAdaptiveAI.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/utility_adaptive_ai_config.json` (Registry key: `"AI/UtilityAdaptiveAI"`)

`UtilityAdaptiveAI` pairs an infinite-axis **4-wide ARM64 NEON response-curve utility scorer** (`24 B` `UtilitySelectorState`) with a compact **`64 B` fairness-bounded `OpponentHabitModel`** that reads only *observed* player habits—never controller inputs—to produce organic, readable boss/enemy counterplay.

### 3.1 Six Composable `ResponseCurve` Types & 4-Wide ARM64 NEON Exactness

Every `ResponseCurve` (`sizeof == 52 B`, trivially copyable) maps a clamped input $x_c = \text{clamp}_{01}(x)$ to a clamped output $y \in [0, 1]$ (returning `0` on non-finite results):

| `ResponseCurveKind` | Factory Helper | Exact Equation (Clamped to `[0, 1]`) | NEON 4-Wide Fast Path (`evalResponseCurveNeon4`) |
|---|---|---|---|
| `Linear` (`0`) | `ResponseCurve::linear(m, x0, b)` | $m(x_c - x_0) + b$ | Single `vfmaq_f32` |
| `Quadratic` (`1`) | `ResponseCurve::quadratic(m, k, x0, b)` | $m \cdot \text{clamp}_{01}(x_c - x_0)^{\max(0.05, k)} + b$ | Fast multiply for $k \in \{2, 3\}$, `vsqrtq_f32` for $k=0.5$, else `neonFastExp4(k * neonFastLog4(t))` |
| `Logistic` (`2`) | `ResponseCurve::logistic(steep, mid, b)` | $b + \frac{1}{1 + \exp(\text{clamp}(-m(x_c - x_0), -40, 40))}$ | Range-reduced `neonFastExp4` (`< 1e-6` rel err on `[-20, 20]`) |
| `Logit` (`3`) | `ResponseCurve::logit(scale, x0, b)` | $0.5 + b + m \cdot \ln\!\left(\frac{t}{1 - t}\right)$, $t = \text{clamp}(x_c - x_0, 0.001, 0.999)$ | Range-reduced `neonFastLog4` (`< 2e-6` err, degree-7 odd poly) |
| `Inverse` (`4`) | `ResponseCurve::inverse(m, k, x0, b)` | $b + \frac{m}{1 + \max(0, k) \cdot \max(0, x_c - x_0)}$ | Single `vfmaq_f32` + `vdivq_f32` |
| `Piecewise` (`5`) | `ResponseCurve::piecewise(kx[4], ky[4])` | 3-segment piecewise linear interpolation across 4 knots | Branchless `vbslq_f32` blend across all 3 segments |

Batch helpers: `evaluateCurve4(curve, inX[4], outY[4])` evaluates one curve across 4 inputs in one NEON call (verified `< 2e-4` vs scalar reference across all 6 curve types), and `UtilityScorer::scoreActionBatch4(action, ctx4[4], outScores[4], counterMods)` scores one action across 4 distinct agent contexts simultaneously.

### 3.2 Geometric-Mean Compensation, Hard 0-Veto & Anti-Thrash Hysteresis

#### Removing the Dimensional Product Penalty
Naively multiplying $k$ considerations in $[0, 1]$ unfairly penalizes rich multi-axis actions (e.g., `0.8^4 = 0.4096` vs a single-axis `0.8^1 = 0.80`). `UtilityScorer::applyGeometricCompensation(rawProduct, k)` removes the $(1 - 1/k)$ dimensional drag cleanly:

$$\text{exponent} = 1 - s \cdot \left(1 - \frac{1}{k}\right), \qquad S_{\text{comp}} = p^{\text{exponent}}$$

where $s = \text{cfg.compensationStrength} \in [0, 1]$ (default `1.0`). At $s = 1.0$, $S_{\text{comp}} = p^{1/k}$ (exact geometric mean):
- A 4-axis action with all inputs at `0.80` scores `0.80`—identical to a 1-axis action at `0.80`.
- For $k = 1$, $\text{exponent} = 1.0$ (exact identity).
- Any single consideration evaluating `<= 0.0f` **immediately short-circuits and returns `0.0f` (hard veto)** regardless of compensation!
- Final action score: $S_{\text{raw}} = S_{\text{comp}} \cdot \text{baseWeight} \cdot \text{counterModifierMultiplier}(\text{counterTag}, \text{counterMods})$.

#### Anti-Thrash Selection State Machine (`UtilityScorer::selectAction`)

```mermaid
stateDiagram-v2
    [*] --> Idle : "currentActionId == 0xFFFF"
    Idle --> Holding : "Best action raw > 0 -> commit action & goal, holdElapsedSec = 0, emit UtilityGoalChangedEvent"

    Holding --> Holding : "Current raw > 0 AND (holdElapsedSec < minHold (0.45s) OR bestScore - curEffective < switchMargin (0.05))"
    Note right of Holding
        curEffective = curRaw
          + hysteresis (default +0.08)
          + momentum (+0.12 * exp(-holdElapsed / 1.5s))
    end note

    Holding --> Switched : "Current raw == 0 (Hard Veto!) OR (holdElapsedSec >= minHold AND bestScore - curEffective >= switchMargin)"
    Switched --> Holding : "Update currentActionId & currentHtnGoalId, holdElapsedSec = 0, switchCount++, publish UtilityGoalChangedEvent"
```

#### Lifted Dynamic Utility Capacities & HTN WorldState Goal Bridge
- **Inline Defaults:** `kMaxUtilityAxes = 32` (`UtilityAxisContext` = `128 B` = 1 cache line), `kMaxConsiderationsPerAction = 8`, `kMaxUtilityActionsPerSet = 16`.
- **Lifted Config Overrides:** Call `def.configureLimits(cfg)` (`maxConsiderations <= 64`, `maxAxes <= 1024`), `set.configureLimits(cfg)` (`maxActions <= 512`), and construct `DynamicUtilityAxisContext(cfg)` (`std::vector<float>` pre-sized once). Overflow items live in `extraConsiderations` / `extraActions` and are evaluated via `selectAction(set, dynCtx, state, dt, ...)` with **`0` steady-state heap allocations**.
- **HTN Goal Bridge:** `UtilityScorer::syncGoalToHtnWorldState(ws, agentId, dec, rels)` retracts prior `rels.activeGoal` (`30`, arity 3) facts for `agentId` and asserts `(agentId, dec.htnGoalId, scorePermille)` with `0` heap allocations.

### 3.3 Exact 64-Byte `OpponentHabitModel` (Fairness-Bounded Adaptation, Zero Input-Reading)

Two complete `OpponentHabitModel` instances pack side-by-side into ONE Apple Silicon `128 B` cache line:

```text
OpponentHabitModel (sizeof == 64 B, trivially copyable; 2 models per 128 B cache line!)
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field & Default                                                 |
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | uint32_t encounterId = 0                                        |
| 0x04 |  4 B   | uint32_t observationCount = 0                                   |
| 0x08 |  4 B   | float    encounterTimeSec = 0.0f                                |
| 0x0C |  4 B   | float    timeSinceLastObsSec = 0.0f                             |
| 0x10 |  4 B   | float    dodgeLeftEma = 0.5f      (0.0=Right, 0.5=Neutral, 1=L) |
| 0x14 |  4 B   | float    dodgeActivityEma = 0.0f  ([0..1])                      |
| 0x18 |  4 B   | float    parrySpamEma = 0.0f      ([0..1])                      |
| 0x1C |  4 B   | float    parryEarlyBiasEma = 0.5f (0.5=Neutral, 1.0=Early bait) |
| 0x20 |  4 B   | float    healRateEma = 0.0f       ([0..1])                      |
| 0x24 |  4 B   | float    healDistMEma = 6.0f      (learned heal trigger dist m) |
| 0x28 |  4 B   | float    rangedSpamEma = 0.0f     ([0..1])                      |
| 0x2C |  4 B   | float    highGroundCampEma = 0.0f ([0..1])                      |
| 0x30 |  4 B   | float    guardHeavyEma = 0.0f     ([0..1])                      |
| 0x34 |  4 B   | float    meleeAggressionEma = 0.0f ([0..1])                     |
| 0x38 |  4 B   | float    confidence01 = 0.0f      (ramps obs 3..10, decays)     |
| 0x3C |  4 B   | uint16_t dodgeSamples = 0; uint16_t parrySamples = 0            |
+------+--------+-----------------------------------------------------------------+
```

#### EMA Observation Rules, Fairness Caps & Decay
1. **Strict Observation-Only Input (`observeAction(ObservedPlayerAction, distanceM, cfg)`):** Supports 10 observed action categories (`DodgeLeft`, `DodgeRight`, `DodgeBack`, `ParryEarly`, `ParryReactive`, `HealUse`, `RangedAttack`, `HighGroundHold`, `GuardHold`, `MeleeRush`). Every observation attenuates all 7 frequency EMAs by `1 - α` (`α = habit_ema_alpha = 0.22`) before reinforcing the observed habit by `+α`. Directional EMAs blend toward their target (`DodgeLeft → 1.0`, `DodgeRight → 0.0`, `DodgeBack → 0.5`; `ParryEarly → 1.0`, `ParryReactive → 0.35`; `HealUse → clamp(distanceM, 0.5, 30.0)`).
2. **Minimum Observation Warmup:** While `observationCount < min_observations_for_adaptation` (`3`), `confidence01 == 0.0f` and ALL counter modifiers remain strictly neutral—preventing unfair psychic reads on the first 1–2 exchanges. Between `3` and `full_confidence_observations` (`10`), `confidence01` ramps linearly to `1.0`.
3. **Hard Fairness Ceilings (`computeCounterModifiers(cfg)`):** Global adaptation scale is `adaptScale = clamp(confidence01 * maxGlobalAdaptationCap, 0, 0.65)`. Every output counter modifier is clamped strictly to its JSON ceiling even after 200+ consecutive spam observations:
   - `feintRate` $\le$ `max_feint_rate` (`0.45`): `adaptScale * maxFeint * (0.65 * clamp01(1.4 * parrySpam) + 0.35 * clamp01(2 * (parryEarly - 0.5)))`
   - `delayedSwingMixupProb` $\le$ `max_delayed_swing_prob` (`0.40`): `adaptScale * maxDelay * (0.45 * parryThreat + 0.55 * earlyBias)`
   - `flankLeftWeight` / `flankRightWeight` $= 1.0 \pm \Delta$, $|\Delta| \le$ `max_flank_bias` (`0.35`): $\Delta = \text{clamp}(\text{adaptScale} \cdot \text{maxFlank} \cdot 2(\text{dodgeLeft} - 0.5) \cdot \text{clamp}_{01}(1.5 \cdot \text{dodgeActivity}), -\text{max}, +\text{max})$
   - `guardBreakPriority` $\le$ `max_guard_break_bonus` (`0.45`), `healPunishBonus` $\le$ `max_heal_punish_bonus` (`0.40`), `antiRangedPressureBonus` $\le$ `max_anti_ranged_bonus` (`0.40`), `highGroundFlushBonus` $\le$ `max_high_ground_flush_bonus` (`0.40`).
   - Wired directly into `UtilityScorer` via `UtilityActionDef::counterTag` (`UtilityCounterTag::{None, Feint, DelayedSwing, FlankLeft, FlankRight, GuardBreak, HealPunish, AntiRanged, HighGroundFlush}`).
4. **Temporal Decay & Encounter Reset:** `tickDecay(dtSec, cfg)` exponentially relaxes all EMAs and `confidence01` back toward neutral baselines at rate $k = e^{-\text{habitDecayRatePerSec}\cdot\Delta t}$ (`0.03 s⁻¹`). `resetForNewEncounter(newId, carryOverFraction)` resets cleanly to neutral (or optional clamped `carryOverFraction <= 0.35` for multi-phase boss fights).

### 3.4 Opt-In ECS Components & `utility_adaptive_ai_config.json` Reference

- **`UtilityBrainComponent` (`32 B`, `TraitsList<UtilityBrainTrait>`, `Handles = Messages<SelectUtilityGoalMsg>`):** Wraps `UtilitySelectorState` (`24 B`) + `actionSetId` + `enabled`.
- **`OpponentModelComponent` (`64 B`, `TraitsList<OpponentAdaptiveTrait>`):** Wraps `OpponentHabitModel`.
- **Events (`UtilityScorer::registerEvents(bus)`):** `UtilityGoalChangedEvent` (`kRingCapacity = 256u`), `OpponentAdaptationEvent` (`kRingCapacity = 128u`).
- **Pure Effect:** `evaluateOpponentCountersEffect(model, cfg)`.

#### `Engine/Config/AI/utility_adaptive_ai_config.json` (`UtilityAdaptiveAiConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `compensation_strength` | `compensationStrength` | `1.0` | `[0.0, 1.0]` | Geometric-mean exponent blend (`1.0` = exact $p^{1/k}$). |
| `default_hysteresis_bonus` | `defaultHysteresisBonus` | `0.08` | `[0.0, 1.0]` | Sticky score bonus on active action (overridable per action). |
| `default_momentum_bonus` | `defaultMomentumBonus` | `0.12` | `[0.0, 1.0]` | Decaying initial commitment bonus on action switch. |
| `default_momentum_decay_sec` | `defaultMomentumDecaySec` | `1.5` | `[0.05, 30.0]` | Exponential decay time constant for momentum bonus. |
| `default_min_action_hold_sec` | `defaultMinActionHoldSec` | `0.45` | `[0.0, 10.0]` | Minimum hold duration (bypassed only by hard 0-veto). |
| `switch_threshold_margin` | `switchThresholdMargin` | `0.05` | `[0.0, 0.5]` | Required lead over `curEffective` to trigger switch. |
| `parallel_min_agents` | `parallelMinAgents` | `64` | `[1, 65536]` | Caller-governed batch parallel dispatch threshold. |
| `habit_ema_alpha` | `habitEmaAlpha` | `0.22` | `[0.01, 0.75]` | Exponential moving average learning rate per observation. |
| `habit_decay_rate_per_sec` | `habitDecayRatePerSec` | `0.03` | `[0.0, 2.0]` | Idle decay rate relaxing habits back toward neutral. |
| `min_observations_for_adaptation` | `minObservationsForAdaptation` | `3` | `[1, 10000]` | Observations required before adaptation leaves `0.0`. |
| `full_confidence_observations` | `fullConfidenceObservations` | `10` | `[minObs, 100000]` | Enforced `>= min_observations_for_adaptation`. |
| `max_global_adaptation_cap` | `maxGlobalAdaptationCap` | `0.65` | `[0.0, 0.85]` | Master fairness ceiling multiplying all counter outputs. |
| `max_feint_rate` | `maxFeintRate` | `0.45` | `[0.0, 0.75]` | Hard ceiling on parry-baiting feint boost. |
| `max_delayed_swing_prob` | `maxDelayedSwingProb` | `0.40` | `[0.0, 0.75]` | Hard ceiling on delayed-swing mixup probability. |
| `max_flank_bias` | `maxFlankBias` | `0.35` | `[0.0, 0.75]` | Hard symmetric `±` cap on left/right flank weights (`[0.65, 1.35]`). |
| `max_guard_break_bonus` | `maxGuardBreakBonus` | `0.45` | `[0.0, 0.75]` | Hard cap on anti-turtle guard-break bonus. |
| `max_heal_punish_bonus` | `maxHealPunishBonus` | `0.40` | `[0.0, 0.75]` | Hard cap on heal-punish rush bonus. |
| `max_anti_ranged_bonus` | `maxAntiRangedBonus` | `0.40` | `[0.0, 0.75]` | Hard cap on anti-ranged gap-close bonus. |
| `max_high_ground_flush_bonus` | `maxHighGroundFlushBonus` | `0.40` | `[0.0, 0.75]` | Hard cap on high-ground flushing bonus. |
| `max_utility_axes` | `maxUtilityAxes` | `32` | `[4, 1024]` | Optional key; sets `DynamicUtilityAxisContext` & `UtilityActionDef` axis ceiling. |
| `max_considerations_per_action` | `maxConsiderationsPerAction` | `8` | `[1, 64]` | Optional key; `> 8` spills to `extraConsiderations`. |
| `max_utility_actions_per_set` | `maxUtilityActionsPerSet` | `16` | `[1, 512]` | Optional key; `> 16` spills to `extraActions`. |

---
## 4. `TacticalLookaheadPlanner` — Bounded Zero-Alloc 2–4 Ply MCTS & Alpha-Beta

**Header:** `OrraMetal/Engine/AI/TacticalLookahead.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/tactical_lookahead_config.json` (Registry key: `"AI/TacticalLookahead"`)

`TacticalLookaheadPlanner` discovers genuine **emergent multi-step tactical sequences**—such as *BreachCover → Punish Exposed Target*, *FeintHeavy → Bait Parry → Punish Whiffed Recovery*, and *FlankManeuver → Bypass Indestructible Frontal Cover*—without hand-scripting combinatorial rules. On M5 Max, 16 root-parallel MCTS trees run across `allCoreTeam()` in **`8.35 µs`** (`< 100 µs` budget) inside stack-allocated **`8 KiB` node pools** (`32 B/MctsNode` = `4` nodes per 128 B cache line, **`32×` smaller** than UE 5.9's `256 KiB` pool) with **`0` heap allocations** and **100% bitwise `1T == 18T` determinism**.

### 4.1 32-Byte `MctsNode`, Fixed Stack Pool & `AbstractEncounterState`

```text
MctsNode (sizeof == 32 B, trivially copyable; 4 nodes per 128 B Apple Silicon cache line!)
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field                                                           |
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | float    totalValue (cumulative discounted rollout sum)         |
| 0x04 |  4 B   | float    bestValue  (best rollout seen, init -1e9f)             |
| 0x08 |  4 B   | float    priorScore (optional policy/heuristic prior bias)      |
| 0x0C |  4 B   | uint32_t visits     (visit counter)                             |
| 0x10 |  2 B   | uint16_t parentIdx      (0xFFFF = root)                         |
| 0x12 |  2 B   | uint16_t firstChildIdx  (intrusive linked child list head)      |
| 0x14 |  2 B   | uint16_t nextSiblingIdx (intrusive sibling pointer)             |
| 0x16 |  2 B   | uint16_t untriedMask    (bitmask of unexpanded legal actions)   |
| 0x18 |  1 B   | uint8_t  actionTaken    (TacticalAction or OpponentReplyAction) |
| 0x19 |  1 B   | uint8_t  depth          (ply depth)                             |
| 0x1A |  1 B   | uint8_t  actorSide      (0 = AI maximizer, 1 = Opp minimizer)   |
| 0x1B |  1 B   | uint8_t  flags          (bit 0: kFlagTerminal, bit 1: Expanded) |
| 0x1C |  4 B   | uint32_t pad                                                    |
+------+--------+-----------------------------------------------------------------+
```

- **Default Stack Pool (`FixedNodePool`):** `std::array<MctsNode, 256> nodes` + `uint16_t count` = **`8,196 B` (`8.0 KiB`)** allocated directly on each worker thread's stack when `max_mcts_nodes_per_root <= 256` and `root_parallel_trees <= 32`.
- **Lifted Overflow Pools (`DynamicNodePoolView`):** When configured with `root_parallel_trees > 32` (up to `256`) or `max_mcts_nodes_per_root > 256` (up to `32,768`), the constructor pre-allocates `extRootSlots_` and `extNodePools_` once so steady-state `planMcts()` still executes **`0` heap allocations**.

#### Abstract Encounter Mechanics (`AbstractEncounterState`)
Compact trivially-copyable simulation snapshot (`kMaxAbstractUnits = 8`, `kMaxAbstractCovers = 4`, `meleeTokens`, `heavyTokens`, `turnSide`, `ply`):
- **Flank Factor:** $\text{flank} = 0.5(1 - \cos(\angle(\text{attacker} - \text{defender},\ \text{defenderFwd}))) \in [0, 1]$ (`0.0` frontal, `0.5` `90°` flank, `1.0` `180°` backstab).
- **Cover Protection (`hasActiveCoverProtection`):** Active only when `cover.intact`, `flank < 0.65f` (flanks beyond `~105°` bypass frontal cover completely!), and cover normal alignment toward attacker `>= 0.25f`. Mitigation $= \text{clamp}(\text{protection01} \cdot (1 - 0.5 \cdot \text{flank}),\ 0,\ 0.95)$.
- **Eight AI `TacticalAction`s (each advancing cooldowns by `0.75 s`, regenerating `+0.045` stamina):**

| `TacticalAction` | Legality Gate | Setup / Combat Mechanics | Why Multi-Ply Discovers It |
|---|---|---|---|
| `DirectStrike` (`0`) | `stamina >= 0.14` & melee token | `-0.15` stam. If opp parry-ready (`flank < 0.55`), AI parried (`-0.25` posture, `-0.14` HP); else deals `0.24 * exposeMult * guardMult * (1 - coverMit)`. | Greedy 1-ply trap into intact cover or parry! |
| `HeavyStrike` (`1`) | `stamina >= 0.28`, `heavyCd <= 0.01`, heavy token | `-0.28` stam, `2.0 s` cd. Parried if opp parry-ready (`-0.35` posture, `-0.22` HP); else `0.38 * exposeMult * (guard ? 0.75 : 1) * (1 - coverMit)`. | Strongest punish **after** Breach/Feint/Flank! |
| `BreachCover` (`2`) | `stamina >= 0.18`, `breachCd <= 0.01`, opp cover intact & destructible | `-0.22` stam, `2.5 s` cd. Deals **`0` direct HP**, destroys cover (`intact = 0`), sets `opp.exposedRecovery = true` (`1.75×` next-ply damage!). | Invisible to greedy 1-ply; #1 choice at 3-ply vs destructible cover! |
| `FlankManeuver` (`3`) | `stamina >= 0.20` | `-0.20` stam. Orbits `+2.25 rad` (`~129°`) around opp facing at `clamp(d, 2.2, 4.5) m`, bypassing frontal cover & guard (`flank >= 0.65`). | #1 choice at 3-ply vs **indestructible** cover! |
| `FeintHeavy` (`4`) | `stamina >= 0.12` | `-0.12` stam. Deals **`0` direct HP**, sets `ai.feintActive`; if opp `parryReady`, strips parry & sets `opp.exposedRecovery = true`! | Invisible to greedy 1-ply; #1 choice at 3-ply vs parry-ready duelist! |
| `TakeCover` (`5`) | Free intact cover slot exists | `+0.12` stam, `+0.15` posture, snaps `0.7 m` behind cover normal. | Defensive recovery when low HP/stamina. |
| `FlushAdvance` (`6`) | `stamina >= 0.18` & melee token | `-0.22` stam, closes up to `3.0 m`. Devastating vs exposed (`0.52` HP) or flanked (`0.34 + 0.22*flank`), bounces off intact cover (`-0.08` AI HP chip). | High-payoff Ply-3 finisher after `BreachCover` / `FeintHeavy`! |
| `RecoverStamina` (`7`) | Always legal | `+0.32` stam, `+0.22` posture, sets `ai.guarding = true`. | Prevents stamina deadlock. |

- **Four Adversarial `OpponentReplyAction`s:** `HoldCover` (`+0.18` stam, `+0.15` posture, guard + `0.09` safe chip), `ParryAttempt` (`-0.10` stam; whiffs into `exposedRecovery` + `-0.20` posture if `ai.feintActive`, else arms `parryReady`), `CounterAttack` (`-0.16` stam, `0.18` HP dmg), `Reposition` (turns toward AI, `+0.08` stam).
- **Static Heuristic (`evaluateState`):**
  $$V(s) = w_{\text{hp}}(\text{hp}_{\text{ai}} - \text{hp}_{\text{opp}}) + w_{\text{pos}}(\text{pos}_{\text{ai}} - \text{pos}_{\text{opp}}) + w_{\text{stam}}(\text{stam}_{\text{ai}} - \text{stam}_{\text{opp}}) + w_{\text{cov}}(\text{mit}_{\text{ai}} - \text{mit}_{\text{opp}}) + w_{\text{flank}} \cdot \text{flank} \pm B_{\text{kill}}$$

### 4.2 Emergent Multi-Ply Decision Tree vs. Greedy 1-Ply Trap

```mermaid
flowchart TD
    Root["Encounter Situation (AI Turn, Ply 0)"] --> S1{"Opponent behind high cover?"}
    S1 -- "Yes, destructible=1" --> G1["1-Ply Greedy: DirectStrike (tiny chip) — BreachCover scores 0 dmg!"]
    S1 -- "Yes, destructible=1" --> M1["3-Ply MCTS / Alpha-Beta: Ply 1: BreachCover (0 dmg, exposes) — Ply 2: Opp Reposition/Counter — Ply 3: FlushAdvance / HeavyStrike (1.75x!)"]
    S1 -- "Yes, destructible=0 (Negative Control)" --> M2["3-Ply MCTS / Alpha-Beta: BreachCover illegal -> Pivots to — Ply 1: FlankManeuver (+129 deg) — Ply 3: Unmitigated flank punish!"]

    S1 -- "No Cover" --> S2{"Opponent has kFlagParryReady?"}
    S2 -- "Yes" --> G2["1-Ply Greedy: DirectStrike -> PARRIED (-0.14 HP, -0.25 posture)!"]
    S2 -- "Yes" --> M3["3-Ply MCTS / Alpha-Beta: Ply 1: FeintHeavy (baits parry whiff) — Ply 2: Opp locked in exposedRecovery — Ply 3: FlushAdvance (0.52 HP punish!)"]
    S2 -- "No (Open)" --> Direct["DirectStrike / HeavyStrike / — FlushAdvance immediately optimal"]
```

### 4.3 Root-Parallel Deterministic MCTS Sequence (`1T == 18T` Exact)

```mermaid
sequenceDiagram
    participant Caller as Boss / TacticalLookaheadComponent
    participant Plan as TacticalLookaheadPlanner::planMcts
    participant Team as 18-Core allCoreTeam()
    participant Pool as 8 KiB Stack FixedNodePool (per root)

    Caller->>Plan: planMcts(rootState, seed, maxThreads, plyOverride, &bus)
    Plan->>Team: parallelForDeterministic(effRoots = 16)
    loop Each Root Tree rIdx in [0..15] (Independent Stack Pool!)
        Note over Team,Pool: rSeed = seed ^ ((rIdx + 1) * 0x9E3779B97F4A7C15) — SplitMix64 PRNG -> zero cross-thread state!
        loop iterationsPerRoot = 40
            Team->>Pool: 1. Selection: Adversarial UCB1 q = (actorSide==0 ? meanValue : -meanValue) ucb = q + C*sqrt(ln(N)/n) + w_prior*prior/(1+n)
            Team->>Pool: 2. Expansion: Pop untried bit (lowest bit at root, RNG deeper)
            Team->>Team: 3. Rollout: Random legal AI / 2:1 HoldCover-biased Opp until maxPly — Return evaluateState(sim) * gamma^steps
            Team->>Pool: 4. Backprop: Walk parentIdx -> visits++, totalValue += val
        end
        Pool-->>Plan: Write RootAggregateSlot{ visits[8], valueSum[8], nodesUsed }
    end

    Note over Plan: Fixed-order serial reduction (rIdx = 0..effRoots-1) in double precision! — Pick max meanQ (tie-break: visits, then action ID) -> 100% bitwise 1T == 18T!
    Plan-->>Caller: TacticalPlanResult (+ optional TacticalPlanCommittedEvent on EventBus)
```

Three search algorithms share identical rules and evaluation weights:
- **`planMcts(rootState, seed, maxThreads, plyDepthOverride, bus, agentId, ...)`:** Root-parallel UCB1 MCTS (`8.35 µs` at 16 roots × 40 iters, 3-ply).
- **`planAlphaBeta(rootState, plyDepth)`:** Exact deterministic minimax with alpha-beta pruning (`0` RNG, `0` heap allocs; ideal for 2–4 ply 1v1 boss duels).
- **`planGreedy1Ply(rootState)`:** 1-ply static baseline for ablation and lower-tier grunts.

### 4.4 Opt-In ECS Component & `tactical_lookahead_config.json` Reference

- **`TacticalLookaheadComponent` (`24 B`, `TraitsList<TacticalLookaheadTrait>`, `Handles = Messages<PlanTacticalActionMsg>`):** `{ uint64_t seedSalt = 0x517CC1B727220A95ull, float replanIntervalSec = 0.35f, float replanCooldownSec = 0.0f, float lastExpectedValue = 0.0f, TacticalAction lastAction, uint8_t horizonPlies = 3u, uint8_t enabled = 1u, pad }`.
- **Event (`TacticalLookaheadPlanner::registerEvents(bus)`):** `TacticalPlanCommittedEvent` (`kRingCapacity = 256u`).
- **Pure Effect:** `planTacticalLookaheadEffect(state, seed, plyDepth = 3u)`.

#### `Engine/Config/AI/tactical_lookahead_config.json` (`TacticalLookaheadConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_ply_depth` | `maxPlyDepth` | `4` | `[1, 16]` | Default search ply depth when `plyDepthOverride == 0`. |
| `root_parallel_trees` | `rootParallelTrees` | `16` | `[1, 256]` | Number of independent root-parallel MCTS trees (`> 32` uses `extRootSlots_`). |
| `iterations_per_root` | `iterationsPerRoot` | `40` | `[4, 16384]` | MCTS select/expand/rollout/backprop iterations per root (`16×40 = 640` rollouts). |
| `max_mcts_nodes_per_root` | `maxMctsNodesPerRoot` | `256` | `[16, 32768]` | Optional key; `<= 256` uses `8 KiB` stack `FixedNodePool`, `> 256` pre-allocates `extNodePools_`. |
| `ucb_exploration_c` | `ucbExplorationC` | `1.35` | `[0.1, 10.0]` | UCB1 exploration constant $C$. |
| `prior_bias_weight` | `priorBiasWeight` | `0.25` | `[0.0, 5.0]` | PUCT-style prior term weight (`priorScore / (1 + visits)`). |
| `discount_gamma` | `discountGamma` | `0.96` | `[0.5, 1.0]` | Per-ply temporal discount $\gamma$. |
| `parallel_min_roots` | `parallelMinRoots` | `4` | `[1, 256]` | Minimum root trees to dispatch on `allCoreTeam()`. |
| `hp_eval_weight` | `hpEvalWeight` | `3.2` | `[0.1, 20.0]` | Weight on `(ai.hp01 - opp.hp01)`. |
| `posture_eval_weight` | `postureEvalWeight` | `0.75` | `[0.0, 10.0]` | Weight on `(ai.posture01 - opp.posture01)`. |
| `stamina_eval_weight` | `staminaEvalWeight` | `0.35` | `[0.0, 10.0]` | Weight on `(ai.stamina01 - opp.stamina01)`. |
| `flank_eval_weight` | `flankEvalWeight` | `0.15` | `[0.0, 10.0]` | Weight on `computeFlankFactor(ai, opp)`. |
| `cover_eval_weight` | `coverEvalWeight` | `0.05` | `[0.0, 10.0]` | Weight on `(aiCoverMit - oppCoverMit)`. |
| `kill_bonus` | `killBonus` | `4.0` | `[0.5, 50.0]` | Terminal victory (`+`) / defeat (`-`) reward. |

---

## 5. `TinyNeuralAI` — Deterministic ARM64 NEON INT8/FP16 MLP & GRU + Imitation Replay

**Header:** `OrraMetal/Engine/AI/TinyNeuralAI.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/tiny_neural_ai_config.json` (Registry key: `"AI/TinyNeuralAI"`)

`TinyNeuralAI` is a **zero-dependency** (no ONNX Runtime, no PyTorch, no CoreML dispatch latency) deterministic neural policy runtime hand-tuned for ARM64 NEON. A shared immutable **`~7.0 KiB` INT8 GRU policy** (`16 → 32 GRU → 32 SiLU → 8 Tanh`, **`73.1×` smaller** than UE 5.9's `512 KiB` NNE session arena) evaluates a single agent in **`0.15 µs` (MLP)** / **`0.21 µs` (GRU)** with **`< 0.03` max absolute error vs. exact FP32**, `0` steady-state allocations, and **100% bitwise `1T == 18T` parity across 512-agent batches**.

### 5.1 Quantization Math, NEON `vdotq_s32` / FP16 Kernels & Padé Activations

#### Symmetric Per-Row INT8 Quantization (`NeuralQuantMode::Int8Symmetric`)
- **Offline / Cook-Time (`NeuralPolicyBuilder`):** For each row $r$ of FP32 weight matrix $W$, computes `maxAbs = max_c |W[r,c]|`, stores `rowScale[r] = maxAbs / 127.0f`, and quantizes $W_q[r,c] = \text{clamp}(\text{lround}(W[r,c] \cdot 127 / \text{maxAbs}), -127, 127)$ into 16-byte-padded rows (`paddedStride = (cols + 15) & ~15`, zero-padded tail).
- **Online Activation Quantization (`quantizeInputSymmetricI8`):** Vectorized 4-wide NEON `vmaxvq_f32(vabsq_f32(...))` finds `maxAbs`, sets `xScale = maxAbs / 127.0f`, and quantizes into 16-byte-padded `int8_t xq[]` (`0` tail padding).
- **4-Row Unrolled ARM64 NEON Mat-Vec (`matVecInt8`):** Loops `k` in chunks of 16 bytes, accumulating four rows simultaneously in `int32x4_t a0..a3` using hardware **`vdotq_s32`** when `__ARM_FEATURE_DOTPROD` is defined (or exact `vmovl_s8` + `vmlal_s16` fallback producing **bitwise identical `int32` dot products** across DotProd, non-DotProd NEON, and scalar!). Dequantizes in one FMA:
  $$y_r = \text{float}(\text{acc}_r) \cdot (\text{rowScale}_r \cdot x_{\text{scale}}) + b_r$$
- **IEEE-754 FP16 Mode (`NeuralQuantMode::Fp16`):** Stores 8-element-padded `uint16_t` half-precision weights (`__fp16` on Apple Silicon) and executes `vcvt_f32_f16` + dual-accumulator `vfmaq_f32` (`< 0.005` max abs error vs FP32 reference).

#### `[7/6]` Padé Minimax Rational Activations (Zero `std::exp` / `std::tanh` Calls!)
For `x in [-4.97, +4.97]` (clamped strictly to `±1.0` outside):
$$\tanh_{\text{fast}}(x) = \text{clamp}\!\left(\frac{x(135135 + x^2(17325 + x^2(378 + x^2)))}{135135 + x^2(62370 + x^2(3150 + 28x^2))},\ -1,\ 1\right)$$
Achieves **`< 1.5 × 10⁻⁵` max absolute error**, executes branchlessly 4-wide in `fastTanhNeon4`, and directly drives `fastSigmoidNeon4(x) = 0.5 + 0.5 * fastTanhNeon4(0.5 * x)` and `SiLU(x) = x * fastSigmoidNeon4(x)` across all 5 `NeuralActivation` modes (`Linear`, `ReLU`, `Tanh`, `Sigmoid`, `SiLU`).

#### Recurrent GRU Layer (`NeuralLayerKind::Gru`)
Weights are packed as `3 * H` rows × `(inDim + H)` columns in order `[update z (0..H-1), reset r (H..2H-1), candidate n (2H..3H-1)]`:
1. Concatenate `[curIn, prevH]` (`catDim = inDim + H`) → project `2H` rows → `Sigmoid` → `zGate[0..H-1]`, `rGate[0..H-1]`.
2. Overwrite tail with `rGate[i] * prevH[i]` → project candidate `H` rows → `Tanh` → `n[0..H-1]`.
3. NEON update: $h_{\text{new}} = (1 - z) \odot n + z \odot h_{\text{prev}}$ (`vfmaq_f32`), written back to caller's **`128 B` `GruHiddenState`** (`alignas(16)`, exact 1 Apple Silicon cache line) or `DynamicGruHiddenState` (`h.size() > 32`, up to `512`).

### 5.2 Stack vs. Pre-Allocated Wide Evaluation (`NeuralEvalScratch`)

- **Default Fast Path (`maxWorkWidth <= 128 && gruHiddenDim <= 32`):** All working buffers (`stackA`, `stackB`, `stackConcat`, `stackGate`, `stackPrevH`, `stackXq`) live on the stack (`~2.0 KiB`) with **`0` heap allocations** and no `NeuralEvalScratch` required.
- **Lifted Wide Networks (`max_neural_layers <= 32`, `max_neural_width <= 2048`, `max_gru_hidden_dim <= 512`):** Construct `NeuralPolicyBuilder(id, mode, cfg)` (or call `.setLimits(layers, width, gruDim)`), allocate ONE `NeuralEvalScratch` via `scr.reserveFor(maxWidth, maxGruDim)` + `DynamicGruHiddenState(gruDim)` per agent, and call `policy.evaluate(obs, out, dynHidden.h, &scr)` for **`0` steady-state allocations**! *(If `scratch == nullptr` on a wide network, `evaluateImpl` gracefully falls back to a local `NeuralEvalScratch` rather than crashing.)*

### 5.3 Zero-Coupling Domain Decoders & Checksummed `ImitationReplayBuffer`

- **`CombatFootworkObs` (16 features) → `TinyNeuralEngine::evaluateCombatFootwork()` → `CombatFootworkAction`:**
  - Inputs: `distToTargetNorm`, `closingSpeedNorm`, `relativeBearingSin`, `relativeBearingCos`, `targetAttackPhase01`, `selfStamina01`, `selfPosture01`, `targetStamina01`, `targetPosture01`, `flankAngle01`, `coverProximity01`, `allySpacing01`, `terrainSlope01`, `guardState01`, `feintBias01`, `urgency01`.
  - Outputs: `desiredRadialDeltaM` (`±footworkMaxRadialDeltaM = ±1.8 m`), `strafeVelocityMps` (`±footworkMaxStrafeMps = ±3.2 m/s`), `footworkCadence01`, `commitBias01`, `guardTension01`, `evadeLateralBias` (`[-1, 1]`).
- **`TinyNeuralEngine::evaluateLocomotionModulator()` → `LocomotionStyleModulation`:** Maps 8 outputs into `MotionMatcher`-compatible weight scales (`[0.50, 1.80]`: `trajectoryPosWeightScale`, `trajectoryFacingWeightScale`, `footPosWeightScale`, `footVelWeightScale`, `hipVelWeightScale`), `switchCostBenefitRatio` (`[0.72, 0.96]`), `strideUrgency01`, and `crouchBlend01`—with **zero `#include` of `AnimationRuntime.hpp`**.
- **Checksummed `ImitationReplayBuffer` (`120 B` `ImitationSample` + `24 B` `ORNP` Header):**
  ```text
  ImitationSample (sizeof == 120 B, trivially copyable)
  +------+--------+-----------------------------------------------------------------+
  | Off  | Size   | Field                                                           |
  +------+--------+-----------------------------------------------------------------+
  | 0x00 |  8 B   | uint64_t simTick                                                |
  | 0x08 |  4 B   | uint32_t agentId                                                |
  | 0x0C |  4 B   | uint16_t policyId; uint8_t obsDim; uint8_t actDim               |
  | 0x10 |  4 B   | float    reward                                                 |
  | 0x14 |  4 B   | uint8_t  flags (bit 0: Terminal, bit 1: Truncated); pad[3]      |
  | 0x18 | 64 B   | std::array<float, 16> obs                                       |
  | 0x58 | 32 B   | std::array<float, 8>  action                                    |
  +------+--------+-----------------------------------------------------------------+

  ORNP Wire Format (24 B BinaryHeader + sampleCount * 120 B chronological payload)
  [ magic=0x4F524E50 ("ORNP") | version=1 | sampleCount | stride=120 | checksumFnv64 ] [ ImitationSample... ]
  ```
  `record()` is $O(1)$ zero-alloc ring overwrite; `exportToBytes(dst, &bus)` serializes in chronological order (oldest retained → newest), computes a 64-bit FNV-1a checksum over the payload, and optionally publishes `NeuralTrajectoryFlushedEvent`; `importFromBytes(src)` rejects bad magic, version, stride, truncation, or any single-bit tamper!

### 5.4 Opt-In ECS Component & `tiny_neural_ai_config.json` Reference

- **`NeuralPolicyComponent` (`144 B`, `alignas(16)`, `TraitsList<NeuralPolicyTrait>`, `Handles = Messages<EvaluateNeuralPolicyMsg>`):** `{ GruHiddenState hidden (128 B), uint32_t policyId, uint8_t enabled, useRecurrent, uint16_t pad[5] }`.
- **Registration & Pure Effect:** `registerTinyNeuralComponents(Registry&)`, `evaluateNeuralPolicyEffect(obs, obsDim, initialHidden)`.

#### `Engine/Config/AI/tiny_neural_ai_config.json` (`TinyNeuralAiConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_shared_policies` | `maxSharedPolicies` | `32` | `[1, 65536]` | Caller policy-bank sizing limit. |
| `max_neural_layers` | `maxNeuralLayers` | `4` | `[1, 32]` | Optional key; max layers accepted by `NeuralPolicyBuilder`. |
| `max_neural_width` | `maxNeuralWidth` | `128` | `[8, 2048]` | Optional key; max layer/concat width (`> 128` uses `NeuralEvalScratch`). |
| `max_gru_hidden_dim` | `maxGruHiddenDim` | `32` | `[4, 512]` | Optional key; max GRU hidden dim (`> 32` uses `DynamicGruHiddenState`). |
| `replay_ring_capacity` | `replayRingCapacity` | `1024` | `[16, 16777216]` | Default sample ring capacity passed to `ImitationReplayBuffer`. |
| `parallel_min_batch_agents` | `parallelMinBatchAgents` | `32` | `[1, 65536]` | Minimum batch size for `TinyNeuralEngine::evaluateBatch()` 18C dispatch. |
| `default_action_clamp` | `defaultActionClamp` | `1.0` | `[0.1, 100.0]` | Default symmetric action clamp metadata for callers. |
| `footwork_max_radial_delta_m` | `footworkMaxRadialDeltaM` | `1.8` | `[0.1, 10.0]` | Output scale for `CombatFootworkAction::desiredRadialDeltaM`. |
| `footwork_max_strafe_mps` | `footworkMaxStrafeMps` | `3.2` | `[0.1, 15.0]` | Output scale for `CombatFootworkAction::strafeVelocityMps`. |
| `loco_weight_scale_min` | `locoWeightScaleMin` | `0.50` | `[0.05, 2.0]` | Enforced `< loco_weight_scale_max`. |
| `loco_weight_scale_max` | `locoWeightScaleMax` | `1.80` | `[0.5, 5.0]` | Upper `MotionMatcher` feature-weight multiplier. |
| `loco_switch_ratio_min` | `locoSwitchRatioMin` | `0.72` | `[0.2, 0.99]` | Enforced `< loco_switch_ratio_max`. |
| `loco_switch_ratio_max` | `locoSwitchRatioMax` | `0.96` | `[0.3, 1.0]` | Upper `MotionMatcher` hysteresis switch cost-benefit ratio. |
| `prefer_fp16_weights` | `preferFp16Weights` | `false` | `bool` | Advisory flag for selecting `NeuralQuantMode::Fp16` vs `Int8Symmetric`. |

---

## 6. Complete Production C++20 Recipes

### Recipe 1: End-to-End Adaptive Duelist Boss (Influence + Habit Adaptation + Utility→HTN + 3-Ply MCTS + INT8 GRU Footwork)

```cpp
#include "Engine/AI/InfluenceMap.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"

using namespace engine::ai;
using namespace engine::core;
using namespace engine::events;

void runFrontierBossTick( ConfigRegistry& cfgReg, EventBus& bus,
                          const NeuralPolicyResource& sharedFootworkGru,
                          htn::WorldState& htnWs ) {
    // 1. Load all 4 strict mirrored frontier JSON configs once
    const auto infCfg  = *requireConfigOrThrow( InfluenceMapConfig::loadDefaultConfig( cfgReg ) );
    const auto utilCfg = *requireConfigOrThrow( UtilityAdaptiveAiConfig::loadDefaultConfig( cfgReg ) );
    const auto lookCfg = *requireConfigOrThrow( TacticalLookaheadConfig::loadDefaultConfig( cfgReg ) );
    const auto nnCfg   = *requireConfigOrThrow( TinyNeuralAiConfig::loadDefaultConfig( cfgReg ) );

    InfluenceMapDistrict district( infCfg, 0.f, 0.f, 0.f );
    UtilityScorer scorer( utilCfg );
    TacticalLookaheadPlanner lookahead( lookCfg );
    TinyNeuralEngine nnEngine( nnCfg );

    InfluenceMapDistrict::registerEvents( bus );
    UtilityScorer::registerEvents( bus );
    TacticalLookaheadPlanner::registerEvents( bus );
    TinyNeuralEngine::registerEvents( bus );

    // 2. Stealth phase: seed Bayesian search at LKP + carve boss vision cone (2.24 us/tick)
    district.setAllWalkable( true );
    district.setWalkableRect( V3{ 62.f, 40.f, 0.f }, V3{ 65.5f, 87.5f, 0.f }, false ); // Solid masonry wall
    district.seedBayesianSearch( V3{ 56.f, 64.f, 0.f }, V3{ -3.5f, 0.f, 0.f }, 6.0f, 0.65f, &bus, 900u );
    district.tick( 1.0f / 60.0f );
    (void)district.carveVisionFrustum( V3{ 54.f, 64.f, 1.7f }, V3{ 0.f, -1.f, 0.f }, 24.f, 0.85f, {}, &bus, 1u );
    const SearchTargetResult huntPt = district.findHighestProbabilitySearchTarget( V3{ 54.f, 64.f, 0.f } );

    // 3. Observe player habits (64 B OpponentHabitModel -> strictly fairness-capped counters!)
    OpponentHabitModel habit{};
    habit.resetForNewEncounter( /*encounterId=*/42u );
    for ( int i = 0; i < 6; ++i ) {
        habit.observeAction( ObservedPlayerAction::ParryEarly, 2.1f, utilCfg );
        habit.observeAction( ObservedPlayerAction::DodgeLeft, 2.3f, utilCfg );
    }
    const TacticalCounterModifiers counters = habit.computeCounterModifiers( utilCfg );

    // 4. Score adaptive utility actions -> sync winning HTN goal tuple (rel 30, 0 allocs)
    UtilityActionSet set{};
    UtilityActionDef feintAct{};
    feintAct.actionId   = 1u;
    feintAct.htnGoalId  = 501u;
    feintAct.counterTag = UtilityCounterTag::Feint;
    feintAct.addConsideration( 0u, ResponseCurve::logistic( 8.0f, 0.45f ) ); // Close range
    feintAct.addConsideration( 1u, ResponseCurve::linear( 1.0f, 0.0f ) );    // Stamina available
    set.addAction( feintAct );

    UtilityActionDef flankLeftAct{};
    flankLeftAct.actionId   = 2u;
    flankLeftAct.htnGoalId  = 502u;
    flankLeftAct.counterTag = UtilityCounterTag::FlankLeft;
    flankLeftAct.addConsideration( 0u, ResponseCurve::linear( 1.0f, 0.0f ) );
    flankLeftAct.addConsideration( 2u, ResponseCurve::quadratic( 1.0f, 1.5f ) );
    set.addAction( flankLeftAct );

    UtilityAxisContext uCtx{};
    uCtx.set( 0u, 0.80f );
    uCtx.set( 1u, 0.85f );
    uCtx.set( 2u, 0.65f );
    UtilitySelectorState selState{};
    const UtilityDecision uDec = scorer.selectAction( set, uCtx, selState, 1.0f / 60.0f, &counters, &bus, 1u );
    UtilityScorer::syncGoalToHtnWorldState( htnWs, /*agentId=*/1u, uDec );

    // 5. Run 3-ply root-parallel MCTS (8.35 us on 18C, 0 allocs) to discover FeintHeavy -> Punish
    AbstractEncounterState duel{};
    duel.unitCount = 2u;
    duel.units[0]  = AbstractUnit{ 0.f, 0.f, 0.f, 0.90f, 0.90f, 0.85f, 0.f, 0.f, 0u, kNoCoverSlot,
                                   AbstractUnit::kFlagAlive | AbstractUnit::kFlagHasToken, 0u };
    duel.units[1]  = AbstractUnit{ 2.2f, 0.f, kLookaheadPi, 0.50f, 0.80f, 0.80f, 0.f, 0.f, 1u, kNoCoverSlot,
                                   AbstractUnit::kFlagAlive | AbstractUnit::kFlagParryReady, 0u };
    const TacticalPlanResult plan = lookahead.planMcts( duel, /*seed=*/0xA11CE5u, /*maxThreads=*/0u, 3u, &bus, 1u );

    // 6. Evaluate shared INT8 GRU micro-footwork policy (0.21 us/agent, 128 B recurrent state)
    GruHiddenState gruState{};
    CombatFootworkObs fwObs{};
    fwObs.distToTargetNorm = 0.35f;
    fwObs.feintBias01      = counters.feintRate;
    const CombatFootworkAction footwork = nnEngine.evaluateCombatFootwork( sharedFootworkGru, fwObs, &gruState );
    (void)huntPt; (void)plan; (void)footwork;
}
```

### Recipe 2: Lifted Wide-Scale Overrides (`64`-Axis Utility + `160`-Wide / `48`-GRU Neural + `48`-Root MCTS, Zero Steady-State Allocs)

```cpp
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"

using namespace engine::ai;

void runLiftedFrontierOverrides() {
    // 1. 64 utility axes, 12 considerations/action, 24 actions/set (0 steady-state allocs)
    UtilityAdaptiveAiConfig uCfg{};
    uCfg.maxUtilityAxes             = 64u;  // > 32 inline
    uCfg.maxConsiderationsPerAction = 16u;  // > 8 inline
    uCfg.maxUtilityActionsPerSet    = 32u;  // > 16 inline

    UtilityActionSet set{};
    set.configureLimits( uCfg );
    for ( uint32_t a = 0u; a < 24u; ++a ) {
        UtilityActionDef def{};
        def.configureLimits( uCfg );
        def.actionId = static_cast<uint16_t>( a + 1u );
        for ( uint32_t c = 0u; c < 12u; ++c )
            def.addConsideration( static_cast<uint16_t>( ( a + c ) % 64u ), ResponseCurve::linear( 1.0f ) );
        set.addAction( def );
    }
    DynamicUtilityAxisContext dynCtx( uCfg );
    for ( uint16_t ax = 0u; ax < 64u; ++ax )
        dynCtx.set( ax, 0.65f );
    UtilityScorer scorer( uCfg );
    UtilitySelectorState st{};
    const UtilityDecision dec = scorer.selectAction( set, dynCtx, st, 1.0f / 60.0f );

    // 2. Wide 160-unit / 48-GRU FP16 neural policy with pre-reserved scratch (0 steady-state allocs)
    TinyNeuralAiConfig nCfg{};
    nCfg.maxNeuralLayers = 6u;
    nCfg.maxNeuralWidth  = 192u;
    nCfg.maxGruHiddenDim = 48u;
    NeuralPolicyBuilder nb( 77u, NeuralQuantMode::Fp16, nCfg );
    std::vector<float> w1( 160u * 16u, 0.01f ), b1( 160u, 0.f );
    std::vector<float> w2( 48u * 160u, 0.01f ), b2( 48u, 0.f );
    std::vector<float> wG( 3u * 48u * ( 48u + 48u ), 0.005f ), bG( 3u * 48u, 0.f );
    std::vector<float> wO( 8u * 48u, 0.01f ), bO( 8u, 0.f );
    nb.addDenseLayer( 16u, 160u, NeuralActivation::ReLU, w1, b1 )
      .addDenseLayer( 160u, 48u, NeuralActivation::ReLU, w2, b2 )
      .addGruLayer( 48u, 48u, wG, bG )
      .addDenseLayer( 48u, 8u, NeuralActivation::Linear, wO, bO );
    if ( nb.ok() ) {
        const NeuralPolicyResource widePol = nb.build();
        DynamicGruHiddenState dynHidden( 48u );
        NeuralEvalScratch scratch{};
        scratch.reserveFor( widePol.maxWorkWidth(), widePol.gruHiddenDim() );
        std::array<float, 16> obs{}; obs.fill( 0.5f );
        std::array<float, 8>  act{};
        widePol.evaluate( obs, act, dynHidden.h, &scratch ); // 0 heap allocations!
    }

    // 3. 48-root x 512-node MCTS (pre-allocated extRootSlots_ & extNodePools_ -> 0 plan allocs!)
    TacticalLookaheadConfig tlCfg{};
    tlCfg.rootParallelTrees   = 48u;  // > 32 inline
    tlCfg.maxMctsNodesPerRoot = 512u; // > 256 stack FixedNodePool
    tlCfg.iterationsPerRoot   = 64u;
    TacticalLookaheadPlanner wideMcts( tlCfg );
    AbstractEncounterState enc{};
    enc.unitCount = 2u;
    enc.units[0]  = AbstractUnit{ 0.f, 0.f, 0.f, 0.8f, 0.8f, 0.8f, 0.f, 0.f, 0u, kNoCoverSlot,
                                  AbstractUnit::kFlagAlive | AbstractUnit::kFlagHasToken, 0u };
    enc.units[1]  = AbstractUnit{ 4.f, 0.f, kLookaheadPi, 0.8f, 0.8f, 0.8f, 0.f, 0.f, 1u, kNoCoverSlot,
                                  AbstractUnit::kFlagAlive, 0u };
    const TacticalPlanResult wideRes = wideMcts.planMcts( enc, 12345u, 0u );
    (void)dec; (void)wideRes;
}
```

### Recipe 3: Pure Opt-In ECS Trait Dispatch (`0 B` on Unattached Entities)

```cpp
#include "Engine/AI/InfluenceMap.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"

void dispatchOptInFrontierComponents( const engine::ai::TacticalLookaheadPlanner& planner ) {
    using namespace engine::ai;
    using namespace engine::ecs;

    Registry reg;
    registerInfluenceMapComponents( reg );
    registerUtilityAdaptiveComponents( reg );
    registerTacticalLookaheadComponents( reg );
    registerTinyNeuralComponents( reg );

    const Entity boss  = reg.create();
    const Entity crate = reg.create(); // Plain prop: 0 B frontier AI RAM, 0 cycles!

    TacticalLookaheadComponent look{};
    look.horizonPlies = 3u;
    reg.attach( boss, look );

    AbstractEncounterState st{};
    st.unitCount = 2u;
    st.units[0]  = AbstractUnit{ 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0u, kNoCoverSlot,
                                 AbstractUnit::kFlagAlive | AbstractUnit::kFlagHasToken, 0u };
    st.units[1]  = AbstractUnit{ 3.f, 0.f, kLookaheadPi, 0.5f, 0.5f, 0.5f, 0.f, 0.f, 1u, kNoCoverSlot,
                                 AbstractUnit::kFlagAlive, 0u };

    const TacticalLookaheadServices svc{ &planner, 0u };
    const auto bossRes  = boss.dispatch( PlanTacticalActionMsg{ st, 99u } ).run( Context<TacticalLookaheadServices>{ reg, svc } );
    const auto crateRes = crate.dispatch( PlanTacticalActionMsg{ st, 99u } ).run( Context<TacticalLookaheadServices>{ reg, svc } );
    // bossRes.value().valid == true; crateRes fails cleanly with Delivery::Unhandled!
    (void)bossRes; (void)crateRes;
}
```

---

## 7. Diagnostics, Troubleshooting & Header-vs-Config Audit

### 7.1 Troubleshooting Matrix

| Symptom | Root Cause | Verification | Fix |
|---|---|---|---|
| **Bayesian search probability leaks through walls** | Wall cells were never marked non-walkable in `TileMeta::walkableBits`. | Check `district.isCellWalkable(gx, gy)` across the wall coordinates. | Call `district.setWalkableRect(minM, maxM, false)` or `district.syncWalkabilityFromNavMesh(navMesh)` before `seedBayesianSearch()`. |
| **Bayesian search mass silently stops spreading at tile border** | `max_active_layer_blocks` or `max_scratch_blocks` exhausted (`ensureTileLayerBlock` returned `kEmptyLayerBlock`). | Check `district.activeBlockCount()` vs `cfg.maxActiveLayerBlocks` and `tilesX * tilesY`. | Ensure `max_scratch_blocks >= tilesX * tilesY` and `max_active_layer_blocks >= tilesX * tilesY * activeLayers`. |
| **Utility action scores `0.0` despite 3 high considerations** | A 4th consideration evaluated to `<= 0.0f` triggering the hard 0-veto short-circuit (by design—never averaged away by geometric mean). | Inspect individual `curve.evaluateScalar(ctx.get(axisId))` outputs. | If soft floor is desired instead of a hard veto, set `yShift > 0.0f` or piecewise `knotY[0] > 0.0f`. |
| **`UtilityActionDef::addConsideration()` returns `false` on 9th consideration** | Forgot to call `def.configureLimits(cfg)` (and `set.configureLimits(cfg)` for `> 16` actions). | Inspect `def.maxConsiderations` and `def.maxAxes` (default `8` / `32`). | Call `def.configureLimits(cfg)` & `set.configureLimits(cfg)` before adding considerations/actions, and pass `DynamicUtilityAxisContext(cfg)`. |
| **`OpponentHabitModel` never adapts during first 2 exchanges** | Expected anti-psychic warmup: `observationCount < min_observations_for_adaptation` (`3`). | Check `habit.observationCount` and `habit.confidence01`. | Intentional fairness rule—do not lower below `3` for bosses unless running fast unit tests. |
| **MCTS picks `DirectStrike` instead of `BreachCover` or `FeintHeavy`** | `plyDepth < 3` (setup + opp reply + punish requires `>= 3` plies!), OR opponent cover has `destructible == 0`, OR `breachCooldownSec > 0`. | Compare `planGreedy1Ply(st)` vs `planAlphaBeta(st, 3)` vs `planMcts(st, seed, 0, 3)`. | Use `plyDepth >= 3` (`max_ply_depth = 4` default) and verify `AbstractUnit::kFlagParryReady` / `AbstractCover::destructible` flags are synced from live combat state. |
| **Wide neural policy (`width > 128` or `GRU > 32`) triggers heap allocation during `evaluate()`** | `scratch` parameter passed as `nullptr` or under-sized for `maxWorkWidth()`. | Instrument `operator new` or check `policy.maxWorkWidth()` vs `kMaxNeuralWidth` (`128`). | Pre-allocate `NeuralEvalScratch scr; scr.reserveFor(policy.maxWorkWidth(), policy.gruHiddenDim());` and pass `&scr` + `DynamicGruHiddenState`. |
| **INT8 neural output error exceeds `0.03` vs FP32 reference** | Outlier weights in a single row dominate `maxAbs` dynamic range (`scale = maxAbs / 127`). | Validate against `Fp32ReferencePolicy` in cook step (`FrontierAiCoreTest` Suite 5). | Clip/regularize extreme trained weights during export, or switch that policy to `NeuralQuantMode::Fp16` (`< 0.005` max abs error). |
| **`ImitationReplayBuffer::importFromBytes()` returns `false`** | Truncated buffer, mismatched `kReplayBinaryMagic` (`"ORNP"`), stride mismatch, or corrupted payload failing FNV-1a 64-bit checksum. | Compare `src.size()` against `exportRequiredBytes()` and inspect header magic/version. | Re-export cleanly from `exportToBytes(wire)` with buffer sized `>= replay.exportRequiredBytes()`. |

### 7.2 Verified Header-vs-Config Alignment Notes

1. **`Engine/AI/InfluenceMap.hpp`:** In `InfluenceMapDistrict::tick()`, lines 1175–1177 compute `factorQ16` solely as an early-out skip guard (`if (factorQ16 >= 65536u) continue;`), while the NEON/scalar decay loop multiplies directly by FP32 `factor = std::exp(-decayRate * dtSec)`.
2. **`Engine/AI/UtilityAdaptiveAI.hpp`:** `utility_adaptive_ai_config.json` validates `parallel_min_agents = 64` into `UtilityAdaptiveAiConfig::parallelMinAgents`; `UtilityScorer` provides single-agent `selectAction()` and 4-wide NEON `scoreActionBatch4()`, leaving outer `allCoreTeam()` loop dispatch over `N >= cfg.parallelMinAgents` to the caller.
3. **`Engine/AI/TacticalLookahead.hpp`:** `tactical_lookahead_config.json` sets `max_ply_depth = 4`, whereas `TacticalLookaheadComponent::horizonPlies` defaults to `3u` (and passes `horizonPlies` as `plyDepthOverride` to `planMcts()`). Set `horizonPlies = 0u` on the component to inherit `cfg.maxPlyDepth` dynamically.
4. **`Engine/AI/TinyNeuralAI.hpp`:** `TinyNeuralAiConfig` loads `max_shared_policies`, `default_action_clamp`, and `prefer_fp16_weights` for policy-bank governance at cook/load time; `evaluateCombatFootwork()` and `evaluateLocomotionModulator()` clamp raw network activations directly to `[-1.0, 1.0]` before applying configured physical bounds (`footworkMaxRadialDeltaM`, `locoWeightScaleMin/Max`, etc.). Additionally, `TinyNeuralEngine::evaluateBatch()` takes `GruHiddenState*` (fixed `kMaxGruHiddenDim = 32`); for recurrent policies with `gruHiddenDim > 32`, iterate `allCoreTeam().parallelForDeterministic` calling `policy.evaluate(obs, out, dynH[i].h, &workerScratch[tid])`.

---

## Appendix A: Complete Verbatim Frontier API & EventBus Reference

### A.1 `Engine/AI/InfluenceMap.hpp` (`namespace engine::ai`)
- **Enums:** `InfluenceLayer : uint8_t { Threat = 0, LineOfFire = 1, AcousticResonance = 2, WeatherHazard = 3, BayesianSearchProbability = 4, Count = 5 }`.
- **Events (`InfluenceMapDistrict::registerEvents(bus)`):**
  - `BayesianSearchSeededEvent` (`kRingCapacity = 128u`): `{ uint32_t targetId, float lastKnownPosM[3], float lastKnownVelMps[3], uint32_t seededCells }`.
  - `SearchSectorClearedEvent` (`kRingCapacity = 256u`): `{ uint32_t observerId, uint32_t cellsCleared, float carvedMass, float remainingMass }`.
- **`InfluenceMapDistrict` Public Methods:** `config()`, `tilesX()`, `tilesY()`, `gridCellsX()`, `gridCellsY()`, `cellSizeM()`, `worldExtentXM()`, `worldExtentYM()`, `activeBlockCount()`, `totalSearchMassFixed()`, `hasActiveSearch()`, `clearLayer(layer)`, `clearAllLayers()`, `setAllWalkable(bool)`, `setCellWalkable(gx, gy, bool)`, `setWalkableRect(minM, maxM, bool)`, `isCellWalkable(gx, gy)`, `syncWalkabilityFromNavMesh(navMesh)`, `rawCell(layer, gx, gy)`, `sampleLayer(layer, posM)`, `sampleComposite(posM, weights)`, `stampRadial(layer, centerM, radiusM, strength01, additive=false)`, `stampLineOfFire(fromM, toM, halfWidthM, strength01)`, `seedBayesianSearch(lkp, vel={}, radius=5.f, coneHalf=-1.f, bus=nullptr, targetId=0, simTimeNs=0, domain=kGlobalDomain)`, `carveVisionFrustum(eye, fwd, range, halfAngle, los={}, bus=nullptr, obsId=0, ...)`, `totalProbabilityMass()`, `tick(dtSec, maxThreads=0)`, `findHighestProbabilitySearchTarget(agentPos, squadClaimedMask=0, distPenalty=-1.f)`, `memoryFootprintBytes()`.

### A.2 `Engine/AI/UtilityAdaptiveAI.hpp` (`namespace engine::ai`)
- **Enums:**
  - `ResponseCurveKind : uint8_t { Linear, Quadratic, Logistic, Logit, Inverse, Piecewise }`.
  - `UtilityCounterTag : uint8_t { None, Feint, DelayedSwing, FlankLeft, FlankRight, GuardBreak, HealPunish, AntiRanged, HighGroundFlush }`.
  - `ObservedPlayerAction : uint8_t { DodgeLeft, DodgeRight, DodgeBack, ParryEarly, ParryReactive, HealUse, RangedAttack, HighGroundHold, GuardHold, MeleeRush }`.
- **Events (`UtilityScorer::registerEvents(bus)`):**
  - `UtilityGoalChangedEvent` (`kRingCapacity = 256u`): `{ agentId, previousGoalId, newGoalId, actionId, pad, score }`.
  - `OpponentAdaptationEvent` (`kRingCapacity = 128u`): `{ encounterId, observationCount, feintRate, flankLeftWeight, guardBreakPriority, adaptationScale }`.
- **Key Classes & Methods:**
  - `ResponseCurve` (`52 B`): `linear`, `quadratic`, `logistic`, `logit`, `inverse`, `piecewise`, `evaluateScalar(x)` + free function `evaluateCurve4(curve, inX[4], outY[4])`.
  - `OpponentHabitModel` (`64 B`): `resetForNewEncounter(id=0, carryOver=0.f)`, `observeAction(act, distM, cfg)`, `tickDecay(dtSec, cfg)`, `computeCounterModifiers(cfg)`.
  - `UtilityActionDef` / `UtilityActionSet`: `configureLimits(cfg)`, `addConsideration(axisId, curve)`, `considerationAt(i)`, `addAction(def)`, `actionAt(i)`.
  - `UtilityAxisContext` (`128 B`) / `DynamicUtilityAxisContext`: `set(axisId, norm01)`, `get(axisId)`.
  - `UtilityScorer`: `config()`, `applyGeometricCompensation(rawProd, k)`, `scoreAction(action, ctx, mods=nullptr)`, `scoreActionBatch4(action, ctx4[4], out[4], mods=nullptr)`, `selectAction(set, ctx, state, dtSec, mods=nullptr, bus=nullptr, agentId=0, ...)`, `syncGoalToHtnWorldState(ws, agentId, dec, rels={})`.

### A.3 `Engine/AI/TacticalLookahead.hpp` (`namespace engine::ai`)
- **Enums:**
  - `TacticalAction : uint8_t { DirectStrike, HeavyStrike, BreachCover, FlankManeuver, FeintHeavy, TakeCover, FlushAdvance, RecoverStamina, Count }` (`tacticalActionName()`).
  - `OpponentReplyAction : uint8_t { HoldCover, ParryAttempt, CounterAttack, Reposition, Count }`.
- **Event (`TacticalLookaheadPlanner::registerEvents(bus)`):** `TacticalPlanCommittedEvent` (`kRingCapacity = 256u`): `{ agentId, chosenAction, plyDepth, totalVisits, expectedValue }`.
- **`TacticalLookaheadPlanner` Public Methods:** `config()`, `bytesPerNode()` (`32 B`), `bytesPerRootNodePool()` (`sizeof(FixedNodePool)`), `planGreedy1Ply(rootState)`, `planAlphaBeta(rootState, plyDepth=0)`, `planMcts(rootState, seed=0x123456789ABCDEF0ull, maxThreads=0, plyDepthOverride=0, bus=nullptr, agentId=0, simTimeNs=0, domain=kGlobalDomain)`.

### A.4 `Engine/AI/TinyNeuralAI.hpp` (`namespace engine::ai`)
- **Enums:**
  - `NeuralQuantMode : uint8_t { Int8Symmetric = 0, Fp16 = 1 }`.
  - `NeuralActivation : uint8_t { Linear = 0, ReLU = 1, Tanh = 2, Sigmoid = 3, SiLU = 4 }`.
  - `NeuralLayerKind : uint8_t { Dense = 0, Gru = 1 }`.
- **Event (`TinyNeuralEngine::registerEvents(bus)`):** `NeuralTrajectoryFlushedEvent` (`kRingCapacity = 64u`): `{ sampleCount, totalBytes, checksumFnv64 }`.
- **Key Classes & Methods:**
  - `NeuralPolicyBuilder`: `setLimits(maxLayers, maxWidth, maxGruDim)`, `addDenseLayer(inDim, outDim, act, wF32, bF32)`, `addGruLayer(inDim, hiddenDim, wF32, bF32)`, `ok()`, `build()`.
  - `NeuralPolicyResource`: `policyId()`, `quantMode()`, `inputDim()`, `outputDim()`, `gruHiddenDim()`, `maxWorkWidth()`, `layerCount()`, `hasRecurrentGru()`, `valid()`, `memoryFootprintBytes()`, `evaluate(obs, out, GruHiddenState*=nullptr, NeuralEvalScratch*=nullptr)`, `evaluate(obs, out, span<float> hiddenSpan, NeuralEvalScratch*=nullptr)`.
  - `Fp32ReferencePolicy`: `addLayer(Fp32ReferenceLayer)`, `evaluate(obs, out, hidden)`.
  - `TinyNeuralEngine`: `config()`, `evaluateBatch(policy, obsBatch, obsStride, outBatch, outStride, agentCount, GruHiddenState*=nullptr, maxThreads=0)`, `evaluateCombatFootwork(policy, obs, hidden=nullptr)`, `evaluateLocomotionModulator(policy, obs, hidden=nullptr)`.
  - `ImitationReplayBuffer`: `clear()`, `capacity()`, `size()`, `totalRecorded()`, `record(sample)`, `chronologicalAt(idx)`, `exportRequiredBytes()`, `exportToBytes(dst, bus=nullptr, ...)`, `importFromBytes(src)`, `memoryFootprintBytes()`.

---

## Appendix B: Verification, Negative-Control & Roofline Gate Matrix (`FrontierAiCoreTest.cpp`)

| Test Suite | Subsystems Covered | Positive Proofs | Mandatory Negative Controls | Hard Roofline & Memory Gates |
|---|---|---|---|---|
| Suite 1 | All 4 mirrored configs | `loadDefaultConfig` clean for Influence, Utility, Lookahead, TinyNeural | Unknown key (`UnknownKey`), schema `99` (`SchemaVersionMismatch`), `fullConfidence < minObs` (`RangeViolation`) | Zero silent fallbacks |
| Suite 2 | `InfluenceMapDistrict` | Multi-layer stamping, block auto-reclaim to `0`, velocity-cone seed, mass conservation `== 1.0`, NEON carve + Bayes bump, 4-sector split, `1T == 18T` | Impassable wall holds `0.0` before & after 15 diffusion steps; blocked `LosCallback` clears `0` cells | `< 64 KiB` (`49.4 KiB`), `< 30 µs` (`2.24 µs`), `0` allocs |
| Suite 3 | `UtilityScorer` & `OpponentHabitModel` | All 6 NEON curves `< 2e-4` vs scalar, geo-mean parity (`4-axis == 1-axis`), `scoreActionBatch4` parity, `0`-thrash oscillation, HTN goal sync, habit adaptation, decay & reset | Hard `0`-veto collapses score to `0.0`; `< 3` obs gives `0` adaptation; `200×` spam strictly obeys every fairness cap | `0` allocs, `64 B` habit model, `24 B` selector state |
| Suite 4 | `TacticalLookaheadPlanner` | 3-ply Alpha-Beta & MCTS discover `BreachCover -> Punish` and `FeintHeavy -> Punish` over greedy 1-ply, `1T == 18T` bitwise identical | Indestructible cover (`destructible = 0`) forbids `BreachCover` and pivots cleanly to `FlankManeuver` | `< 100 µs` (`8.35 µs`), `0` allocs, `32 B/node`, `8 KiB/pool` |
| Suite 5 | `TinyNeuralAI` & `ImitationReplayBuffer` | INT8 MLP & multi-step GRU `< 0.03` vs FP32; FP16 `< 0.005`; 512-agent 18C GRU `1T == 18T` bitwise exact; footwork & locomotion bounds; ORNP binary round-trip | Flipping 1 byte in exported `ORNP` buffer fails FNV-1a checksum and returns `false` | `< 3 µs/agent` (`0.15`/`0.21 µs`), `<= 32 KiB` policy (`~7 KiB`), `0` allocs |
| Suite 6 | Opt-In ECS Composition | Isolated entities attach 1 trait each; `Entity::dispatch()` succeeds on attached entities; pure `fx::Effect` runs standalone | Plain entity `ePlain` holds `0 B` of AI components and returns `Delivery::Unhandled` | `0 B` / `0` cycles unattached |
| Suite 7 | UE 5.9 Memory Proof | Verifies `>= 20×` reduction on all 4 metrics (`25.9×` district, `56.9×` per-agent `216 B`, `32.0×` MCTS pool, `73.1×` GRU policy) | Fails build if any reduction ratio drops below `20.0×` | `25–73×` < UE 5.9 enforced |

---

## Appendix C: Deep Algorithmic Internals, SIMD Microarchitecture & Tuning Cookbooks

### C.1 `InfluenceMapDistrict`: `18 × 20` L1D Halo Stencil & Exact `49.4 KiB` Footprint Proof

#### L1D Halo Buffer Geometry (`diffuseSearchTile`)
Every `16 × 16` tile diffusion builds two `alignas(16)` stack buffers—`float hVal[18 * 20]` (`1,440 B`) and `float hWalk[18 * 20]` (`1,440 B`) = **`2,880 B` (`2.81 KiB`)** resident entirely in Apple Silicon's `128 KiB+` L1 data cache. Padding `kHaloStride = 20u` (multiple of 4 floats) keeps every 4-wide NEON row load cleanly aligned while eliminating all interior boundary branches:

```text
18 x 20 Halo Buffer Layout (kHaloStride = 20 floats, rows 0..17, cols 0..19)
Row  0: [pad] [    South Neighbor Tile Row 15 (cols 1..16)     ] [pad] [pad] [pad]
Row  1: [W0 ] [      Interior Tile Row  0 (cols 1..16)         ] [E0 ] [pad] [pad]
Row  2: [W1 ] [      Interior Tile Row  1 (cols 1..16)         ] [E1 ] [pad] [pad]
  ...
Row 16: [W15] [      Interior Tile Row 15 (cols 1..16)         ] [E15] [pad] [pad]
Row 17: [pad] [    North Neighbor Tile Row  0 (cols 1..16)     ] [pad] [pad] [pad]
         ^                                                        ^
       col 0 (West col 15)                                    col 17 (East col 0)
```

- **Fast-Path Row Walkability Extraction:** For each row `cy in [0..15]`, extracts 16 bits via `(tile.walkableBits[cy >> 2] >> ((cy & 3) << 4)) & 0xFFFFu`. If `rowBits == 0xFFFFu` (all walkable, common case), writes `1.0f` across all 16 columns in 4 NEON `vst1q_f32` stores with zero per-cell branches; if `rowBits == 0u` (solid interior block), skips writing `hWalk` completely since stack arrays zero-initialize.
- **Exact Branchless 4-Wide NEON Stencil:** For offset `o = (cy + 1) * 20 + 1 + cx` (`cx = 0, 4, 8, 12`):
  - `flux = (hVal[o-1] - vc) * hWalk[o-1]`
  - `flux = vfmaq_f32(flux, hVal[o+1] - vc, hWalk[o+1])`
  - `flux = vfmaq_f32(flux, hVal[o-20] - vc, hWalk[o-20])`
  - `flux = vfmaq_f32(flux, hVal[o+20] - vc, hWalk[o+20])`
  - `nextF = clamp(hWalk[o] * vfmaq_f32(vc, vBeta, flux), 0.0f, 65535.0f)`
  - Rounds nearest-to-even via `vcvtnq_u32_f32` → `vmovn_u32` → `vst1_u16` while simultaneously accumulating `tileSum` (`vaddw_u16`) and `tileMax` (`vmax_u16`).
- **Discrete Mass Conservation Proof:** For any pair of adjacent walkable cells $A, B$ ($w_A = w_B = 1$), the flux entering $A$ from $B$ is $+\beta(u_B - u_A)$ and the flux entering $B$ from $A$ is $+\beta(u_A - u_B) = -\beta(u_B - u_A)$. Summing over all walkable cells cancels every interior and cross-tile edge pairwise identically; edges touching a wall ($w_{\text{wall}} = 0$) contribute identically `0` flux on both sides!

#### Exact `49.4 KiB` District Memory Accounting (`tilesX=4, tilesY=4, blocks=80, scratch=16`)
| Member Allocation | Formula | Exact Bytes |
|---|---|---|
| `tiles_` (`std::vector<TileMeta>`) | `16 × 56 B` | `896 B` |
| `blocks_` (`std::vector<LayerTileBlock>`) | `80 × 512 B` | `40,960 B` (`40.00 KiB`) |
| `scratchBlocks_` (`std::vector<LayerTileBlock>`) | `16 × 512 B` | `8,192 B` (`8.00 KiB`) |
| `freeBlockStack_` (`std::vector<uint16_t>`) | `80 × 2 B` | `160 B` |
| `activeTilesScratch_` (`std::vector<uint16_t>`) | `16 × 2 B` | `32 B` |
| `tileStatsScratch_` (`std::vector<TileStepStat>`) | `16 × 8 B` | `128 B` |
| `sizeof(InfluenceMapDistrict)` | Fixed class fields & vector headers | `~200 B` |
| **Total District Footprint** | **`memoryFootprintBytes()`** | **`~50,568 B` (`49.38 KiB`, `25.9×` < UE 5.9's `1,280 KiB`)** |

---

### C.2 `UtilityAdaptiveAI`: NEON Transcendental Math & Response-Curve Authoring Cookbook

#### Inside `neonFastExp4` & `neonFastLog4` (`UtilityAdaptiveAI.hpp:285–327`)
To avoid scalar `libm` calls inside 4-wide NEON utility evaluation, `UtilityAdaptiveAI.hpp` ships self-contained range-reduced SIMD transcendentals:
1. **`neonFastExp4(x)` (`< 1e-6` relative error on `[-20, 20]`):**
   - Clamps $x \in [-40, 40]$.
   - Cody-Waite range reduction: $n = \text{round}(x \cdot \log_2 e)$ (`vrndnq_f32`), remainder $r = x - n \ln 2 \in [-0.347, +0.347]$ (`vfmsq_f32`).
   - Evaluates 5th-degree Horner polynomial $1 + r + \frac{r^2}{2} + \frac{r^3}{6} + \frac{r^4}{24} + \frac{r^5}{120}$ via 5 chained `vfmaq_f32` instructions.
   - Reconstructs $2^n$ directly in IEEE-754 float bits via `vshlq_n_s32(vaddq_s32(vcvtq_s32_f32(n), 127), 23)` and multiplies.
2. **`neonFastLog4(x)` (`< 2e-6` error for $x > 0$):**
   - Clamps $x \ge 10^{-12}$, extracts exponent `expI = (xi >> 23) - 127` and mantissa $m \in [1, 2)$.
   - Folds $m > \sqrt{2}$ (`1.41421356`) via `m *= 0.5f`, `expI += 1` so $m \in [\frac{1}{\sqrt{2}}, \sqrt{2}]$, bounding $|u| = |\frac{m-1}{m+1}| \le 0.1716$.
   - Evaluates $\ln(m) = 2u(1 + \frac{u^2}{3} + \frac{u^4}{5} + \frac{u^6}{7})$ in 3 `vfmaq_f32` ops and adds `expI * ln(2)`.

#### Practical Designer Response-Curve Cookbook

```text
1. Logistic Sweet-Spot Entry          2. Inverse Proximity Threat         3. Piecewise Engagement Band
   y=1 |         .----                   y=1 |*                              y=1 |      .----.
       |       .'                            | \                                 |     /      \
   0.5 |......*                              |  \                                |    /        \
       |    .'                               |   '---._                          |   /          \
   y=0 +---'------------ x=1             y=0 +---------'--- x=1              y=0 +--'------------'-- x=1
       0    0.5          1                   0  0.2         1                    0  0.2  0.5  0.8  1
```

| Tactical Concept | Axis Normalization (`0..1`) | Recommended `ResponseCurve` Factory | Rationale |
|---|---|---|---|
| **Melee Strike Readiness** | `1 - clamp01(dist / maxReach)` | `ResponseCurve::logistic(12.0f, 0.55f)` | Sharp S-curve activation as opponent enters sword range; smooth boundary avoids jitter. |
| **Stamina Desperation / Recover** | `selfStamina01` | `ResponseCurve::inverse(1.0f, 6.0f, 0.0f, 0.0f)` | Peaks at `1.0` when exhausted (`0.0`), drops steeply above `0.35` stamina. |
| **Preferred Ranged Band (`6–14 m`)** | `dist / 20.0f` | `ResponseCurve::piecewise({0.0f, 0.30f, 0.70f, 1.0f}, {0.10f, 1.0f, 1.0f, 0.05f})` | Flat `1.0` plateau across ideal band, tapers smoothly too-close and too-far. |
| **Hard Prerequisite Gate (Has Token)** | `hasToken ? 1.0f : 0.0f` | `ResponseCurve::linear(1.0f, 0.0f, 0.0f)` | Guarantees immediate `0.0` hard-veto whenever token is absent, bypassing geometric compensation. |
| **Execute Finisher Urgency** | `1 - oppHp01` | `ResponseCurve::quadratic(1.0f, 2.5f, 0.0f, 0.0f)` | Stays modest while opponent is healthy, surges aggressively below `30%` HP. |
| **Risk-Averse Cover Hold** | `incomingThreat01` | `ResponseCurve::logit(0.16f, 0.0f, 0.0f)` | High sensitivity near extremes (`0.05` safe vs `0.95` lethal), calm deadzone near `0.5`. |

---

### C.3 `TacticalLookaheadPlanner`: Complete 3-Ply Interaction Payoffs & Worked Trace

#### Worked Numerical Proof: Why 3-Ply Discovers `BreachCover -> Punish` Over Greedy `DirectStrike`
Consider `FrontierAiCoreTest` Scenario 1 (`breachScene`: AI HP `0.90`, Opp HP `0.55` behind destructible cover `protection01 = 0.72`, `flank = 0.0`, `hpEvalWeight = 3.2`, `killBonus = 4.0`, `gamma = 0.96`):
- **Greedy 1-Ply (`planGreedy1Ply`):**
  - `DirectStrike` deals `0.24 * (1 - 0.72) = 0.0672` HP (`+0.215` HP score) → immediate static advantage over `BreachCover`.
  - `BreachCover` deals **`0.0` HP** (`-0.22` AI stamina penalty = `-0.077` score!) → **Greedy 1-ply NEVER selects `BreachCover`.**
- **3-Ply MCTS / Alpha-Beta (`plyDepth = 3`):**
  - **Branch A (`DirectStrike` → Opp `HoldCover` → `DirectStrike`):** Total damage dealt across 2 AI attacks is only `2 × 0.0672 = 0.1344` HP (Opp survives at `0.416` HP, safely chips AI for `0.09` HP via `HoldCover`!). Final heuristic $\approx +1.35$.
  - **Branch B (`BreachCover` → Opp `CounterAttack/Reposition` → `FlushAdvance`):**
    1. Ply 1 (`BreachCover`): Destroys cover (`intact = 0`), sets `opp.exposedRecovery = true`.
    2. Ply 2 (Opp cannot `HoldCover` since cover is destroyed!; best reply deals `0.18` HP via `CounterAttack`, leaving `exposedRecovery` active).
    3. Ply 3 (`FlushAdvance`): Hits exposed target for **`0.52` HP** (or `HeavyStrike` for `0.38 × 1.75 = 0.665` HP → **LETHAL KILL**, triggering `killBonus = +4.0`!). Final discounted heuristic $\approx +4.9$ to $+5.8$!
  - **Result:** Both exact `planAlphaBeta(3)` and 18-core `planMcts(3)` decisively pick **`TacticalAction::BreachCover`**!
  - **Indestructible Negative Control (`cover.destructible = 0`):** `legalAiActionMask()` omits `BreachCover`; 3-ply automatically pivots to **`TacticalAction::FlankManeuver`** (Ply 1 orbits `+2.25 rad` → `flank > 0.65` bypasses frontal cover completely → Ply 3 lands full unmitigated `FlushAdvance`/`HeavyStrike`).

#### Worked Numerical Proof: Why 3-Ply Discovers `FeintHeavy -> Bait Parry -> Punish`
Against a parry-ready opponent (`opp.flags = kFlagAlive | kFlagParryReady`, `opp.hp01 = 0.50`):
- **Greedy 1-Ply:** `DirectStrike` gets parried (`ai.hp -= 0.14`, `ai.posture -= 0.25`), `HeavyStrike` gets parried (`ai.hp -= 0.22`, `ai.posture -= 0.35`), so greedy picks passive `RecoverStamina`/`FlankManeuver` and never sets up a kill.
- **3-Ply MCTS / Alpha-Beta:** Ply 1 `FeintHeavy` clears `opp.parryReady` and sets `opp.exposedRecovery = true` (0 direct HP). Even if Opp replies `Reposition`, `exposedRecovery` persists into Ply 3 where `FlushAdvance` (`0.52` HP) or `HeavyStrike` (`0.665` HP) kills the opponent outright (`+4.0` kill bonus)!

#### MCTS Parameter Scaling Guidelines
| Archetype Tier | `max_ply_depth` | `root_parallel_trees` | `iterations_per_root` | Total Rollouts | Pool Memory | Typical M5 Max Time |
|---|---|---|---|---|---|---|
| **Skirmisher / Lieutenant** | `3` | `8` | `24` | `192` | `8 KiB` stack/root | `~3.5 µs` |
| **Default Boss (JSON Default)** | `3–4` | `16` | `40` | `640` | `8 KiB` stack/root | **`8.35 µs`** |
| **Grand Duelist (Lifted Override)** | `4` | `48` | `64` | `3,072` | `48 × 512 × 32 B = 768 KiB` pre-alloc | `~35 µs` |
| **Exact 1v1 Deterministic Boss** | `3` | *(Alpha-Beta)* | *(exhaustive)* | `<= 256` leaves | Stack recursion only | `< 4 µs` |

---

### C.4 `TinyNeuralAI`: Exact Byte Calculator, PyTorch Gate-Order Gotcha & Offline Export Pipeline

#### Exact Shared Policy Size Calculation (`16 → 32 GRU → 32 SiLU → 8 Tanh` INT8)
| Layer | Dimensions `(rows × cols)` | Padded Stride (mult of 16) | INT8 Weights | FP32 Scales + Biases | Subtotal |
|---|---|---|---|---|---|
| **Layer 0 (GRU `16 → 32`)** | `96 × 48` (`3H × (in+H)`) | `48` | `4,608 B` | `96 × 8 B = 768 B` | `5,376 B` |
| **Layer 1 (Dense `32 → 32`)** | `32 × 32` | `32` | `1,024 B` | `32 × 8 B = 256 B` | `1,280 B` |
| **Layer 2 (Dense `32 → 8`)** | `8 × 32` | `32` | `256 B` | `8 × 8 B = 64 B` | `320 B` |
| **Resource Overhead** | `NeuralPolicyResource` + `3 × NeuralLayerDesc` | — | — | `~200 B` | `~200 B` |
| **Total Shared Policy** | Shared across `1,000+` agents! | — | `5,888 B` | `1,088 B` | **`~7.0 KiB` (`73.1×` < UE 5.9's `512 KiB`)** |

> **CRITICAL EXPORT GOTCHA — PyTorch `nn.GRU` Gate Ordering vs. OrraMetal `NeuralLayerKind::Gru`:**
> PyTorch's `torch.nn.GRU` stores weight matrices in **`(reset r, update z, candidate n)`** row order and splits input/hidden biases into `bias_ih` and `bias_hh` (where `n` multiplies `r * (W_hn @ h + b_hn)`).
> OrraMetal's `TinyNeuralAI.hpp` (lines 591–627) stores GRU rows in **`(update z, reset r, candidate n)`** order and applies `r` directly to `prevH` *before* the candidate projection (`concat = [x, r * prevH]`, standard Chung et al. 2014 formulation: $\tilde{h} = \tanh(W_n [x, r \odot h_{t-1}] + b_n)$).
> **Always permute `(r, z, n) -> (z, r, n)` and match the Chung et al. candidate formulation during training/export, then verify `maxAbsErr < 0.03f` (INT8) or `< 0.005f` (FP16) against `Fp32ReferencePolicy` in your cook pipeline!**

#### Offline RL / Imitation Recording & Tamper-Checked Export Recipe

```cpp
#include "Engine/AI/TinyNeuralAI.hpp"
#include "Engine/Core/EventBus.hpp"

void recordAndExportBossFootworkTrajectories( engine::events::EventBus& bus ) {
    using namespace engine::ai;
    TinyNeuralEngine::registerEvents( bus );

    // Pre-allocate ring once (1024 * 120 B = 120 KiB -> 0 allocs during gameplay!)
    ImitationReplayBuffer replay( /*capacity=*/1024u );

    // Inside 60 Hz combat loop (O(1), 0 heap allocs):
    ImitationSample sample{};
    sample.simTick  = 1200u;
    sample.agentId  = 7u;
    sample.policyId = 3u;
    sample.obsDim   = 16u;
    sample.actDim   = 6u;
    sample.reward   = 0.35f;
    sample.flags    = 0u; // Or ImitationSample::kFlagTerminal at encounter end
    // Fill sample.obs[0..15] from CombatFootworkObs::pack() and sample.action[0..5]
    replay.record( sample );

    // Between encounters: flush chronological ORNP binary blob with FNV-1a 64-bit checksum
    std::vector<std::byte> wire( replay.exportRequiredBytes() );
    const size_t bytesWritten = replay.exportToBytes( wire, &bus, /*simTimeNs=*/20'000'000'000ull );

    // Offline trainer or unit test verifies exact bit-level integrity:
    ImitationReplayBuffer verified( 1024u );
    const bool validChecksum = ( bytesWritten == wire.size() ) && verified.importFromBytes( wire );
    (void)validChecksum;
}
```

---

## Appendix D: Complete Verbatim Struct Field & Byte-Size Inventory

### D.1 `InfluenceMap.hpp` Structs

| Struct | Size / Alignment | Verbatim Fields & Defaults |
|---|---|---|
| `InfluenceLayerWeights` | `20 B` | `threat = 1.0f`, `lineOfFire = 1.0f`, `acousticResonance = 0.0f`, `weatherHazard = 0.5f`, `bayesianSearch = 0.0f` |
| `InfluenceLosCallback` | `16 B` | `Fn = bool(*)(void* ctx, V3 fromM, V3 toM) noexcept`, `fn = nullptr`, `ctx = nullptr`, `hasLos()`, `bind(callable)` |
| `VisionCarveStats` | `12 B` | `uint32_t cellsCleared = 0`, `float carvedProbabilityMass = 0.0f`, `float remainingProbabilityMass = 0.0f` |
| `SearchTargetResult` | `40 B` | `V3 targetPosM`, `float cellProbability`, `float score`, `uint32_t sectorBit`, `uint64_t claimedBitMask`, `uint16_t globalCellX`, `uint16_t globalCellY`, `bool valid` |
| `InfluenceEmitterComponent` | `24 B` (POD) | `float posRaw[3]`, `float radiusM = 6.0f`, `float strength01 = 1.0f`, `InfluenceLayer layer = Threat`, `uint8_t additive = 0`, `enabled = 1`, `pad = 0` |
| `SearchSectorClaimComponent` | `24 B` (POD) | `uint64_t claimedBitMask = 0`, `float targetPosRaw[3]`, `uint8_t sectorBit = 0`, `active = 0`, `uint16_t pad = 0` |

### D.2 `UtilityAdaptiveAI.hpp` Structs

| Struct | Size / Alignment | Verbatim Fields & Defaults |
|---|---|---|
| `ResponseCurve` | `52 B` (POD) | `ResponseCurveKind kind = Linear`, `uint8_t pad[3]`, `float slope = 1`, `exponent = 2`, `xShift = 0`, `yShift = 0`, `array<float,4> knotX`, `array<float,4> knotY` |
| `TacticalCounterModifiers` | `40 B` (POD) | `feintRate = 0`, `delayedSwingMixupProb = 0`, `flankLeftWeight = 1`, `flankRightWeight = 1`, `guardBreakPriority = 0`, `healPunishBonus = 0`, `expectedHealDistM = 6`, `antiRangedPressureBonus = 0`, `highGroundFlushBonus = 0`, `effectiveAdaptationScale = 0` |
| `UtilityConsideration` | `56 B` (POD) | `uint16_t axisId = 0`, `uint16_t pad = 0`, `ResponseCurve curve` |
| `UtilitySelectorState` | `24 B` (POD) | `uint16_t currentActionId = 0xFFFF`, `uint16_t currentHtnGoalId = 0`, `float holdElapsedSec = 0`, `float lastScore = 0`, `uint32_t switchCount = 0`, `uint32_t evalCount = 0`, `uint32_t pad = 0` |
| `UtilityDecision` | `16 B` | `uint16_t actionId = 0xFFFF`, `uint16_t htnGoalId = 0`, `float finalScore = 0`, `float rawScore = 0`, `bool switched = false`, `bool valid = false` |
| `UtilityAxisContext` | `128 B` (`alignas(16)`) | `std::array<float, 32> axes` |
| `UtilityBrainComponent` | `32 B` (POD) | `UtilitySelectorState state`, `uint32_t actionSetId = 0`, `uint8_t enabled = 1`, `uint8_t pad[3]` |
| `OpponentModelComponent` | `64 B` (POD) | `OpponentHabitModel model` |

### D.3 `TacticalLookahead.hpp` & `TinyNeuralAI.hpp` Structs

| Struct | Size / Alignment | Verbatim Fields & Defaults |
|---|---|---|
| `AbstractCover` | `28 B` (POD) | `posX`, `posY`, `normalX = 1`, `normalY = 0`, `hp01 = 1`, `protection01 = 0.85f`, `uint8_t intact = 1`, `destructible = 1`, `uint16_t pad` |
| `AbstractUnit` | `36 B` (POD) | `posX`, `posY`, `facingYawRad`, `hp01 = 1`, `posture01 = 1`, `stamina01 = 1`, `heavyCooldownSec = 0`, `breachCooldownSec = 0`, `uint8_t side = 0`, `coverIdx = 0xFF`, `flags = Alive\|HasToken`, `pad = 0` |
| `AbstractEncounterState` | `408 B` (POD) | `array<AbstractUnit, 8> units`, `array<AbstractCover, 4> covers`, `unitCount`, `coverCount`, `activeAiIdx = 0`, `primaryOpponentIdx = 1`, `meleeTokens = 1`, `heavyTokens = 1`, `turnSide = 0`, `ply = 0` |
| `TacticalPlanResult` | `84 B` | `TacticalAction bestAction`, `float expectedValue`, `uint32_t totalVisits`, `uint32_t totalNodesUsed`, `array<uint32_t, 8> actionVisits`, `array<float, 8> actionMeanValues`, `bool valid` |
| `TacticalLookaheadComponent` | `24 B` (POD) | `uint64_t seedSalt = 0x517CC1B727220A95ull`, `float replanIntervalSec = 0.35f`, `replanCooldownSec = 0`, `lastExpectedValue = 0`, `TacticalAction lastAction`, `uint8_t horizonPlies = 3`, `enabled = 1`, `pad = 0` |
| `GruHiddenState` | `128 B` (`alignas(16)`, POD) | `std::array<float, 32> h` |
| `NeuralLayerDesc` | `24 B` | `NeuralLayerKind kind`, `NeuralActivation activation`, `uint16_t inDim`, `outDim`, `paddedStride`, `uint32_t weightOffset`, `scaleOffset`, `biasOffset` |
| `CombatFootworkObs` | `64 B` | 16 normalized floats (`pack(std::array<float, 16>&)`) |
| `CombatFootworkAction` | `24 B` | `desiredRadialDeltaM`, `strafeVelocityMps`, `footworkCadence01`, `commitBias01`, `guardTension01`, `evadeLateralBias` |
| `LocomotionStyleModulation` | `32 B` | `trajectoryPosWeightScale`, `trajectoryFacingWeightScale`, `footPosWeightScale`, `footVelWeightScale`, `hipVelWeightScale`, `switchCostBenefitRatio = 0.88f`, `strideUrgency01 = 0.5f`, `crouchBlend01 = 0.0f` |
| `NeuralPolicyComponent` | `144 B` (`alignas(16)`, POD) | `GruHiddenState hidden` (`128 B`), `uint32_t policyId = 0`, `uint8_t enabled = 1`, `useRecurrent = 1`, `uint16_t pad[5]` |

---

## Appendix E: Production Cross-System Integration Patterns (Zero-Alloc C++20)

### E.1 Coupling `InfluenceMapDistrict` into `TacticalQuerySystem` via `CustomTacticalEvaluator`

Because `InfluenceMap.hpp` and `TacticalQuery.hpp` have zero forced include coupling, you bridge live Threat / Line-of-Fire avoidance and Bayesian unseen-target attraction into EQS scoring through `TacticalQuerySpec::customEval` (`0` heap allocations, `const noexcept`, thread-safe across all 18 cores):

```cpp
#include "Engine/AI/InfluenceMap.hpp"
#include "Engine/AI/TacticalQuery.hpp"

using namespace engine::ai;
using engine::core::V3;

struct InfluenceEqsContext {
    const InfluenceMapDistrict* district = nullptr;
    InfluenceLayerWeights dangerWeights{
        .threat            = 0.55f,
        .lineOfFire        = 0.85f,
        .acousticResonance = 0.00f,
        .weatherHazard     = 0.45f,
        .bayesianSearch    = 0.00f,
    };
    float searchAttractionWeight = 0.60f;

    // Returns [0..1]: high score for safe spots near high Bayesian search mass; 0 inside heavy LOF!
    float operator()( V3 candPosM, uint32_t /*candIdx*/ ) const noexcept {
        if ( !district )
            return 0.5f;
        const float danger = district->sampleComposite( candPosM, dangerWeights );
        const float safety = std::clamp( 1.0f - danger, 0.0f, 1.0f );
        const float searchP = district->sampleLayer( InfluenceLayer::BayesianSearchProbability, candPosM );
        // Amplify sparse cell probabilities (1/N scale) into [0..1] tactical pull
        const float searchBoost = std::clamp( searchP * 32.0f, 0.0f, 1.0f );
        return std::clamp( safety * ( 1.0f - searchAttractionWeight ) +
                           std::max( safety, searchBoost ) * searchAttractionWeight, 0.0f, 1.0f );
    }
};

TacticalQueryResult evaluateInfluenceAwareFlank( TacticalQuerySystem& tqs,
                                                 const InfluenceMapDistrict& district,
                                                 uint32_t agentId, V3 agentPos, V3 threatPos, V3 threatFwd ) {
    InfluenceEqsContext infCtx{ &district };
    TacticalQuerySpec spec{};
    spec.requesterAgentId     = agentId;
    spec.originM              = agentPos;
    spec.threatPosM           = threatPos;
    spec.threatForwardM       = threatFwd;
    spec.generatorMask        = tactical_gen::kCoverSegments | tactical_gen::kFlankingArcs;
    spec.weights.coverQuality = 0.35f;
    spec.weights.flankingAngle = 0.30f;
    spec.weights.customWeight = 0.45f; // Activates InfluenceEqsContext inside NEON scoreQuad()
    spec.customEval           = CustomTacticalEvaluator::bind( infCtx );
    return tqs.evaluate( spec, /*maxThreads=*/0u );
}
```

### E.2 18-Core Batch `UtilityScorer` Dispatch with 4-Wide NEON `scoreActionBatch4`

`UtilityAdaptiveAiConfig::parallelMinAgents` (`64`) specifies when to fan utility scoring across `engine::core::allCoreTeam()`. Each worker operates exclusively on its own agent's `UtilitySelectorState` and writes into disjoint output slots—preserving `1T == 18T` bitwise exactness and `0` heap allocations:

```cpp
#include "Engine/AI/UtilityAdaptiveAI.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"

#include <span>

using namespace engine::ai;

void evaluateUtilitySquadBatch18C( const UtilityScorer& scorer,
                                   const UtilityActionSet& sharedActionSet,
                                   std::span<const UtilityAxisContext> contexts,
                                   std::span<UtilitySelectorState> states,
                                   std::span<UtilityDecision> outDecisions,
                                   const TacticalCounterModifiers* sharedCounters,
                                   float dtSec,
                                   uint32_t maxThreads = 0u ) noexcept {
    const size_t n = std::min( { contexts.size(), states.size(), outDecisions.size() } );
    if ( n == 0u )
        return;

    auto evalOne = [&]( size_t i ) noexcept {
        // Note: pass EventBus* = nullptr during parallel phase; flush goal-change events serially after!
        outDecisions[i] = scorer.selectAction(
            sharedActionSet, contexts[i], states[i], dtSec, sharedCounters, /*bus=*/nullptr );
    };

    if ( n >= scorer.config().parallelMinAgents && maxThreads != 1u ) {
        engine::core::allCoreTeam().parallelForDeterministic( n, evalOne, maxThreads );
    } else {
        for ( size_t i = 0u; i < n; ++i )
            evalOne( i );
    }
}

// Ultra-fast 4-wide NEON single-action pre-screening across N agents (e.g., boss AoE trigger check)
void screenSingleActionNeon4( const UtilityScorer& scorer,
                              const UtilityActionDef& action,
                              std::span<const UtilityAxisContext> contexts,
                              std::span<float> outScores,
                              const TacticalCounterModifiers* counters = nullptr ) noexcept {
    const size_t n = std::min( contexts.size(), outScores.size() );
    size_t i = 0u;
    for ( ; i + 4u <= n; i += 4u ) {
        const UtilityAxisContext* ptrs[4] = {
            &contexts[i + 0u], &contexts[i + 1u], &contexts[i + 2u], &contexts[i + 3u]
        };
        scorer.scoreActionBatch4( action, ptrs, outScores.data() + i, counters );
    }
    for ( ; i < n; ++i )
        outScores[i] = scorer.scoreAction( action, contexts[i], counters );
}
```

### E.3 Translating Live World State into `AbstractEncounterState` & Event-Gated MCTS Replanning

Do not invoke `planMcts()` blindly every `120 Hz` tick for every grunt—reserve it for elites/bosses on a `TacticalLookaheadComponent::replanIntervalSec` (`0.35 s`) cadence **or** immediate event triggers (e.g., player raises parry guard, player takes cover, or cover breaches):

```cpp
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/TacticalQuery.hpp"
#include "Engine/AI/SquadDirector.hpp"

using namespace engine::ai;
using engine::core::V3;

struct LiveCombatSnapshot {
    V3    bossPosM{};
    float bossYawRad = 0.0f;
    float bossHp01 = 1.0f, bossPosture01 = 1.0f, bossStamina01 = 1.0f;
    float bossHeavyCdSec = 0.0f, bossBreachCdSec = 0.0f;
    V3    playerPosM{};
    float playerYawRad = 0.0f;
    float playerHp01 = 1.0f, playerPosture01 = 1.0f, playerStamina01 = 1.0f;
    bool  playerParryReady = false;
    bool  playerExposed = false;
    bool  playerGuarding = false;
    uint32_t bossAgentId = 1u;
};

[[nodiscard]] AbstractEncounterState buildAbstractEncounter( const LiveCombatSnapshot& live,
                                                             const CoverGraph& covers,
                                                             const SquadDirector& squads ) noexcept {
    AbstractEncounterState st{};
    st.unitCount          = 2u;
    st.activeAiIdx        = 0u;
    st.primaryOpponentIdx = 1u;
    st.meleeTokens = static_cast<uint8_t>( std::min<uint32_t>( 255u, squads.tokenCapacity( AttackTokenKind::Melee ) ) );
    st.heavyTokens = static_cast<uint8_t>( std::min<uint32_t>( 255u, squads.tokenCapacity( AttackTokenKind::Heavy ) ) );

    auto& ai = st.units[0];
    ai.posX              = live.bossPosM.x;
    ai.posY              = live.bossPosM.y;
    ai.facingYawRad      = live.bossYawRad;
    ai.hp01              = live.bossHp01;
    ai.posture01         = live.bossPosture01;
    ai.stamina01         = live.bossStamina01;
    ai.heavyCooldownSec  = live.bossHeavyCdSec;
    ai.breachCooldownSec = live.bossBreachCdSec;
    ai.side              = 0u;
    ai.coverIdx          = kNoCoverSlot;
    ai.setFlag( AbstractUnit::kFlagAlive, live.bossHp01 > 0.0f );
    ai.setFlag( AbstractUnit::kFlagHasToken,
                squads.hasAttackToken( live.bossAgentId, AttackTokenKind::Melee ) ||
                squads.hasAttackToken( live.bossAgentId, AttackTokenKind::Heavy ) );

    auto& opp = st.units[1];
    opp.posX         = live.playerPosM.x;
    opp.posY         = live.playerPosM.y;
    opp.facingYawRad = live.playerYawRad;
    opp.hp01         = live.playerHp01;
    opp.posture01    = live.playerPosture01;
    opp.stamina01    = live.playerStamina01;
    opp.side         = 1u;
    opp.coverIdx     = kNoCoverSlot;
    opp.setFlag( AbstractUnit::kFlagAlive, live.playerHp01 > 0.0f );
    opp.setFlag( AbstractUnit::kFlagParryReady, live.playerParryReady );
    opp.setFlag( AbstractUnit::kFlagExposedRecovery, live.playerExposed );
    opp.setFlag( AbstractUnit::kFlagGuarding, live.playerGuarding );

    // Pack up to 4 nearest intact CoverGraph segments within 12 m
    for ( const auto& seg : covers.segments() ) {
        if ( st.coverCount >= kMaxAbstractCovers )
            break;
        if ( !seg.intact() )
            continue;
        const V3 mid = seg.midpointM();
        const float dBoss = std::hypot( mid.x - live.bossPosM.x, mid.y - live.bossPosM.y );
        const float dPly  = std::hypot( mid.x - live.playerPosM.x, mid.y - live.playerPosM.y );
        if ( std::min( dBoss, dPly ) > 12.0f )
            continue;
        const V3 nrm = seg.normalM();
        const uint8_t cIdx = st.coverCount++;
        st.covers[cIdx] = AbstractCover{
            mid.x, mid.y, nrm.x, nrm.y, 1.0f, seg.quality01(), 1u,
            static_cast<uint8_t>( seg.structureId != 0u ? 1u : 0u ), 0u
        };
        if ( dPly < 1.5f && opp.coverIdx == kNoCoverSlot )
            opp.coverIdx = cIdx;
        else if ( dBoss < 1.5f && ai.coverIdx == kNoCoverSlot )
            ai.coverIdx = cIdx;
    }
    return st;
}

bool tickBossLookahead( const TacticalLookaheadPlanner& planner,
                        TacticalLookaheadComponent& comp,
                        const AbstractEncounterState& st,
                        float dtSec,
                        bool urgentCombatInterrupt,
                        uint64_t frameTick,
                        engine::events::EventBus* bus = nullptr,
                        uint32_t bossAgentId = 1u ) noexcept {
    if ( !comp.enabled )
        return false;
    comp.replanCooldownSec = std::max( 0.0f, comp.replanCooldownSec - dtSec );
    if ( !urgentCombatInterrupt && comp.replanCooldownSec > 0.0f )
        return false;

    const uint64_t seed = ( frameTick * 0x9E3779B97F4A7C15ull ) ^ comp.seedSalt;
    const TacticalPlanResult res = planner.planMcts( st, seed, /*maxThreads=*/0u, comp.horizonPlies, bus, bossAgentId );
    if ( !res.valid )
        return false;
    comp.lastAction        = res.bestAction;
    comp.lastExpectedValue = res.expectedValue;
    comp.replanCooldownSec = comp.replanIntervalSec;
    return true;
}
```

### E.4 Cook-Time Neural Quantization Gate (`Int8Symmetric` vs. Auto-Promotion to `Fp16`)

Run this zero-dependency cook-time validation gate whenever exporting trained weights so quantization drift never silently degrades boss footwork or locomotion style:

```cpp
#include "Engine/AI/TinyNeuralAI.hpp"

#include <cmath>
#include <cstdio>

using namespace engine::ai;

struct QuantizationGateReport {
    NeuralPolicyResource policy{};
    float maxAbsErrVsFp32 = 0.0f;
    size_t footprintBytes = 0u;
    bool promotedToFp16 = false;
    bool passed = false;
};

QuantizationGateReport cookAndValidatePolicy( uint32_t policyId,
                                              const std::vector<Fp32ReferenceLayer>& trainedLayers,
                                              const TinyNeuralAiConfig& cfg,
                                              float int8Tolerance = 0.03f,
                                              float fp16Tolerance = 0.005f ) {
    QuantizationGateReport rep{};
    Fp32ReferencePolicy ref{};
    for ( const auto& L : trainedLayers )
        ref.addLayer( L );

    auto buildMode = [&]( NeuralQuantMode mode ) -> NeuralPolicyResource {
        NeuralPolicyBuilder b( policyId, mode, cfg );
        for ( const auto& L : trainedLayers ) {
            if ( L.kind == NeuralLayerKind::Dense )
                b.addDenseLayer( L.inDim, L.outDim, L.activation, L.weights, L.bias );
            else
                b.addGruLayer( L.inDim, L.outDim, L.weights, L.bias );
        }
        return b.ok() ? b.build() : NeuralPolicyResource{};
    };

    auto measureMaxErr = [&]( const NeuralPolicyResource& pol ) -> float {
        if ( !pol.valid() )
            return 1e9f;
        std::vector<float> obs( pol.inputDim(), 0.0f );
        std::vector<float> outRef( pol.outputDim(), 0.0f );
        std::vector<float> outQ( pol.outputDim(), 0.0f );
        DynamicGruHiddenState hRef( std::max<size_t>( 1u, pol.gruHiddenDim() ) );
        DynamicGruHiddenState hQ( std::max<size_t>( 1u, pol.gruHiddenDim() ) );
        NeuralEvalScratch scr{};
        scr.reserveFor( pol.maxWorkWidth(), pol.gruHiddenDim() );

        float maxErr = 0.0f;
        uint64_t rng = 0x20261216ull ^ uint64_t( policyId );
        for ( int step = 0; step < 64; ++step ) {
            if ( ( step & 7 ) == 0 ) { hRef.reset(); hQ.reset(); } // 8-step recurrent sequences
            for ( float& x : obs ) {
                rng = ( rng + 0x9E3779B97F4A7C15ull );
                uint64_t z = ( rng ^ ( rng >> 30 ) ) * 0xBF58476D1CE4E5B9ull;
                z = ( z ^ ( z >> 27 ) ) * 0x94D049BB133111EBull;
                const double u = double( ( z ^ ( z >> 31 ) ) >> 11 ) * ( 1.0 / double( 1ull << 53 ) );
                x = static_cast<float>( u * 2.0 - 1.0 );
            }
            ref.evaluate( obs, outRef, hRef.h );
            pol.evaluate( obs, outQ, hQ.h, &scr );
            for ( size_t k = 0u; k < outQ.size(); ++k )
                maxErr = std::max( maxErr, std::fabs( outQ[k] - outRef[k] ) );
        }
        return maxErr;
    };

    if ( !cfg.preferFp16Weights ) {
        NeuralPolicyResource i8 = buildMode( NeuralQuantMode::Int8Symmetric );
        const float errI8 = measureMaxErr( i8 );
        if ( i8.valid() && errI8 < int8Tolerance ) {
            rep.policy          = std::move( i8 );
            rep.maxAbsErrVsFp32 = errI8;
            rep.footprintBytes  = rep.policy.memoryFootprintBytes();
            rep.passed          = true;
            return rep;
        }
    }

    // Automatic fallback / promotion to FP16 when weights have high outlier kurtosis
    NeuralPolicyResource f16 = buildMode( NeuralQuantMode::Fp16 );
    const float errF16 = measureMaxErr( f16 );
    rep.policy          = std::move( f16 );
    rep.maxAbsErrVsFp32 = errF16;
    rep.footprintBytes  = rep.policy.memoryFootprintBytes();
    rep.promotedToFp16  = true;
    rep.passed          = rep.policy.valid() && ( errF16 < fp16Tolerance );
    return rep;
}
```

---

## Appendix F: Resource-vs-Instance Class Diagram, Numerical Edge Cases & Seed Hygiene

### F.1 Decima Resource-vs-Instance & Opt-In ECS Class Hierarchy

```mermaid
classDiagram
    class InfluenceMapDistrict {
        -vector~TileMeta~ tiles_
        -vector~LayerTileBlock~ blocks_
        -vector~LayerTileBlock~ scratchBlocks_
        +seedBayesianSearch() uint32_t
        +carveVisionFrustum() VisionCarveStats
        +tick(dtSec, maxThreads) void
        +findHighestProbabilitySearchTarget() SearchTargetResult
    }
    class InfluenceEmitterComponent {
        +float posRaw[3]
        +float radiusM
        +float strength01
        +InfluenceLayer layer
        +receive(QueryInfluenceContributionMsg)
    }
    class SearchSectorClaimComponent {
        +uint64_t claimedBitMask
        +float targetPosRaw[3]
        +uint8_t sectorBit
    }
    InfluenceMapDistrict <.. InfluenceEmitterComponent : "24 B opt-in trait"
    InfluenceMapDistrict <.. SearchSectorClaimComponent : "24 B opt-in trait"

    class UtilityScorer {
        +applyGeometricCompensation() float
        +scoreAction() float
        +scoreActionBatch4() void
        +selectAction() UtilityDecision
        +syncGoalToHtnWorldState() void
    }
    class UtilityActionSet {
        +array~UtilityActionDef,16~ actions
        +vector~UtilityActionDef~ extraActions
        +configureLimits(cfg) void
    }
    class UtilityBrainComponent {
        +UtilitySelectorState state
        +uint32_t actionSetId
        +receive(SelectUtilityGoalMsg)
    }
    class OpponentHabitModel {
        +observeAction() void
        +tickDecay() void
        +computeCounterModifiers() TacticalCounterModifiers
        +resetForNewEncounter() void
    }
    UtilityScorer --> UtilityActionSet : "shared immutable resource"
    UtilityScorer --> UtilityBrainComponent : "32 B opt-in trait"
    UtilityScorer ..> OpponentHabitModel : "64 B fairness-capped mods"

    class TacticalLookaheadPlanner {
        -vector~RootAggregateSlot~ extRootSlots_
        -vector~MctsNode~ extNodePools_
        +planGreedy1Ply() TacticalPlanResult
        +planAlphaBeta() TacticalPlanResult
        +planMcts() TacticalPlanResult
    }
    class TacticalLookaheadComponent {
        +uint64_t seedSalt
        +float replanIntervalSec
        +TacticalAction lastAction
        +uint8_t horizonPlies
        +receive(PlanTacticalActionMsg)
    }
    TacticalLookaheadPlanner <.. TacticalLookaheadComponent : "24 B opt-in trait"

    class NeuralPolicyResource {
        -vector~NeuralLayerDesc~ layers_
        -vector~int8_t~ weightsI8_
        -vector~uint16_t~ weightsF16_
        -vector~float~ rowScales_
        -vector~float~ biases_
        +evaluate(obs, out, hidden, scratch) void
    }
    class TinyNeuralEngine {
        +evaluateBatch() void
        +evaluateCombatFootwork() CombatFootworkAction
        +evaluateLocomotionModulator() LocomotionStyleModulation
    }
    class NeuralPolicyComponent {
        +GruHiddenState hidden
        +uint32_t policyId
        +receive(EvaluateNeuralPolicyMsg)
    }
    TinyNeuralEngine --> NeuralPolicyResource : "~7 KiB shared resource"
    NeuralPolicyResource <.. NeuralPolicyComponent : "144 B opt-in trait (128 B GRU)"
```

### F.2 Numerical Edge-Case & Safety Contract Across All Four Headers

| Subsystem | Edge Condition | Guaranteed Safe Behavior |
|---|---|---|
| **`InfluenceMapDistrict`** | Out-of-bounds `worldPosM` passed to `sampleLayer()` / `sampleComposite()` | Returns `0.0f` cleanly without touching `tiles_`. |
| **`InfluenceMapDistrict`** | `seedBayesianSearch()` when Gaussian weights fall below `0.02f` on all neighbors | Guaranteed fallback stamps `40960u` onto the walkable LKP cell so `totalProbabilityMass() == 1.0f`. |
| **`InfluenceMapDistrict`** | `dtSec <= 0.0f` or `totalSearchMass_ == 0u` in `tick()` | Immediate no-op (`0` blocks touched, `0` work). |
| **`UtilityAdaptiveAI`** | `NaN` or `±Inf` produced inside any `ResponseCurve` | `std::isfinite(out) ? std::clamp(out, 0.0f, 1.0f) : 0.0f` guarantees finite `[0, 1]`. |
| **`UtilityAdaptiveAI`** | `OpponentHabitModel::resetForNewEncounter(id, 0.99f)` | Clamps `carryOverFraction` strictly to `[0.0f, 0.35f]` so old encounter bias never hard-locks a new fight. |
| **`TacticalLookaheadPlanner`** | `rootState.isTerminal()` or `legalAiActionMask == 0u` | Returns `TacticalPlanResult{ .valid = false }` without touching `allCoreTeam()`. |
| **`TacticalLookaheadPlanner`** | Two units at exact same `(x, y)` (`d <= 1e-4f`) | `computeFlankFactor()` and `hasActiveCoverProtection()` return `0.0f` / `false` with zero division-by-zero. |
| **`TinyNeuralAI`** | All-zero observation vector (`maxAbs <= 1e-8f`) in INT8 mode | `quantizeInputSymmetricI8()` memsets `outXq = 0` and returns `xScale = 0.0f`, avoiding `127.0f / 0.0f` NaN. |
| **`TinyNeuralAI`** | `NeuralPolicyBuilder` called with dimension mismatch (`prevOut != nextIn`) or exceeding limits | Sets internal `ok_ = false`, turns subsequent `add*Layer()` calls into no-ops, and fails `ok()` deterministically. |
| **`ImitationReplayBuffer`** | Ring wraps past `capacity` (`totalRecorded > capacity`) | `chronologicalAt(0)` always resolves `(writeHead_ + idx) % capacity_`, exporting the exact newest `capacity` samples in strict chronological order. |

### F.3 Deterministic PRNG & Seed-Salting Hygiene (`TacticalLookaheadPlanner`)

Every MCTS root tree $r \in [0, \text{effRoots}-1]$ derives an independent 64-bit seed via Weyl golden-ratio striding:
$$\text{rSeed}_r = \text{seed} \oplus \left((r + 1) \cdot \texttt{0x9E3779B97F4A7C15ull}\right)$$
and feeds `DeterministicRng` (SplitMix64 initialized with `rSeed ^ 0xA0761D6478BD642Full`). Never replace this with `std::rand()`, `std::mt19937` shared across threads, or wall-clock `std::chrono` seeds in gameplay—deterministic frame-tick + `TacticalLookaheadComponent::seedSalt` seeding guarantees replay lockstep, reproducible bug repros, and exact `1T == 18T` verification.
