# Composable 5-Sense AI & Optional Bayesian Sensory Cortex

> **Module Mirror:** `OrraMetal/Engine/AI/Senses/{SensoryCommon,SightSense,HearingSense,SmellSense,TouchSense,TasteSense,SensoryCortex}.hpp`  
> **Mirrored Configs:** `OrraMetal/Engine/Config/AI/Senses/{sensory_common,sight_sense,hearing_sense,smell_sense,touch_sense,taste_sense,sensory_cortex}_config.json`  
> **Verification Suite:** `OrraMetal/tests/ComposableSensesTest.cpp`  
> **Related Manuals:** [HTN Planner & Core Tactics](../HtnPlannerAndCoreTactics.md) · [Frontier Influence, Utility, MCTS & Tiny Neural AI](../FrontierInfluenceUtilityMctsAndNeural.md) · [Living-World A-Life, Pacing, Affordances & Arena](../LivingWorldALifeAndArena.md)

OrraMetal replaces monolithic, one-size-fits-all perception components with **five independent, physically modeled sensory systems** (`Sight`, `Hearing`, `Smell`, `Touch`, `Taste`) and an **optional Bayesian `SensoryCortex`** (`namespace engine::ai::senses`). Every sense compiles and executes completely standalone via Decima ECS component traits, immutable deduplicated species `*Profile` resources, fixed-size **64-byte `SensoryObservation`** streams, typed `EventBus` messages, pure `fx::Effect` combinators, and **4-wide ARM64 NEON + 18-core M5 Max `allCoreTeam()` parallelism with 0 steady-state heap allocations and bitwise `1T == 18T` determinism**.

---

## 1. Opt-In Composition Architecture & Exact Byte Budgets (`100 B` to `588 B`)

Biological creatures and engineered sensors do not share uniform organs. Attaching only the components an entity physically possesses guarantees that every omitted sense—and `SensoryCortex` itself—allocates **0 bytes** in the ECS component pool (`registry.capacity<T>() == 0u`) and burns **0 CPU cycles** (`system.lastEvaluatedCount() == 0u`).

### 1.1 Exact Per-Component & Primitive Byte Scorecard

Every component and transport struct is verified at compile time with `static_assert(sizeof(...) == ...)` and `static_assert(std::is_trivially_copyable_v<...>)`:

| Type | Header | Exact Size | ECS Trait(s) | Shared Immutable Resource | Key Payload |
|---|---|---:|---|---|---|
| `SensoryPoseComponent` | `SensoryCommon.hpp` | **32 B** | `SensorySpatialTrait` | — | World XYZ, unit forward, Q0.01 vel (`cm/s`), `teamId` |
| `SenseEmitterTag` | `SensoryCommon.hpp` | **16 B** | `SenseEmitterTrait` | — | Emitter ID, `teamId`, tag, `modalityMask`, `emissionScale` |
| `SensoryObservation` | `SensoryCommon.hpp` | **64 B** | *(value / EventBus)* | — | Entity pair, est pos, bearing, uncertainty, tag, flags |
| `ScentPuff` | `SmellSense.hpp` | **48 B** | *(plume pool)* | — | Pos, vel, source, concentration, Gaussian sigma, age, tag |
| `SightSenseComponent` | `SightSense.hpp` | **68 B** | `SensoryReceiverTrait`, `SightSenseTrait` | `SightProfile` | Adaptation, glare, focus bias, primary target, cone, band |
| `HearingSenseComponent` | `HearingSense.hpp` | **68 B** | `SensoryReceiverTrait`, `HearingSenseTrait` | `HearingProfile` | TTS dB, bearing, ITD/ILD cone rad, SNR dB, band, bounces |
| `SmellSenseComponent` | `SmellSense.hpp` | **68 B** | `SensoryReceiverTrait`, `SmellSenseTrait` | `SmellProfile` | Habituation, odor load, upwind `chemotaxisDir`, peak conc |
| `TouchSenseComponent` | `TouchSense.hpp` | **68 B** | `SensoryReceiverTrait`, `TouchSenseTrait` | `TouchProfile` | `skinTempDeltaC`, radiant flux, seismic accel, air shear, zone |
| `TasteSenseComponent` | `TasteSense.hpp` | **72 B** | `SensoryReceiverTrait`, `TasteSenseTrait` | `TasteProfile` | Palatability, blood freshness + inline 32 B 8-slot aversion ring |
| `SensoryCortexComponent` | `SensoryCortex.hpp` | **212 B** | `SensoryReceiverTrait`, `SensoryCortexTrait` | `CortexProfile` | Attention dir, overload, emergent tag + 4 x 40 B `FusedBelief` |

### 1.2 Canonical Archetype Byte-Cost Composition vs. UE 5.9 (`16,384 B`)

Baseline UE 5.9 comparison (`ComposableSensesTest.cpp` line 1368): `UAIPerceptionComponent` + sense configs + `TMap` + `UObject` overhead = `~16,384 B/actor` (`16 KiB`). Even a fully equipped 5-sense + Cortex apex predator stays **`27.9x` smaller** than UE 5.9!

| Archetype | Attached Components | Total Bytes / Entity | Omitted Systems (0 B / 0 Cycles) | Reduction vs. UE 5.9 |
|---|---|---:|---|---:|
| **Acoustic Tripwire** | `Pose (32)` + `Hearing (68)` | **100 B** | Sight, Smell, Touch, Taste, Cortex | **163.8x smaller** |
| **Seismic Floor Trap** | `Pose (32)` + `Touch (68)` (`kTouchSeismic` only) | **100 B** | Sight, Hearing, Smell, Taste, Cortex | **163.8x smaller** |
| **Foraging Rodent (Reactive)** | `Pose (32)` + `Sight (68)` + `Hearing (68)` + `Smell (68)` + `Touch (68)` + `Taste (72)` | **376 B** | Cortex (standalone reflexes) | **43.6x smaller** |
| **Blind Subterranean Hunter** | `Pose (32)` + `Hearing (68)` + `Smell (68)` + `Touch (68)` + `Cortex (212)` | **448 B** | Sight, Taste | **36.6x smaller** |
| **Human Guard** | `Pose (32)` + `Sight (68)` + `Hearing (68)` + `Touch (68)` + `Cortex (212)` | **448 B** | Smell, Taste | **36.6x smaller** |
| **Full 5-Sense + Cortex Predator** | `Pose (32)` + `Sight (68)` + `Hearing (68)` + `Smell (68)` + `Touch (68)` + `Taste (72)` + `Cortex (212)` | **588 B** | None (all 5 senses + Bayesian fusion) | **27.9x smaller** |

#### ASCII Per-Archetype Component Byte Bar Breakdown (`100 B` to `588 B`)

```text
Acoustic Tripwire       [Pose 32][Hear 68]                                                     = 100 B (163.8x < UE 5.9)
Foraging Rodent         [Pose 32][Sight 68][Hear 68][Smell 68][Touch 68][Taste 72]             = 376 B ( 43.6x < UE 5.9)
Blind Subterranean      [Pose 32][Hear 68][Smell 68][Touch 68][SensoryCortex 212 B           ] = 448 B ( 36.6x < UE 5.9)
Human Guard             [Pose 32][Sight 68][Hear 68][Touch 68][SensoryCortex 212 B           ] = 448 B ( 36.6x < UE 5.9)
Full 5-Sense + Cortex   [Pose 32][Sight 68][Hear 68][Smell 68][Touch 68][Taste 72][Cortex 212] = 588 B ( 27.9x < UE 5.9)
UE 5.9 Perception Actor [====================================================================> 16,384 B (~27.9x to 163.8x larger)]
```

### 1.3 Opt-In 5-Sense Budget Selection Decision Tree

```mermaid
flowchart TD
    Start["Select Sensory Architecture for Entity"] --> Q0{"Single-stimulus mechanical sensor or trap?"}
    Q0 -->|"Sound trigger"| TripA["Acoustic Tripwire: Pose + Hearing (100 B, 163.8x < UE)"]
    Q0 -->|"Ground vibration trigger"| TripB["Seismic Sensor: Pose + Touch(kTouchSeismic) (100 B)"]
    Q0 -->|No| Q1{"Needs biological vision (Photopic/Scotopic/UV/Thermal)?"}

    Q1 -->|Yes| AddSight["Add SightSenseComponent (+68 B)"]
    Q1 -->|No| BlindPath["Skip Sight (0 B, 0 LOS rays)"]

    AddSight --> Q2{"Needs sound, ultrasonic, or portal hearing?"}
    BlindPath --> Q2
    Q2 -->|Yes| AddHear["Add HearingSenseComponent (+68 B)"]
    Q2 -->|No| Q3

    AddHear --> Q3{"Tracks wind plumes, smoke, or blood trails?"}
    Q3 -->|Yes| AddSmell["Add SmellSenseComponent (+68 B)"]
    Q3 -->|No| Q4

    AddSmell --> Q4{"Needs neck-brush, seismic stone/mud, blade air-wake, or heat?"}
    Q4 -->|Yes| AddTouch["Add TouchSenseComponent (+68 B)"]
    Q4 -->|No| Q5

    AddTouch --> Q5{"Forages bait, learns toxin aversion, or samples blood age?"}
    Q5 -->|Yes| AddTaste["Add TasteSenseComponent (+72 B incl. 8-slot ring)"]
    Q5 -->|No| Q6

    AddTaste --> Q6{"Needs Bayesian cross-modal fusion, FireNearby, Overload, or Sight focus routing?"}
    Q6 -->|Yes| AddCortex["Add SensoryCortexComponent (+212 B -> 448..588 B total)"]
    Q6 -->|No| Standalone["Read sense components directly or drain SensoryStimulusEvent (100..376 B)"]
```

### 1.4 Full Multi-Sense to Gameplay AI Execution Pipeline

```mermaid
flowchart LR
    subgraph WorldEnv["World Stimuli & Environment"]
        ENV["SensoryEnvironment (Lux, Fog, Rain, Wind, Humidity, Temp, Noise)"]
        MAT["MaterialTraits (Seismic Impedance & Damping)"]
        AUD["Audio Portals / Flashes / Plumes / Bait / Contacts"]
    end

    subgraph FiveSenses["5 Independent Sense Systems (4-Wide NEON + 18C)"]
        SI["SightSenseSystem (68 B/ent, Time-Sliced LOS)"]
        HE["HearingSenseSystem (68 B/ent, 5-Band + ITD/ILD)"]
        SM["OlfactoryPlumeField (68 B/ent + 48 B/puff)"]
        TO["SomatosensorySystem (68 B/ent, 4 Sub-Channels)"]
        TA["GustatorySystem (72 B/ent, Garcia Aversion)"]
    end

    subgraph Fusion["Optional Fusion & Dispatch"]
        STREAM["64 B SensoryObservation Stream / EventBus (SensoryStimulusEvent)"]
        CX["SensoryCortexSystem (212 B/ent, Bayesian Log-Odds + Attention)"]
    end

    subgraph Downstream["Downstream AI Consumers"]
        HTN["htn::WorldState (CortexHtnRelations)"]
        PERC["PerceptionSystem (forwardObservationToPerception)"]
        SOCIAL["SocialMemoryWorld (Witness Rumors & Morale)"]
        SQUAD["SquadDirector & 18C CrowdSteering ORCA"]
    end

    ENV --> SI & HE & SM & TO & TA
    MAT --> TO
    AUD --> SI & HE & SM & TO & TA

    SI & HE & SM & TO & TA --> STREAM
    STREAM --> CX
    STREAM -.->|"Standalone bridge"| PERC
    CX -->|"setFocusBias (ONLY if Sight attached)"| SI
    CX -->|"CortexFusedCueEvent"| SOCIAL
    CX -->|"syncToHtnWorldState"| HTN
    HTN --> SQUAD
```

### 1.5 Seven-Header Decima Resource / Instance Class Diagram

```mermaid
classDiagram
    class SensoryCommon {
        +SensoryObservation (64 B)
        +SensoryPoseComponent (32 B)
        +SenseEmitterTag (16 B)
        +SensoryStimulusEvent (64 B, ring 512)
        +QuerySensoryStatusMsg
        +ObservationStream
        +forwardObservationToPerception()
    }
    class SightSenseSystem {
        +vector~SightProfile~ profiles_
        +vector~LosCandidate~ candidatesFlat_
        +vector~LosCacheEntry~ losCacheFlat_
        +tick(reg, dt, env, losCb, bus)
    }
    class HearingSenseSystem {
        +vector~HearingProfile~ profiles_
        +vector~AcousticEvent~ events_
        +tick(reg, dt, env, bus)
    }
    class OlfactoryPlumeField {
        +vector~SmellProfile~ profiles_
        +vector~ScentPuff~ puffs_ (48 B each)
        +stepPlumes(dt, env, windCb)
        +tick(reg, dt, env, windCb, wallCb, bus)
    }
    class SomatosensorySystem {
        +vector~TouchProfile~ profiles_
        +vector~SeismicImpulseEvent~ seismic_
        +vector~ThermalSource~ thermalSources_
        +tick(reg, dt, env, thermalLos, bus)
    }
    class GustatorySystem {
        +vector~TasteProfile~ profiles_
        +vector~ChemoContactEvent~ contacts_
        +vector~TasteAversionEntry~ extraAversions_
        +tick(reg, dt, env, bus)
    }
    class SensoryCortexSystem {
        +vector~CortexProfile~ profiles_
        +vector~FusedBelief~ extraBeliefsByEntity_
        +drainFromEventBus(bus, cursor)
        +tick(reg, dt, simTime, bus)
        +syncToHtnWorldState(reg, ws, rels)
    }

    SensoryCommon <.. SightSenseSystem : "emits 64 B SensoryObservation"
    SensoryCommon <.. HearingSenseSystem : "emits 64 B SensoryObservation"
    SensoryCommon <.. OlfactoryPlumeField : "emits 64 B SensoryObservation"
    SensoryCommon <.. SomatosensorySystem : "emits 64 B SensoryObservation"
    SensoryCommon <.. GustatorySystem : "emits 64 B SensoryObservation"
    SightSenseSystem <.. SensoryCortexSystem : "routes setFocusBias (if attached)"
    HearingSenseSystem ..> SensoryCortexSystem : "SensoryStimulusEvent"
    OlfactoryPlumeField ..> SensoryCortexSystem : "SensoryStimulusEvent"
    SomatosensorySystem ..> SensoryCortexSystem : "SensoryStimulusEvent"
    GustatorySystem ..> SensoryCortexSystem : "SensoryStimulusEvent"
```

---

## 2. Shared Sensory Contract (`Engine/AI/Senses/SensoryCommon.hpp`)

**Header:** `#include "Engine/AI/Senses/SensoryCommon.hpp"`  
**Namespace:** `engine::ai::senses`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/sensory_common_config.json`  
**Physical Constants:** `kSensoryPi = 3.14159265f`, `kSensorySpeedOfSoundMps = 343.0f`, `kSensoryStefanBoltzmann = 5.670374419e-8f`, `kSensoryAirDensityKgM3 = 1.225f`.

### 2.1 Exact Byte Layouts: `SensoryObservation` (`64 B`), `SensoryPoseComponent` (`32 B`), `SenseEmitterTag` (`16 B`)

```text
SensoryObservation (sizeof == 64 B exact -> 2 observations per 128 B M5 Max cache line!):
Offset  Size  Field                   Encoding / Semantics
------  ----  ----------------------  ---------------------------------------------------------------
0x00     8 B  observerEntity          engine::ecs::Entity (index + generation) of perceiver
0x08     8 B  sourceEntity            engine::ecs::Entity of stimulus origin (may be null/anonymous)
0x10    12 B  estimatedPos[3]         float[3] perceived world position (portal pos if diffracted!)
0x1C    12 B  bearing[3]              float[3] unit bearing from observer toward stimulus / upwind
0x28     4 B  uncertaintyRadiusM      float 1-sigma spatial uncertainty radius (m)
0x2C     4 B  intensity               float normalized stimulus intensity [0..1]
0x30     4 B  confidence              float single-modality detection confidence [0..1]
0x34     4 B  timestampSec            float simTimeSec of observation
0x38     2 B  chemicalOrSemanticTag   uint16_t SensoryTag (1..15 chemical, 32..60 semantic/emergent)
0x3A     2 B  auxMetricQ12            uint16_t Q4.12 [0..15.9997] (band/coneRad/conc/accel/freshness)
0x3C     1 B  modality                SenseModality enum (0..8)
0x3D     1 B  subChannel              uint8_t coneZone / HearingBand / chemSlot / AnatomicalZone / TasteCh
0x3E     1 B  flags                   [0:Valid | 1:Threat | 2:UpwindGrad | 3:Aversive | 4:Overload | 5:Diffracted]
0x3F     1 B  pad                     Alignment padding
------  ----
Total:  64 B  (SensoryStimulusEvent wraps SensoryObservation directly: sizeof == 64 B, kRingCapacity == 512)

SensoryPoseComponent (sizeof == 32 B, 4 per cache line):
  0x00 float posM[3] (12 B) | 0x0C float forward[3] (12 B) | 0x18 int16_t velCmps[3] (6 B, +/-327.67 m/s) | 0x1E uint16_t teamId (2 B)

SenseEmitterTag (sizeof == 16 B, 8 per cache line):
  0x00 uint32_t emitterId | 0x04 uint16_t teamId | 0x06 uint16_t chemicalOrSemanticTag
  0x08 uint16_t modalityMask | 0x0A uint16_t flags | 0x0C float emissionScale
```

### 2.2 Complete `SenseModality` & `SensoryTag` Taxonomy

#### `SenseModality` (`uint8_t`) & 16-Bit Modality Bitmask (`senseModalityBit`)

| `SenseModality` | Enum | Bit Constant | Bit Value | Emitted By |
|---|---:|---|---:|---|
| `None` | `0` | — | `0x0000` | Uninitialized |
| `Sight` | `1` | `kModalityBitSight` | `0x0001` | `SightSenseSystem` |
| `Hearing` | `2` | `kModalityBitHearing` | `0x0002` | `HearingSenseSystem` |
| `Smell` | `3` | `kModalityBitSmell` | `0x0004` | `OlfactoryPlumeField` |
| `TouchCutaneous` | `4` | `kModalityBitTouchCutaneous` | `0x0008` | `SomatosensorySystem` (Channel 1) |
| `TouchSeismic` | `5` | `kModalityBitTouchSeismic` | `0x0010` | `SomatosensorySystem` (Channel 2) |
| `TouchAirDraft` | `6` | `kModalityBitTouchAirDraft` | `0x0020` | `SomatosensorySystem` (Channel 3) |
| `TouchThermal` | `7` | `kModalityBitTouchThermal` | `0x0040` | `SomatosensorySystem` (Channel 4 + Pain) |
| `Taste` | `8` | `kModalityBitTaste` | `0x0080` | `GustatorySystem` |
| *(Composite)* | — | `kModalityBitTouchAny` | `0x0078` | OR of all 4 Touch sub-modalities |

#### Complete `SensoryTag` (`uint16_t`) Structured Taxonomy (`SensoryCommon.hpp`)

| Range | `SensoryTag` Enum | ID | Category | Primary Producer(s) | Primary Consumer / Emergence |
|---|---|---:|---|---|---|
| Chemical (`1..9`) | `Blood` | `1` | Olfactory / Gustatory | `OlfactoryPlumeField`, `GustatorySystem` | Hound tracking, `bloodFreshness01` |
| Chemical (`1..9`) | `Smoke` | `2` | Olfactory | `OlfactoryPlumeField` | Cross-desensitization, Cortex `FireNearby` |
| Chemical (`1..9`) | `WetWool`, `Iron`, `Oil`, `Carrion` | `3..6` | Olfactory | `OlfactoryPlumeField` | Environmental / prey / harbor material cues |
| Chemical (`1..9`) | `Food`, `Pheromone`, `FearSweat` | `7..9` | Olfactory | `OlfactoryPlumeField` | Foraging rodents, social fear trails |
| Gustatory (`10..15`) | `NutrientSweet`, `Salt`, `BitterToxin`, `AshSulfur`, `OilPoison`, `PotableWater` | `10..15` | Contact Chemoreception | `GustatorySystem` | Palatability, Garcia aversion, water foraging |
| Acoustic (`32..38`) | `Footstep`, `Voice`, `WeaponImpact`, `Thunder`, `Rain`, `Rustle`, `UltrasonicCue` | `32..38` | Multi-Band Hearing | `HearingSenseSystem`, `SomatosensorySystem` (`Rain`) | Masking, TTS overload, Cortex Sight focus |
| Visual (`39..41`) | `Flashbang`, `Silhouette`, `MotionPop` | `39..41` | Optical / Flash | `SightSenseSystem` | Glare overload, backlit & motion pop-out |
| Cutaneous (`42..45`) | `BackOfNeckBrush`, `BodyBrush`, `WeaponGraze`, `Grab` | `42..45` | Cutaneous Touch | `SomatosensorySystem` (Ch. 1) | Reflex turns, Cortex `AmbushBehind` |
| Seismic/Wake (`46..49`) | `SeismicFootstep`, `StructuralCollapse`, `BladeAirWake`, `SprintAirWake` | `46..49` | Seismic & Vortex Wake | `SomatosensorySystem` (Ch. 2–3) | `MaterialTraits` ground wave, dark blade dodge |
| Thermal/Pain (`50..52`) | `RadiantHeat`, `ColdDrain`, `PainImpulse` | `50..52` | Thermo / Nociception | `SomatosensorySystem` (Ch. 4) | Cortex `FireNearby`, cold shelter seeking |
| Emergent/Spec (`53..60`) | `PoisonedBait` (`53`), `FireNearby` (`54`), `AmbushBehind` (`55`), `PreyTrail` (`56`), `SensoryOverload` (`57`), `ThermalBody` (`58`), `UvTrail` (`59`), `PortalSound` (`60`) | `53..60` | Multi-Modal / Spectral | `GustatorySystem`, `SensoryCortexSystem`, `SightSenseSystem`, `HearingSenseSystem` | HTN `fusedHypothesis` & tactical reaction |

### 2.3 Open Decima Entity Inspection, Bridges & `sensory_common_config.json`

- **Open Entity Inspection (`QuerySensoryStatusMsg`):** Every sense component and `SensoryCortexComponent` declares `using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>`. Dispatching `entity.dispatch(QuerySensoryStatusMsg{}).run(qCtx)` aggregates `SensoryStatusSummary` (`attachedModalityMask`, `activeStimulusMask`, `peakIntensity`, `peakConfidence`, `dominantModality`) dynamically across whichever components happen to be attached—with zero coupling to concrete archetypes.
- **Standalone `PerceptionSystem` Bridge (`forwardObservationToPerception(obs, ps, sourceTeamId)`):** Translates `SenseModality::Hearing` into `AcousticStimulus` (`loudDb = 35 + intensity * 75`, `maxRange = 50 m`, mapping `Footstep`/`Voice`/`Thunder`/`Flashbang` categories) and any `Touch*` modality into `TouchStimulus`.
- **Pure `fx::Effect` Helpers:** `emitSensoryObservationEffect(obs)` and `drainSensoryObservationsEffect(cursor, handler)`.
- **`ObservationStream`:** Pre-allocated fixed-capacity `std::vector<SensoryObservation>` wrapper (`reserve()`, `clear()`, `push()` — 0 allocations on push).

#### `Engine/Config/AI/Senses/sensory_common_config.json` (Strict Schema Reference)

| JSON Key | C++ Field | Default | Valid Range | Notes |
|---|---|---:|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Strict schema version guard |
| `max_observations_per_tick` | `maxObservationsPerTick` | `4096` | `[16, 1048576]` | Recommended `ObservationStream` sizing budget |
| `default_ring_capacity` | `defaultRingCapacity` | `512` | `[16, 1048576]` (power of 2!) | Fails `RangeViolation` if not power-of-two; matches `SensoryStimulusEvent::kRingCapacity` (`512`) |
| `min_observation_confidence` | `minObservationConfidence` | `0.02` | `[0.001, 0.5]` | Shared floor threshold for caller filtering |
| `max_uncertainty_radius_m` | `maxUncertaintyRadiusM` | `150.0` | `[1.0, 1000.0]` | Shared upper clamp guidance for uncertainty radius |
| `parallel_min_entities` | `parallelMinEntities` | `32` | `[1, 65536]` | Shared default entity threshold for parallel fan-out |

---

## 3. Independent Sight Sense (`Engine/AI/Senses/SightSense.hpp`)

**Header:** `#include "Engine/AI/Senses/SightSense.hpp"`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/sight_sense_config.json`  
**Component Size:** `SightSenseComponent` = **68 B** (`LosCandidate` = `12 B`, `LosCacheEntry` = `16 B`).

### 3.1 Physical & Biological Visual Pipeline

`SightSenseSystem::tick()` executes four deterministic phases with **0 steady-state heap allocations**:
1. **Phase 1 (Parallel 18-Core + 4-Wide ARM64 NEON Broadphase):**
   - **Rod/Cone Dark Adaptation:** Computes `darkTarget = 1 - clamp01(lux / photopicTransitionLux)` and exponentially tracks toward it using asymmetric time constants (`darkAdaptTauSec = 12 s` entering darkness vs `lightAdaptTauSec = 1.2 s` entering light).
   - **Flash-Glare Bleaching:** Every `FlashStimulus` within `radiusM` contributes `glareAdd = clamp01((intensityLux / 35000) * (1 / (1 + 0.12*d^2)) * angleFactor * (1 + 0.65 * adaptationLevel01))`. Dark-adapted eyes suffer up to `1.65x` stronger flash glare AND immediately lose up to `85%` of rod adaptation (`adaptationLevel01 *= 1 - 0.85 * peakFlashGlare`). Exceeding `glare_overload_threshold` (`0.65`) raises `kFlagGlareOverloaded` and emits an overload `SensoryObservation` (`SensoryTag::Flashbang`). Glare decays via `exp(-dt / glareRecoveryTauSec)`.
   - **Multi-Spectral Responsiveness (`SpectralBand`):**
     - `Photopic`: `lux / (lux + photopicTransitionLux)`
     - `Scotopic` (if `lux >= scotopicMinLux`): `scotopicSensitivity * clamp01(log10(lux / scotopicMinLux + 1) / 3) * (0.14 + 0.86 * adaptationLevel01)` — unadapted eyes entering a dim alley initially cannot see!
     - `NIR`: `nirSensitivity * clamp01(0.35 + 0.65 * adaptationLevel01)`
     - `opticalLightResp = max(photopic, scotopic, nir) * (1 - 0.92 * glareBlindness01)`
     - `UV` (if `uvReflectance01 > 0.05 && lux > 0.5`): `uvSensitivity * uvRefl * clamp01(lux / 50) * opticalTrans * zoneAcuity * rangeAtten * focusMul * glarePenalty`
     - `Thermal` (if `dist <= thermalRangeM`): `thermalSensitivity * clamp01((surfaceTempC - ambientTempC) / 22) * exp(-sigmaExt * 0.20 * dist) * thermalRangeAtten * focusMul * glarePenalty` — cuts through `0 lux` pitch darkness and dense fog!
   - **Exact Branchless Wide-Cone ARM64 NEON Culling (`> 180 deg` Prey FOV):** Evaluates 4 targets simultaneously over SoA `tgtPosX_/Y_/Z_`. When `cosMono >= 0` (narrow cone `<= 180 deg`), tests `(hDot >= 0) && (hDot^2 >= cosMono^2 * hSq)`. When `cosMono < 0` (panoramic prey bird `310.6 deg` or rodent `292 deg`), switches branchlessly to `(hDot >= 0) || (hDot^2 <= cosMono^2 * hSq)` — exact wide-angle culling with zero `acos()` calls!
   - **Beer-Lambert Optical Extinction, Motion-Contrast Pop-Out & Backlit Silhouette:**
     - `sigmaExt = fogExtinctionPerM * fogDensity01 + rainExtinctionPerM * rainIntensity01`; `opticalTrans = exp(-sigmaExt * dist)`.
     - Tangential angular velocity `angVelRadS = |tangVel| / dist` drives `motionPop = motionContrastBoost * motionZoneMul * (1 - exp(-angVelRadS / motionRefRadPerSec))` (`monocularMotionGain = 1.45..1.90` makes peripheral movement pop!).
     - `effectiveOpticalContrast = (baseContrast * camo * (1 - 0.30*rain) + motionPop * (0.35 + 0.65*baseContrast)) * opticalLightResp * opticalTrans + backlitSilhouetteBoost * backlit * opticalTrans * glarePenalty`.
     - Cortex attentional cueing (`focusBiasDir` / `focusBiasWeight01`) multiplies signal by `1 + focusAttentionBoost * focusBiasWeight01 * max(0, dot(dir, focusDir))^2`.
2. **Phase 2 (Deterministic Round-Robin Time-Sliced LOS):** Walks observers starting from `losRoundRobinCursor_`, spending up to `los_budget_per_tick` (`64`) calls to `SensoryLosCallback::isClear()`. Unbudgeted observers fall back to their per-entity `losCacheSlots_` cache (`4` default, lifted up to `64`) valid within `los_cache_ttl_sec` (`0.75 s`). Zero wallhack!
3. **Phase 3 (Post-LOS Synthesis):** Picks the highest-signal clear candidate (`confidence = clamp01((signal - 0.24) / 0.85 + 0.25)`), assigns cone-specific angular uncertainty (`Foveal 0.015 rad`, `Binocular 0.045 rad`, `Monocular 0.14 rad`), and sets `kFlagSawThisTick`, `kFlagFovealLock`, `kFlagMotionPop`, `kFlagBacklitSilhouette`.
4. **Phase 4 (Deterministic Registry Writeback & `EventBus` Publish):** Writes `SightSenseComponent` back and pushes `primaryObs` (+ optional `glareObs`) into `observations_` and `EventBus`.

### 3.2 `SightSenseComponent` (`68 B`) Layout & Built-In Species Presets

```text
SightSenseComponent (sizeof == 68 B, alignof == 4 B):
  0x00 uint16_t profileIdx      | 0x02 uint16_t flags [En|Saw|Foveal|Glare|MotionPop|Silhouette]
  0x04 float adaptationLevel01  | 0x08 float glareBlindness01
  0x0C float focusBiasDir[3]    | 0x18 float focusBiasWeight01
  0x1C Entity primaryTarget (8B)| 0x24 float primaryTargetPos[3] (12B)
  0x30 float primaryIntensity   | 0x34 float primaryConfidence | 0x38 float primaryUncertaintyM | 0x3C float lastSeenTimeSec
  0x40 uint16_t primaryTag      | 0x42 SightConeZone primaryCone | 0x43 uint8_t activeSpectralBand

Internal Broadphase & LOS Cache Records (Flat Pre-Allocated Arrays, 0 Steady-State Allocs):
  LosCandidate  (sizeof == 12 B): targetIdx(2) | signalQ12(2) | distCm(2) | coneZone(1) | spectralBand(1) | semanticTag(2) | extraFlags(1) | losClear(1)
  LosCacheEntry (sizeof == 16 B): Entity target(8) | float lastCheckSec(4) | valid(1) | clear(1) | pad(2)
```

#### `SightSenseComponent` Status Flags & Helpers

| Flag Constant | Bit | Lifetime | Meaning & Accessor |
|---|---:|---|---|
| `kFlagEnabled` | `1<<0` | Persistent | Master enable bit (`isEnabled()`); preserved across ticks |
| `kFlagSawThisTick` | `1<<1` | Per-tick | Cleared on tick start; set if highest-signal candidate passes LOS (`sawThisTick()`) |
| `kFlagFovealLock` | `1<<2` | Per-tick | Winning target fell inside `SightConeZone::Foveal` (`0.015 rad` tightest uncertainty) |
| `kFlagGlareOverloaded` | `1<<3` | Per-tick | `glareBlindness01 >= glare_overload_threshold` (`0.65`, `isGlareOverloaded()`) |
| `kFlagMotionPop` | `1<<4` | Per-tick | `motionPop > staticContrast * 1.15 && motionPop > 0.35` triggered pop-out |
| `kFlagBacklitSilhouette` | `1<<5` | Per-tick | Rim/backlit silhouette signal dominated ambient surface contrast |

| `SightProfile` Preset | Total Horizontal FOV (`2 * mono`) | Foveal / Bino / Mono Range (m) | Acuity (Fov / Bin / Mon) | Mono Motion Gain | Spectral Bands |
|---|---:|---|---|---:|---|
| `humanGuard()` | `190.2 deg` (`1.66 rad`) | `34 / 24 / 18 m` | `1.15 / 0.85 / 0.52` | `1.45x` | `Photopic \| Scotopic` |
| `preyBird310Deg()` | **`310.5 deg`** (`2.71 rad`) | `30 / 18 / 26 m` | `1.20 / 0.90 / 0.72` | `1.75x` | `Photopic \| Scotopic \| UV (0.85)` |
| `foragingRodent()` | **`292.2 deg`** (`2.55 rad`) | `10 / 9 / 12 m` | `0.65 / 0.55 / 0.48` | `1.90x` | `Photopic \| Scotopic (0.85) \| UV (0.75)` |
| `thermalPredator()` | `169.6 deg` (`1.48 rad`) | `38 / 30 / 20 m` (+ `24 m` Thermal) | `1.15 / 0.85 / 0.52` | `1.45x` | `Photopic \| Scotopic (0.92) \| NIR \| Thermal (1.10)` |

### 3.3 `SightSenseSystem` API & `sight_sense_config.json` Reference

**Key Methods:** `reserve(maxObservers, maxTargets)`, `registerProfile(SightProfile)`, `clearTargets()`, `addTarget(SightTarget)`, `updateTarget(idx, posM, velMps, camo, backlit, active)`, `submitFlash(FlashStimulus)`, `tick(registry, dtSec, env, losCb, bus, simTimeNs, domain, maxThreads)`, `observations()`, `lastTickLosChecks()`, `lastEvaluatedCount()`, `bytesPerComponent()` (`68`).

| JSON Key | C++ Field | Default | Valid Range | Required / Optional |
|---|---|---:|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Required |
| `max_observers` | `maxObservers` | `512` | `[1, 1048576]` | Required |
| `max_targets` | `maxTargets` | `256` | `[1, 65536]` | Required |
| `max_flashes_per_tick` | `maxFlashesPerTick` | `32` | `[1, 65536]` | Required |
| `los_budget_per_tick` | `losBudgetPerTick` | `64` | `[1, 1048576]` | Required |
| `los_cache_ttl_sec` | `losCacheTtlSec` | `0.75` | `[0.01, 30.0]` | Required |
| `fog_extinction_per_m` | `fogExtinctionPerM` | `0.14` | `[0.0, 5.0]` | Required |
| `rain_extinction_per_m` | `rainExtinctionPerM` | `0.055` | `[0.0, 5.0]` | Required |
| `thermal_extinction_scale` | `thermalExtinctionScale` | `0.20` | `[0.01, 1.0]` | Required |
| `backlit_silhouette_boost` | `backlitSilhouetteBoost` | `0.72` | `[0.0, 5.0]` | Required |
| `motion_contrast_boost` | `motionContrastBoost` | `2.40` | `[0.0, 10.0]` | Required |
| `motion_ref_rad_per_sec` | `motionRefRadPerSec` | `0.18` | `[0.01, 10.0]` | Required |
| `detection_contrast_threshold` | `detectionContrastThreshold` | `0.24` | `[0.01, 2.0]` | Required |
| `focus_attention_boost` | `focusAttentionBoost` | `0.45` | `[0.0, 3.0]` | Required |
| `glare_overload_threshold` | `glareOverloadThreshold` | `0.65` | `[0.1, 1.0]` | Required |
| `parallel_min_observers` | `parallelMinObservers` | `32` | `[1, 65536]` | Required |
| `max_candidates_per_observer` | `maxCandidatesPerObserver` | `4` | `[1, 64]` | Optional (lifted flat array) |
| `los_cache_slots_per_entity` | `losCacheSlotsPerEntity` | `4` | `[1, 64]` | Optional (lifted flat cache) |

---

## 4. Independent Multi-Band Hearing Sense (`Engine/AI/Senses/HearingSense.hpp`)

**Header:** `#include "Engine/AI/Senses/HearingSense.hpp"`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/hearing_sense_config.json`  
**Component Size:** `HearingSenseComponent` = **68 B** (`kHearingBandCount = 5`).

### 4.1 5-Band Psychoacoustic Masking, TTS & Binaural ITD/ILD Pipeline

1. **Band-Specific Weather Noise Floors:** For each band `b in 0..4` (`SubBass 10–80 Hz`, `LowMid 80–500 Hz`, `Mid 500–4k Hz`, `High 4–20 kHz`, `Ultrasonic 20–80 kHz`), `HearingSenseSystem` power-sums (`dbPowerSum`) ambient floor (clamped `<= 8 dB` in Ultrasonic so storms don't bury 45 kHz cues!), rain noise (`rainBandNoiseDb[b] + 20*log10(max(0.05, rain01))`), and wind noise (`windBandNoiseDb[b] + 20*log10(max(0.05, wind01))`).
2. **Propagation & Frequency-Dependent Wall Occlusion:** Using `propDist = (pathLengthM > 0) ? max(pathLengthM, distM) : distM`, each band computes:
   $$\text{SPL}_{\text{rx}}[b] = \text{SPL}_{1\text{m}}[b] - 20\log_{10}(\max(1, d_{\text{prop}})) - \alpha_{\text{air}}[b]\,d_{\text{prop}} - \text{occlusionDb}\cdot(0.65 + 0.20\,b) - \text{diffractionLossDb}$$
   High frequencies naturally muffle harder through walls (`1.25x` at High, `1.45x` at Ultrasonic) and attenuate rapidly in air (`0.350 dB/m` at Ultrasonic vs `0.002 dB/m` at SubBass).
3. **Dynamic Maskers & Cross-Band Spread of Masking:** Pass 1 accumulates any event with `isMasker == 1` OR `recDb[b] > 78 dB` into `dynamicMaskerDb[b]`, spreading masking upward (`-12 dB` into `b + 1`) and downward (`-22 dB` into `b - 1`). Thunderclaps mask quiet footsteps in overlapping bands while thunder itself is evaluated against ambient `bandNoiseDb` so the thunder is still heard!
4. **Temporary Threshold Shift (TTS) & Acoustic Overload:** If `peakReceivedAnyDb >= prof.overloadThresholdDb` (`108 dB` human), raises `tempThresholdShiftDb = min(45, max(tts, 12 + 0.8 * excessDb))`, sets `kFlagOverloaded`, and emits an overload `SensoryObservation` (`SensoryTag::Thunder`). Recovers linearly at `ttsRecoveryDbPerSec` (`10 dB/s`).
5. **NEON Range Culling & Binaural ITD/ILD Localization Cone:** Pass 2 uses 4-wide ARM64 NEON over `evPosX_/Y_/Z_` and `evMaxRangeSq_`. For each audible band (`snr >= minSnrDb = 2.0 dB`), picks max `snr * bandWeight[b] * gainScale`.
   - **Monaural Sensor (`headWidthM <= 1e-4`, e.g., `acousticTripwire`):** `cone = pi rad`, `uncertaintyRadiusM = max(1, distM)`.
   - **Binaural Creature:** `cone = clamp(baseline * (1 + 6/max(2, snr)) * (0.65 + 0.35*headScale) + 0.75*reverb + 0.28*bounces + 0.015*occlusionDb + 0.020*diffractionLossDb, baseline, pi)`. Apparent position localizes strictly to `apparentEntryPosM` (the doorway/portal, never wallhacking the hidden true origin!).

### 4.2 `HearingSenseComponent` (`68 B`), Species Presets & Event Factories

```text
HearingSenseComponent (sizeof == 68 B, alignof == 4 B):
  0x00 uint16_t profileIdx     | 0x02 uint16_t flags [En|Heard|Overloaded|Diffracted] | 0x04 float tempThresholdShiftDb
  0x08 Entity primarySource(8B)| 0x10 float estimatedPos[3] (12B) | 0x1C float bearing[3] (12B)
  0x28 float uncertaintyConeRad| 0x2C float uncertaintyRadiusM    | 0x30 float receivedSnrDb | 0x34 float intensity
  0x38 float confidence        | 0x3C float lastHeardTimeSec
  0x40 uint16_t semanticTag    | 0x42 uint8_t dominantBand (0..4) | 0x43 uint8_t bounceCount
```

| `HearingProfile` Preset | Band Thresholds dB `[Sub, Low, Mid, High, Ultra]` | `maxRangeM` | `binauralCone` / `headWidth` | `overloadDb` | Role |
|---|---|---:|---|---:|---|
| `humanGuard()` | `[42, 26, 18, 24, 125]` (`Ultra wt=0`) | `55 m` | `0.12 rad` / `0.17 m` | `108 dB` | Standard bipedal hearing (deaf to 45 kHz) |
| `foragingRodent()` | `[54, 36, 24, 18, 12]` (`Ultra wt=1.25`) | `38 m` | `0.14 rad` / `0.032 m` | `104 dB` | Acute 45 kHz ultrasonic detection in heavy rain |
| `houndPredator()` | `[38, 22, 12, 10, 14]` (`Ultra wt=1.15`) | `75 m` | `0.08 rad` / `0.13 m` | `105 dB` | Mobile-pinnae high-precision tracker |
| `blindSubterranean()` | `[24, 14, 10, 12, 16]` (all `wt >= 1.05`) | `65 m` | `0.07 rad` / `0.18 m` | `100 dB` | Hyper-acute cavern predator (sensitive to blast overload) |
| `acousticTripwire()` | `[32, 24, 20, 24, 80]` (`Ultra wt=0`) | `25 m` | **`pi rad` / `0.0 m` (monaural)** | `135 dB` | 100 B omnidirectional alarm trigger |

**`AcousticEvent` Factory Helpers:** `makeFootstep(src, pos, 58 dB, team)`, `makeRustle(src, pos, 52 dB, team)`, `makeUltrasonicCue(src, pos, 66 dB, team)`, `makeThunderclap(src, pos, 128 dB)` (`isMasker=1`, `team=0xFFFF`), `makePortalDiffracted(src, truePos, portalPos, totalPathM, baseSplDb, diffLossDb, reverb01, bounces, tag, team)`.

#### Complete `AcousticEvent` Field Contract (`14` Fields) & `HearingSenseComponent` Flags

| Field / Flag | Type / Bit | Default | Exact Physical Role |
|---|---|---:|---|
| `sourceEntity` | `Entity` | `{}` | Stimulus emitter (`ev.sourceEntity == w.entity` self-sounds are ignored) |
| `sourcePosM` / `apparentEntryPosM` | `V3` / `V3` | `{0,0,0}` | True origin vs. portal/reflection entry point (listener localizes `apparentEntryPosM`!) |
| `bandSplAt1mDb[5]` | `float[5]` | `{0..0}` | Source acoustic pressure level at `1 m` in dB SPL per `HearingBand` (`<= 1.0` treated as silent) |
| `pathLengthM` / `maxRangeM` | `float` / `float` | `0.0` / `50.0` | Explicit multi-bounce path length (`0` uses Euclidean) and broadphase cull radius |
| `occlusionDb` / `diffractionLossDb` | `float` / `float` | `0.0` / `0.0` | Material transmission loss (scaled by `0.65 + 0.20*b`) and portal edge diffraction loss |
| `reverbRatio01` / `bounceCount` | `float` / `uint8_t` | `0.0` / `0` | Diffuse tail ratio `[0..1]` and reflection/portal hop count widening binaural ITD/ILD cone |
| `teamId` / `semanticTag` / `isMasker` | `u16` / `u16` / `u8` | `0` / `Footstep` / `0` | Same-team filter (`0xFFFF` heard by all teams); `isMasker=1` enters Pass-1 dynamic masking |
| `HearingSenseComponent::kFlag*` | `1<<0..1<<3` | `kFlagEnabled` | `kFlagEnabled (1<<0)`, `kFlagHeardThisTick (1<<1)`, `kFlagOverloaded (1<<2)`, `kFlagDiffracted (1<<3)` |

### 4.3 `HearingSenseSystem` API & `hearing_sense_config.json` Reference

**Key Methods:** `reserve(maxListeners, maxEvents)`, `registerProfile(HearingProfile)`, `submitEvent(AcousticEvent)`, `clearEvents()`, `tick(registry, dtSec, env, bus, simTimeNs, domain, maxThreads)`, `observations()`, `lastEvaluatedCount()`, `bytesPerComponent()` (`68`).

| JSON Key | C++ Field | Default | Valid Range |
|---|---|---:|---|
| `schema_version` | *(checked)* | `1` | `1` |
| `max_listeners` / `max_events_per_tick` | `maxListeners` / `maxEventsPerTick` | `512` / `512` | `[1, 1048576]` / `[1, 65536]` |
| `rain_band_noise_db` | `rainBandNoiseDb[5]` | `[30, 42, 50, 52, 6]` | `[0.0, 100.0]` each |
| `wind_band_noise_db` | `windBandNoiseDb[5]` | `[48, 42, 32, 24, 4]` | `[0.0, 100.0]` each |
| `air_absorption_db_per_m` | `airAbsorptionDbPerM[5]` | `[0.002, 0.008, 0.025, 0.090, 0.350]` | `[0.0, 5.0]` each |
| `upward_masking_offset_db` / `downward_masking_offset_db` | `upwardMaskingOffsetDb` / `downwardMaskingOffsetDb` | `12.0` / `22.0` | `[0.0, 60.0]` |
| `reverb_cone_widen_rad` / `bounce_cone_widen_rad` | `reverbConeWidenRad` / `bounceConeWidenRad` | `0.75` / `0.28` | `[0.0, 3.14]` / `[0.0, 2.0]` |
| `occlusion_cone_widen_per_db` / `diffraction_cone_widen_per_db` | `occlusionConeWidenPerDb` / `diffractionConeWidenPerDb` | `0.015` / `0.020` | `[0.0, 0.5]` |
| `min_snr_db` / `snr_full_scale_db` | `minSnrDb` / `snrFullScaleDb` | `2.0` / `36.0` | `[0.0, 30.0]` / `[5.0, 90.0]` |
| `parallel_min_listeners` | `parallelMinListeners` | `32` | `[1, 65536]` |

---

## 5. Independent Olfactory Plume & Trail Sense (`Engine/AI/Senses/SmellSense.hpp`)

**Header:** `#include "Engine/AI/Senses/SmellSense.hpp"`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/smell_sense_config.json`  
**Unit Sizes:** `SmellSenseComponent` = **68 B**, `ScentPuff` = **48 B**, `kOlfactoryChemicalSlots = 10` (`0:None`, `1:Blood`, `2:Smoke`, `3:WetWool`, `4:Iron`, `5:Oil`, `6:Carrion`, `7:Food`, `8:Pheromone`, `9:FearSweat`).

### 5.1 Lagrangian Advection, Diffusion, Habituation & Upwind Chemotaxis

1. **Plume Stepping (`stepPlumes`):** Runs in parallel on `allCoreTeam()` when `maxPuffs >= 1024`:
   - **Rain Washout & Humidity Persistence:** `effDecay = baseDecay * (1 + 6.5 * rain) / (1 + 1.6 * humidity)`. Heavy rain scrubs trails `> 5x` faster while high humidity preserves scents `> 1.45x` longer!
   - **Advection & Smoke Buoyancy:** Samples `WindFieldCallback` (or `env.windVelocityMps`), scales by `groundTrailAdvectionScale` (`0.04`) for ground trails or `1.0` for airborne plumes, and adds `+smokeBuoyancyMps` (`0.35 m/s`) vertically to airborne `SensoryTag::Smoke`.
   - **Turbulent Gaussian Expansion & Volume Dilution:** `turbD = (baseDiffusivity + windTurbulenceDiffusivity * windSpeed) * (isGround ? 0.25 : 1.0)`, `newR = sqrt(oldR^2 + 2 * turbD * dt)`, diluting concentration by `(oldR / newR)^2` for ground trails and `(oldR / newR)^2.5` for 3D airborne puffs. Puffs falling below `minConcentrationCutoff` (`0.002`) deactivate cleanly.
2. **NEON Broadphase + Analytical Gaussian Gradient:** Compacts active puffs into SoA `soaPosX_/Y_/Z_` + `soaCutoffSq_` (`(3.2 * sigma)^2`), tests 4 puffs per cycle in ARM64 NEON, respects `SensoryLosCallback wallCb` (sealed walls block odors completely), and sums exact analytical Gaussian gradients:
   $$C_c(\mathbf{x}) = \sum_i c_i\,e^{-\|\mathbf{p}_i - \mathbf{x}\|^2 / (2\sigma_i^2)}(1 + 0.35\,\text{humidity}), \qquad \nabla C_c(\mathbf{x}) = \sum_i \frac{C_{c,i}(\mathbf{x})}{\sigma_i^2}(\mathbf{p}_i - \mathbf{x})$$
3. **Self-Habituation & Cross-Desensitization:** Tracks exponential `backgroundOdorLoad` (`[0, 10]`). Sustained exposure to the dominant chemical builds `habituationLevel01`, attenuating that chemical by `1 - maxHabituationAtten * habituationLevel01` (`max 65%` reduction). Strong competing odors (e.g., thick smoke) raise every secondary chemical's detection threshold by `1 + crossDesensitizationGain * (competingLoad / crossMaskingResistance)` — masking faint blood until clean air restores receptors!
4. **Upwind Anemotaxis Steering (`chemotaxisVector()`):** Blends normalized concentration gradient $\hat{\mathbf{g}}$ with local upwind direction $-\hat{\mathbf{w}}$ (`wAnemo = upwindAnemotaxisWeight * clamp01(windSpeed / 3.0)`) whenever `windSpeed > 0.20 m/s`, setting `kFlagUpwindLocked` so hounds steer reliably back upwind toward a hidden quarry!

### 5.2 Exact Byte Layouts (`ScentPuff` `48 B`, `SmellSenseComponent` `68 B`) & Species Affinity Matrix

```text
ScentPuff (sizeof == 48 B, 2.67 puffs per 128 B cache line):
  0x00 float posM[3] (12B) | 0x0C float velMps[3] (12B) | 0x18 Entity sourceEntity (8B)
  0x20 float concentration | 0x24 float radiusM (sigma) | 0x28 float ageSec
  0x2C uint16_t chemicalTag| 0x2E uint8_t flags [0:Active | 1:GroundTrail] | 0x2F uint8_t pad

SmellSenseComponent (sizeof == 68 B):
  0x00 uint16_t profileIdx          | 0x02 uint16_t flags [En|Smelled|UpwindLocked|Desensitized]
  0x04 float habituationLevel01     | 0x08 float backgroundOdorLoad
  0x0C uint16_t habituatedChemTag   | 0x0E uint16_t dominantChemicalTag | 0x10 Entity dominantSource (8B)
  0x18 float estimatedSourcePos[3]  | 0x24 float chemotaxisDir[3]
  0x30 float peakConcentration      | 0x34 float intensity | 0x38 float confidence | 0x3C float uncertaintyRadiusM | 0x40 float lastSmelledTimeSec
```

| `SmellProfile` Preset | `threshold` / `gain` / `maxRange` | `Blood` / `Smoke` / `Food` / `Pheromone` / `FearSweat` Affinities | `crossMaskResist` |
|---|---|---|---:|
| `humanGuard()` | `0.14` / `0.75x` / `24 m` | `0.8` / `1.5` / `0.8` / `0.1` / `0.3` | `1.0` |
| `houndTracker()` | `0.015` / `2.60x` / `65 m` | `1.8` / `1.2` / `1.3` / `1.6` / `1.7` | `1.4` |
| `foragingRodent()` | `0.025` / `2.10x` / `40 m` | `1.2` / `1.3` / `1.9` / `1.7` / `1.4` | `1.0` |
| `blindSubterranean()` | `0.020` / `2.40x` / `55 m` | `1.9` / `1.4` / `1.1` / `1.3` / `1.8` | `1.0` |

#### `SmellSenseComponent` Status Flags & `WindFieldCallback` Contract

| Symbol | Bit / Signature | Semantics |
|---|---|---|
| `kFlagEnabled` | `1<<0` | Persistent enable bit (`isEnabled()`) |
| `kFlagSmelledThisTick` | `1<<1` | At least one chemical passed habituated + cross-desensitized threshold (`smelledThisTick()`) |
| `kFlagUpwindLocked` | `1<<2` | Local wind speed `> 0.20 m/s`; `chemotaxisDir` blends gradient + upwind anemotaxis (`isUpwindLocked()`) |
| `kFlagDesensitized` | `1<<3` | `backgroundOdorLoad / crossMaskingResistance > 0.45`; weak secondary scents masked (`isDesensitized()`) |
| `WindFieldCallback` | `V3 (*)(void* ctx, V3 posM, float simTimeSec) noexcept` | Zero-alloc function pointer (`WindFieldCallback::bind(callable)`); falls back to `env.windVelocityMps` if null |

### 5.3 `OlfactoryPlumeField` API & `smell_sense_config.json` Reference

**Key Methods:** `reserve(maxSmellers, maxPuffs)`, `registerProfile(SmellProfile)`, `clearPuffs()`, `emitPuff(source, pos, chemical, conc, radiusM, groundTrail, initialVel)`, `stepPlumes(dtSec, env, windCb, maxThreads)`, `tick(registry, dtSec, env, windCb, wallCb, bus, simTimeNs, domain, maxThreads)`, `sampleConcentrationAt(pos, chemical)`, `observations()`, `activePuffCount()`, `bytesPerComponent()` (`68`), `bytesPerPuff()` (`48`).

| JSON Key | C++ Field | Default | Valid Range |
|---|---|---:|---|
| `schema_version` | *(checked)* | `1` | `1` |
| `max_smellers` / `max_puffs` | `maxSmellers` / `maxPuffs` | `512` / `2048` | `[1, 1048576]` / `[16, 1048576]` |
| `base_diffusivity_m2_s` / `wind_turbulence_diffusivity` | `baseDiffusivityM2S` / `windTurbulenceDiffusivity` | `0.12` / `0.08` | `[0.001, 10.0]` / `[0.0, 5.0]` |
| `ground_trail_advection_scale` / `ground_trail_diffusivity_scale` | `groundTrailAdvectionScale` / `groundTrailDiffusivityScale` | `0.04` / `0.25` | `[0.0, 1.0]` / `[0.01, 2.0]` |
| `base_decay_per_sec` / `rain_washout_multiplier` | `baseDecayPerSec` / `rainWashoutMultiplier` | `0.06` / `6.5` | `[0.0005, 5.0]` / `[0.0, 50.0]` |
| `humidity_persistence_boost` / `smoke_buoyancy_mps` | `humidityPersistenceBoost` / `smokeBuoyancyMps` | `1.6` / `0.35` | `[0.0, 10.0]` / `[0.0, 5.0]` |
| `cross_desensitization_gain` / `upwind_anemotaxis_weight` | `crossDesensitizationGain` / `upwindAnemotaxisWeight` | `3.5` / `0.55` | `[0.0, 25.0]` / `[0.0, 1.0]` |
| `min_concentration_cutoff` / `parallel_min_smellers` | `minConcentrationCutoff` / `parallelMinSmellers` | `0.002` / `32` | `[1e-5, 0.5]` / `[1, 65536]` |

---

## 6. Independent 4-Channel Somatosensory Sense (`Engine/AI/Senses/TouchSense.hpp`)

**Header:** `#include "Engine/AI/Senses/TouchSense.hpp"`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/touch_sense_config.json`  
**Component Size:** `TouchSenseComponent` = **68 B** (`enabledChannels` bitmask selects any subset of `kTouchCutaneous`, `kTouchSeismic`, `kTouchAirDraft`, `kTouchThermal`).

`SomatosensorySystem` models four physically distinct somatosensory pathways, emitting up to `4` independent `SensoryObservation`s per entity per tick (`TouchCutaneous`, `TouchSeismic`, `TouchAirDraft`, `TouchThermal`) while summarizing the strongest sensation into `TouchSenseComponent`:

### 6.1 The 4 Somatosensory Sub-Channels

1. **Cutaneous Contact & Anatomical Pressure (`submitCutaneous`):**
   - Evaluates `CutaneousContactEvent` (`GarmentBrush`, `BodyBrush`, `Grab`, `RaindropPelt`, `WeaponGraze`) scaled by anatomical receptor density (`AnatomicalZone`): `BackOfNeck` = `prof.backOfNeckAlertGain` (`2.4x`), `Face`/`Hands` = `1.65x`, `Head`/`TorsoBack` = `1.25x`, `Feet` = `1.15x`, others `1.0x`, and contact-kind threat weighting (`WeaponGraze`/`Grab` `1.5x`, `RaindropPelt` `0.25x`).
   - A light `0.35 kPa` garment brush on `AnatomicalZone::BackOfNeck` fires an immediate `>= 0.90` confidence `SensoryTag::BackOfNeckBrush` threat observation (`uncertaintyRadiusM = 0.20 m`)!
2. **MaterialTraits-Coupled Seismic / Rayleigh Waves (`submitSeismic`):**
   - `evaluateSubstrateSeismic(stockId, wetness01, ice01, refImpedanceRayl)` calls `engine::materials::synthesizeAcousticFracture()` directly on OrraMetal's canonical material database (`MaterialTraits.hpp`) to compute `impedanceRayl`, `waveSpeedMps`, `dampingRatio`, and `couplingFactor = clamp01(sqrt(impedance / refImpedance))`.
   - 4-wide ARM64 NEON culls seismic events against `min(ev.maxRangeM, prof.seismicMaxRangeM)`, then applies elastodynamic Rayleigh surface-wave attenuation:
     $$A_{\text{rx}} = \sqrt{\frac{E_{\text{J}}}{25}} \cdot \text{coupling} \cdot \frac{1}{\sqrt{\max(1, r)}} \cdot \exp\!\left(-\text{scale}\cdot\frac{\pi f_{\text{Hz}}\,\zeta}{c_{\text{eff}}}\,r\right) \cdot \text{seismicGain}$$
   - **Verified Physical Differentiation (`ComposableSensesTest.cpp`):** A `30 J` footstep at `14 m` transmits strongly on granite/whinstone (`StockWhin`), moderately on timber (`StockOak`, lower than stone), and is completely damped below threshold on wet mud/clay (`StockClay`, `wetness = 0.85`).
3. **Air-Draft & Vortex Wake Sensing (`submitAirWake`):**
   - Evaluates `AirWakeEvent` (`BladeSwing`, `SprintWake`, `DoorGust`, `ProjectilePass`) via Gaussian vortex-core dynamic shear pressure:
     $$q_{\text{dyn}} = \tfrac{1}{2}\,\rho_{\text{air}}\,v^2 \cdot 0.08 \cdot \operatorname{clamp}\!\left(\frac{w}{0.12}, 0.4, 3.0\right) \cdot e^{-d^2/(2\sigma^2)} \cdot \text{airDraftSensitivity}$$
   - Exceeding `air_wake_shear_threshold_pa` (`0.45 Pa`) emits `SensoryTag::BladeAirWake` or `SensoryTag::SprintAirWake` (`subChannel = BackOfNeck`, `uncertaintyRadiusM = 0.65 m`)—allowing a blind entity or guard in `0 lux` darkness to feel a fast blade swing right behind their neck!
4. **Thermoception & Nociception (`addThermalSource`, `submitPain`):**
   - `ThermalSource::fromBlackbody(src, pos, tempC, areaM2, emissivity, ambientTempC)` computes Stefan-Boltzmann power $P = \varepsilon\sigma A(T^4 - T_{\text{amb}}^4)$. Unoccluded (`thermalLos.isClear`) radiant flux $F = P / (4\pi \max(0.25, d^2))$ heats skin (`heatDrive = (totalFlux / 140) * thermalSensitivity`), while cold rain + wind drains warmth (`coldDrive = max(0, 22 - T_amb) * (0.04 + 0.16*rain) * (1 + 0.08*wind) * (1 - coldInsulation)`), integrating `skinTempDeltaC` with time constant `skin_thermal_tau_sec` (`3.5 s`).
   - Priority within Channel 4: `PainImpulseEvent` (`conf = 0.98`, `PainImpulse`) > radiant heat (`totalFlux * sens >= 35 W/m^2`, `RadiantHeat`) > cold rain drain (`skinTempDeltaC <= -1.2 C`, `ColdDrain`).

### 6.2 `TouchSenseComponent` (`68 B`), Species Presets & `touch_sense_config.json`

```text
TouchSenseComponent (sizeof == 68 B, alignof == 4 B):
  0x00 uint16_t profileIdx          | 0x02 uint16_t flags [En|Cutaneous|Seismic|AirDraft|Thermal|Pain]
  0x04 float skinTempDeltaC         | 0x08 float radiantFluxWm2 | 0x0C float seismicPeakAccel | 0x10 float airShearPa
  0x14 Entity primarySource (8B)    | 0x1C float estimatedPos[3] (12B) | 0x28 float bearing[3] (12B)
  0x34 float intensity              | 0x38 float confidence     | 0x3C float lastTouchedTimeSec
  0x40 uint16_t semanticTag         | 0x42 SenseModality dominantSubModality | 0x43 AnatomicalZone anatomicalZone
```

| `TouchProfile` Preset | `enabledChannels` | `seismicThresh` / `Range` / `Gain` | `airDraftSens` / `Range` | `coldInsulation01` |
|---|---|---|---:|---:|
| `humanGuard()` | `kTouchAll` | `0.08` / `18 m` / `0.85x` | `1.05x` / `4.5 m` | `0.45` |
| `blindSubterranean()` | `kTouchAll` | `0.012` / `45 m` / `2.20x` | `1.75x` / `7.0 m` | `0.35` |
| `foragingRodent()` | `Seismic \| AirDraft \| Cutaneous` | `0.018` / `30 m` / `1.85x` | **`2.10x`** (vibrissae) / `5.0 m` | `0.35` |
| `seismicOnlySensor()` | `kTouchSeismic` ONLY | `0.015` / `40 m` / `2.00x` | disabled | `0.35` |

#### `TouchSenseComponent` Flags & `SubstrateSeismicProps` (`evaluateSubstrateSeismic`)

| Symbol | Bit / Type | Semantics |
|---|---|---|
| `kFlagEnabled` / `kFlagCutaneousHit` | `1<<0` / `1<<1` | Persistent enable (`isEnabled()`); cutaneous brush/grab/graze detected (`feltCutaneous()`) |
| `kFlagSeismicHit` / `kFlagAirDraftHit` | `1<<2` / `1<<3` | Ground Rayleigh wave (`feltSeismic()`); vortex wake shear (`feltAirDraft()`) |
| `kFlagThermalHit` / `kFlagPainHit` | `1<<4` / `1<<5` | Radiant heat, cold drain, or pain (`feltThermal()`, `feltPain()`; `feltAnythingThisTick()` tests bits `1..5`) |
| `SubstrateSeismicProps` | `{ float impedanceRayl, waveSpeedMps, dampingRatio, couplingFactor }` | Computed live via `engine::materials::synthesizeAcousticFracture(bulk, mech, porous, wetness01, ice01)` |

**Key Methods (`SomatosensorySystem`):** `reserve(maxEntities)`, `registerProfile(TouchProfile)`, `submitCutaneous(...)`, `submitSeismic(...)`, `submitAirWake(...)`, `submitPain(...)`, `clearThermalSources()`, `addThermalSource(...)`, `tick(registry, dtSec, env, thermalLos, bus, simTimeNs, domain, maxThreads)`, `observations()`, `bytesPerComponent()` (`68`).

| JSON Key | C++ Field | Default | Valid Range |
|---|---|---:|---|
| `schema_version` | *(checked)* | `1` | `1` |
| `max_entities` | `maxEntities` | `512` | `[1, 1048576]` |
| `max_cutaneous_events` / `max_seismic_events` / `max_air_wakes` | `maxCutaneousEvents` / `maxSeismicEvents` / `maxAirWakes` | `256` / `256` / `256` | `[1, 65536]` |
| `max_thermal_sources` / `max_pain_events` | `maxThermalSources` / `maxPainEvents` | `128` / `128` | `[1, 65536]` |
| `seismic_reference_impedance_rayl` / `seismic_attenuation_scale` | `seismicReferenceImpedanceRayl` / `seismicAttenuationScale` | `1e7` / `1.0` | `[1e4, 1e9]` / `[0.05, 10.0]` |
| `air_wake_shear_threshold_pa` | `airWakeShearThresholdPa` | `0.45` | `[0.01, 50.0]` |
| `radiant_heat_threshold_wm2` / `radiant_heat_full_scale_wm2` | `radiantHeatThresholdWm2` / `radiantHeatFullScaleWm2` | `35.0` / `600.0` | `[1.0, 500.0]` / `[50.0, 10000.0]` |
| `cold_rain_drain_threshold_c` / `skin_thermal_tau_sec` | `coldRainDrainThresholdC` / `skinThermalTauSec` | `-1.2` / `3.5` | `[-20.0, -0.05]` / `[0.1, 60.0]` |
| `parallel_min_entities` | `parallelMinEntities` | `32` | `[1, 65536]` |

---

## 7. Independent Gustatory Sense (`Engine/AI/Senses/TasteSense.hpp`)

**Header:** `#include "Engine/AI/Senses/TasteSense.hpp"`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/taste_sense_config.json`  
**Component Size:** `TasteSenseComponent` = **72 B** (includes `32 B` inline `std::array<TasteAversionEntry, 8>`).

### 7.1 7-Channel Contact Chemoreception, Garcia-Effect Learning & Blood Freshness

`GustatorySystem` evaluates `ChemoContactEvent` (`Forage`, `Bite`, `Drink`, `SurfaceSample`) against `MaterialChemicalProfile` across 7 `TasteChannel`s (`NutrientSweet`, `Salt`, `BitterToxin`, `IronBlood`, `AshSulfur`, `OilPoison`, `PotableWater`):

- **Single-Trial Conditioned Taste Aversion (Garcia Effect):** Whenever `toxicity = max(bitter * bitterSens, oilPoison * poisonSens) >= toxin_learn_threshold` (`0.28`) on a non-zero `chemicalSignatureId`, `learnCombinedAversion()` immediately stores `clamp01(toxicity * prof.learningRate)` (`0.92` for rodents) in the entity's learned aversion ring. Delayed post-ingestive sickness can also call `GustatorySystem::reinforceMalaiseAversion(registry, entity, sigId, severity01)`.
- **Disguised Bait Rejection:** On any later contact with the same `chemicalSignatureId`—even if sweetened to disguise poison—`priorAversion >= aversion_warn_threshold` (`0.35`) overrides the semantic tag to `SensoryTag::PoisonedBait`, raises `kFlagAversiveWarning` + `SensoryObservation::kFlagAversive | kFlagThreat`, and drives `lastPalatability` deeply negative:
  $$\text{palatability} = \operatorname{clamp}_{[-1,1]}\!\Big((c_{\text{sweet}} + 0.4\,c_{\text{salt}} + 0.6\,c_{\text{water}} + 0.5\,c_{\text{blood}}) - (1.4\,c_{\text{bitter}} + 1.5\,c_{\text{oilPoison}} + 0.5\,c_{\text{ash}} + 1.6\,\text{aversion})\Big)$$
- **Lifted Aversion Ring Capacity (`aversion_ring_capacity` `[1..256]`):** Default `8` entries live inline inside `TasteSenseComponent` (`32 B`, **0 extra heap bytes**). Raising `aversion_ring_capacity > 8` allocates sideband `extraAversions_` (`maxTasters * 4 * (cap - 8) * 4 B`) transparently searched by `queryEntityAversion01(registry, entity, sigId)`. Old aversions decay exponentially over hours via `exp(-aversionDecayPerHour * dtSec / 3600.0)` and clear below `0.02`.
- **Blood-Trail Oxidation Kinetics:** When `ironBlood01 >= prof.detectionThreshold`, sets `kFlagBloodSampled` and computes `bloodFreshness01 = exp(-ln(2) * sampleAgeSec / bloodOxidationHalfLifeSec)` (`300 s` half-life -> `15 s` fresh = `0.966`, `900 s` stale = `0.125`), packing `bloodFreshness01` into `obs.auxMetric()`.

### 7.2 `TasteSenseComponent` (`72 B`), Presets & `taste_sense_config.json`

```text
TasteSenseComponent (sizeof == 72 B, alignof == 8 B):
  0x00 uint16_t profileIdx       | 0x02 uint16_t flags [En|Tasted|AversiveWarn|Toxic|Potable|Blood]
  0x04 uint8_t aversionWriteCur  | 0x05 TasteChannel dominantChannel | 0x06 uint16_t lastChemicalTag
  0x08 uint16_t lastSignatureId  | 0x0A uint16_t pad0
  0x0C float lastPalatability    | 0x10 float bloodFreshness01 | 0x14 float intensity | 0x18 float confidence | 0x1C float lastTastedTimeSec
  0x20 Entity lastSampleSource (8B)
  0x28 TasteAversionEntry aversionRing[8] (32 B: each { uint16_t chemicalSignatureId, uint16_t aversionQ16 })
```

| `TasteProfile` Preset | `bitterSens` / `poisonSens` | `sweetAff` / `bloodAff` | `learningRate` | `detectionThreshold` |
|---|---:|---:|---:|---:|
| `foragingRodent()` | `1.50` / `1.60` | `1.35` / `0.75` | **`0.92`** (1-trial bait-shyness) | `0.06` |
| `predatorTracker()` | `1.15` / `1.25` | `0.55` / **`1.85`** (blood tracking) | `0.80` | `0.05` |
| `humanStandard()` | `1.00` / `1.00` | `1.00` / `0.50` | `0.85` | `0.08` |

**`MaterialChemicalProfile` Factories:** `poisonedBait(sig, 0.70, 0.65)`, `freshFood(sig, 0.80, 0.25)`, `bloodTrail(sig, ageSec, 0.85)`, `cleanWater(sig)`, `oiledToxicPuddle(sig)`.

#### Complete `MaterialChemicalProfile` Fields (`10` Fields) & `TasteSenseComponent` Flags

| Field / Flag | Type / Bit | Default | Exact Chemoreception Role |
|---|---|---:|---|
| `chemicalSignatureId` | `uint16_t` | `0` | Unique bait/substance signature key stored in learned aversion ring (`0` disables learning) |
| `nutrientSweet01` / `salt01` / `potableWater01` | `float` | `0.0` | Positive palatability drivers (`+1.0*cSweet + 0.4*cSalt + 0.6*cWater`) |
| `bitterToxin01` / `oilPoison01` / `ashSulfur01` | `float` | `0.0` | Toxicity & aversive drivers (`toxicity = max(cBitter, cOilPoison) >= 0.28` triggers 1-trial learning) |
| `ironBlood01` / `sampleAgeSec` | `float` | `0.0` | Blood concentration & oxidation age (`exp(-ln(2) * sampleAgeSec / 300.0)`) |
| `TasteSenseComponent::kFlag*` | `1<<0..1<<5` | `kFlagEnabled` | `kFlagEnabled`, `kFlagTastedThisTick`, `kFlagAversiveWarning`, `kFlagToxicDetected`, `kFlagPotableFound`, `kFlagBloodSampled` |

| JSON Key | C++ Field | Default | Valid Range | Required / Optional |
|---|---|---:|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Required |
| `max_tasters` / `max_contacts_per_tick` | `maxTasters` / `maxContactsPerTick` | `512` / `256` | `[1, 1048576]` / `[1, 65536]` | Required |
| `blood_oxidation_half_life_sec` | `bloodOxidationHalfLifeSec` | `300.0` | `[5.0, 36000.0]` | Required |
| `toxin_learn_threshold` / `aversion_warn_threshold` | `toxinLearnThreshold` / `aversionWarnThreshold` | `0.28` / `0.35` | `[0.01, 1.0]` / `[0.05, 1.0]` | Required |
| `aversion_decay_per_hour` / `parallel_min_tasters` | `aversionDecayPerHour` / `parallelMinTasters` | `0.02` / `32` | `[0.0, 1.0]` / `[1, 65536]` | Required |
| `aversion_ring_capacity` | `aversionRingCapacity` | `8` | `[1, 256]` | Optional (`> 8` allocates sideband) |

---

## 8. Optional Bayesian `SensoryCortex` (`Engine/AI/Senses/SensoryCortex.hpp`)

**Header:** `#include "Engine/AI/Senses/SensoryCortex.hpp"`  
**Config:** `OrraMetal/Engine/Config/AI/Senses/sensory_cortex_config.json`  
**Component Sizes:** `SensoryCortexComponent` = **212 B** (includes `4 x 40 B` `FusedBelief`s), `CortexFusedCueEvent` = **48 B** (`kRingCapacity = 256`).

`SensoryCortexSystem` inspects **only** entities carrying `SensoryCortexComponent`, automatically discovers each entity's exact attached modality subset (`w.attachedMask`), strictly ignores any observation from an unattached modality, and runs 18-core deterministic Bayesian cross-modal fusion with zero steady-state allocations.

### 8.1 Bayesian Log-Odds Evidence Accumulation & Inverse-Variance Spatial Fusion

1. **Belief Slot Association (3-Tier Priority):**
   - **Priority 1:** Exact active `sourceEntity == obs.sourceEntity`.
   - **Priority 2:** Spatial cluster proximity (`d^2 <= gate^2`, where `gate = max(fusionClusterRadiusM (6.0 m), b.uncertaintyRadiusM, obsSigma)`)—allowing anonymous or multi-organ sensors (e.g., smoke + radiant heat) to fuse seamlessly!
   - **Priority 3:** First inactive slot, else evict the lowest `salienceQ16` belief.
2. **Bayesian Log-Odds & Cross-Modal Corroboration Synergy:**
   $$\text{LLR} = w_m \cdot \ln\!\left(\frac{p}{1 - p}\right), \quad p = \operatorname{clamp}\!\big(\text{conf} \cdot (0.45 + 0.55\,\text{intensity}),\,0.05,\,0.97\big)$$
   Where $w_m$ is `Sight 1.25`, `Touch 1.15`, `Taste 1.10`, `Hearing 0.95`, `Smell 0.85`. When an observation adds a **new distinct modality bit** (`(prevMask | modBit) != prevMask`), `SensoryCortex` adds `+crossModalSynergyLogOdds * prof.crossModalSynergyScale` (`+1.35` baseline) to `slot->logOdds` (clamped `[-6, +10]`), producing super-linear confidence corroboration ($\text{conf} = \sigma(\text{logOdds})$).
3. **Inverse-Variance Gaussian Spatial Fusion (Strictly Shrinking Uncertainty):**
   $$\tau_{\text{old}} = \frac{1}{\max(0.01, \sigma_{\text{old}}^2)}, \quad \tau_{\text{obs}} = \frac{1}{\max(0.01, \sigma_{\text{obs}}^2)}, \quad \mathbf{p}_{\text{fused}} = \frac{\tau_{\text{old}}\mathbf{p}_{\text{old}} + \tau_{\text{obs}}\mathbf{p}_{\text{obs}}}{\tau_{\text{old}} + \tau_{\text{obs}}}, \quad \sigma_{\text{fused}} = \max\!\left(0.05,\,\frac{1}{\sqrt{\tau_{\text{old}} + \tau_{\text{obs}}}}\right)$$
4. **Temporal Decay & Uncertainty Drift:** Every tick, active beliefs decay via `logOdds *= exp(-beliefDecayRatePerSec * prof.beliefDecayScale * dt)`, uncertainty widens (`min(40 m, sigma + 0.35 * dt)`), salience decays (`exp(-attentionDecayPerSec * dt)`), and stale beliefs (`confidence01() < 0.08` and age `> 4.0 s`) are cleared automatically.

### 8.2 Emergent Cross-Modal Hypotheses, Overload & Attentional Routing State Machine

- **`FireNearby` Emergence:** If `Smell(Smoke)` and `TouchThermal(RadiantHeat)` (either in the current tick OR in active beliefs updated within the last `2.0 s` so staggered ticks fuse!) are within `fire_fusion_max_distance_m` (`12.0 m`), synthesizes an emergent `FusedBelief` tagged `SensoryTag::FireNearby` with `1.4x` synergy bonus—even in `0 lux` pitch darkness on a blind hunter!
- **`AmbushBehind` Emergence:** `SensoryTag::BackOfNeckBrush` or `SensoryTag::BladeAirWake` promotes to `SensoryTag::AmbushBehind` (`conf = 0.96`).
- **`SensoryOverload` Supra-Additive Stun:** A single flashbang or thunderclap creates moderate overload (`0.48 * mag / resistance`). When **both** Sight glare overload AND Hearing blast overload occur within `overload_coincidence_window_sec` (`0.65 s`), overload jumps supra-additively (`(1.0 + 0.35 * maxMag) / resistance`), crossing `0.72` to emit `SensoryTag::SensoryOverload`, multiplying belief confidence by `1 - overloadConfidencePenalty * overloadLevel01` (`0.65` max penalty), and clearing visual focus bias until recovery (`exp(-0.35 * resistance * dt)`).
- **Cross-Modal Attention Routing to Sight:** Whenever `SightSenseComponent` is attached AND `!comp.isOverloaded()`, Hearing/Touch cues steer `SightSenseComponent::setFocusBias(dir, weight)` (boosting visual detection along the cued bearing by `focus_attention_boost = 0.45`, allowing a rustle-cued guard to spot a camouflaged target an uncued guard misses!).

```mermaid
stateDiagram-v2
    [*] --> Quiescent : "0 active beliefs / overload = 0"

    Quiescent --> SingleModalCue : "First valid observation (1 modality bit)"
    SingleModalCue --> AttentionRouted : "Hearing/Touch cue AND Sight attached -> setFocusBias()"
    SingleModalCue --> MultiModalFused : "Second distinct modality corroborates (+1.35 log-odds, sigma shrinks)"
    AttentionRouted --> MultiModalFused : "Cued Sight acquires target (Sight + Hearing fused)"

    SingleModalCue --> EmergentFire : "Smell(Smoke) + TouchThermal(RadiantHeat) <= 12 m"
    MultiModalFused --> EmergentFire : "Smoke + Heat corroborated in 0 lux darkness"
    SingleModalCue --> EmergentAmbush : "BackOfNeckBrush OR BladeAirWake (conf = 0.96)"
    MultiModalFused --> EmergentAmbush : "Close-range rear ambush"

    Quiescent --> SensoryOverload : "Flashbang + Thunderclap within 0.65 s (overload >= 0.72)"
    SingleModalCue --> SensoryOverload : "Audiovisual overload coincidence"
    AttentionRouted --> SensoryOverload : "Clears Sight focusBias immediately"
    MultiModalFused --> SensoryOverload : "Confidence penalized by (1 - 0.65 * overload)"
    EmergentFire --> SensoryOverload : "Overload overrides emergent clarity"
    EmergentAmbush --> SensoryOverload : "Overload overrides emergent clarity"

    SensoryOverload --> Quiescent : "overload decays exp(-0.35 * resist * dt) < 0.01"
    MultiModalFused --> Quiescent : "logOdds decays, conf < 0.08 & age > 4.0 s"
    EmergentFire --> Quiescent : "Cues expire > 2.0 s & belief decays"
    EmergentAmbush --> Quiescent : "Belief decays"
```

### 8.3 End-to-End 5-Sense -> Cortex -> SocialMemory -> SquadDirector -> 18C ORCA Sequence

```mermaid
sequenceDiagram
    participant Env as "World & Weather"
    participant Senses as "5 Independent Sense Systems (NEON + 18C)"
    participant Bus as "EventBus (SensoryStimulusEvent)"
    participant Cortex as "SensoryCortexSystem (212 B/ent)"
    participant Sight as "SightSenseComponent (Focus Bias)"
    participant HTN as "htn::WorldState (CortexHtnRelations)"
    participant Tactics as "SocialMemory -> SquadDirector -> 18C ORCA"

    Env->>Senses: "Rustle acoustic event + Smoke puff + RadiantHeat"
    Senses->>Bus: "Publish 64 B SensoryStimulusEvent (0 allocs)"
    Cortex->>Bus: "drainFromEventBus(bus, stimCursor)"
    Cortex->>Cortex: "18C Parallel Bayesian Log-Odds + Inverse-Variance Fusion"
    Cortex->>Sight: "routeSightFocus=1 -> setFocusBias(rustleBearing, weight)"
    Cortex->>Bus: "Publish 48 B CortexFusedCueEvent (FireNearby / High Salience)"
    Cortex->>HTN: "syncToHtnWorldState(reg, ws, rels)"
    Note over Sight: "Next tick: cued guard spots camouflaged prowler (+45% focus boost)"
    HTN->>Tactics: "Witness records episodic event -> Squad assigns Flanker -> 18C ORCA steers"
```

### 8.4 Exact Byte Layouts (`FusedBelief` `40 B`, `SensoryCortexComponent` `212 B`, `CortexFusedCueEvent` `48 B`) & Config Reference

```text
FusedBelief (sizeof == 40 B, 4 inline beliefs == 160 B):
  0x00 Entity sourceEntity (8B) | 0x08 float posM[3] (12B) | 0x14 float uncertaintyRadiusM (4B)
  0x18 float logOdds (4B)       | 0x1C float lastUpdateSec (4B)
  0x20 uint16_t modalityMask    | 0x22 uint16_t semanticTag | 0x24 uint16_t salienceQ16 | 0x26 uint8_t flags | 0x27 pad

SensoryCortexComponent (sizeof == 212 B):
  0x00 uint16_t profileIdx          | 0x02 uint16_t activeModalityMask
  0x04 float attentionDir[3] (12B)  | 0x10 float attentionSalience01 | 0x14 float overloadLevel01
  0x18 float lastFlashTimeSec       | 0x1C float lastBlastTimeSec
  0x20 uint16_t emergentHypothTag   | 0x22 uint16_t emergentConfQ16  | 0x24 float emergentPos[3] (12B)
  0x30 uint8_t flags [En|Overload|Emergent|Routed] | 0x31 uint8_t beliefCount | 0x32 uint16_t pad
  0x34 FusedBelief beliefs[4] (160 B -> total 0xD4 == 212 B exact!)

CortexFusedCueEvent (sizeof == 48 B, kRingCapacity == 256):
  0x00 Entity observerEntity (8B) | 0x08 Entity primarySource (8B) | 0x10 float posM[3] (12B)
  0x1C float uncertaintyRadiusM   | 0x20 float confidence01 | 0x24 float overloadLevel01
  0x28 uint16_t modalityMask | 0x2A uint16_t semanticTag | 0x2C uint8_t isEmergent | 0x2D uint8_t pad[3]
```

### 8.5 Six-Stage `SensoryCortexSystem::fuseOneEntity()` Deterministic Execution & Flag Contract

Every entity carrying `SensoryCortexComponent` executes six deterministic stages inside `fuseOneEntity(idx, dtSec, simTimeSec)` with zero cross-entity shared writes (so `1T` and `18T` produce identical floating-point results bit-for-bit):

| Stage | Operation | Exact Thresholds & Invariants |
|---|---|---|
| **Stage 1: Temporal Decay & Staggered-Cue Scan** | Decays every active `FusedBelief`'s `logOdds` (`exp(-0.25 * decayScale * dt)`), widens `uncertaintyRadiusM` (`+0.35 m/s`, cap `40 m`), decays salience & `overloadLevel01`, expires beliefs with `conf < 0.08 && age > 4.0 s`, and scans beliefs updated within `<= 2.0 s` for prior `Smoke` or `RadiantHeat` cues. | Enables `FireNearby` emergence even when `OlfactoryPlumeField` and `SomatosensorySystem` tick on staggered frames! |
| **Stage 2: Per-Entity Observation Scatter & Fusion** | Iterates `workIncoming(idx)[0..obsCount-1]` in arrival order. Rejects any observation whose `senseModalityBit(obs.modality)` is NOT in `w.attachedMask`. Records flash/blast overload timestamps, tracks Smoke/Heat/BackOfNeck/BladeAirWake triggers, finds best audio/touch directional cue for Sight, matches belief slot (exact source -> spatial cluster -> free/evict), and updates Bayesian log-odds + inverse-variance Gaussian position. | Enforces zero cross-organ leakage: a blind hunter never fuses Sight observations even if accidentally submitted! |
| **Stage 3: Coincidence Overload Gate** | Checks `(simTimeSec - lastFlashTimeSec) <= 0.65 s && (simTimeSec - lastBlastTimeSec) <= 0.65 s`. Coincident audiovisual overload triggers supra-additive stun `(1.0 + 0.35 * maxMag) / resist`; single-channel overload caps at `0.48 * mag / resist`. Sets `kFlagOverloaded` when `overloadLevel01 >= 0.40`. | Models authentic tactical flashbang + thunderclap stun synergy. |
| **Stage 4: Emergent Hypothesis Priority Stack** | Evaluates in strict ascending override order: (a) `Smell(Smoke) + TouchThermal(RadiantHeat)` within `12 m` -> `FireNearby` (also upserts an emergent `FusedBelief`); (b) `BackOfNeckBrush` or `BladeAirWake` (if `emergentConf < 0.96`) -> `AmbushBehind` (`0.96`); (c) `overloadLevel01 >= 0.72` -> `SensoryOverload` (overrides situational clarity while stunned!). | Strict priority: `SensoryOverload > AmbushBehind > FireNearby`. |
| **Stage 5: Salience Routing & Sight Focus** | Picks highest-`salienceQ16` belief, computes `overloadDegrade = 1 - 0.65 * overloadLevel01`, sets `attentionDir` and `attentionSalience01`. If `SightSenseComponent` is attached: routes `audioCueDir` (or `attentionDir` when salience `> 0.20`) into `routeSightFocus = 1`, or sets `routeSightFocus = 2` (`clearFocusBias()`) during overload/calm. | Applied sequentially in Phase 4 writeback so ECS mutation is race-free. |
| **Stage 6: `CortexFusedCueEvent` Emission** | Stages a `48 B` `CortexFusedCueEvent` if `emergentTag != None` OR `bestBelief->confidence01() >= 0.45`, published deterministically in `work_` index order with `order++`. | Downstream `SocialMemory`, `PacingDirector`, or UI subscribe without polling every component! |

#### `SensoryCortexComponent` & `FusedBelief` Bitmask Reference

| Struct | Flag Constant | Bit | Meaning |
|---|---|---:|---|
| `SensoryCortexComponent` | `kFlagEnabled` | `1<<0` | Persistent master enable bit (`isEnabled()`) |
| `SensoryCortexComponent` | `kFlagOverloaded` | `1<<1` | `overloadLevel01 >= 0.40` (`isOverloaded()`) |
| `SensoryCortexComponent` | `kFlagEmergentActive` | `1<<2` | Active `FireNearby`, `AmbushBehind`, or `SensoryOverload` (`hasEmergentHypothesis()`) |
| `SensoryCortexComponent` | `kFlagAttentionRouted` | `1<<3` | Non-zero `focusBias` routed into attached `SightSenseComponent` this tick |
| `FusedBelief` | `kFlagActive` | `1<<0` | Slot currently holds a live fused belief (`isActive()`) |
| `FusedBelief` | `kFlagThreat` | `1<<1` | Any contributing observation had `SensoryObservation::kFlagThreat` (`isThreat()`) |
| `FusedBelief` | `kFlagEmergent` | `1<<2` | Belief synthesized by cross-modal emergence rule (`FireNearby`, `isEmergent()`) |

> **HTN Relation ID Collision Warning (`CortexHtnRelations`):** `CortexHtnRelations` defaults to `{perceivesSource=20, fusedHypothesis=21, attentionBearing=22, sensoryOverload=23, avoidsChemical=24}`, which collides with `SquadHtnRelations` defaults (`20..23` in `SquadDirector.hpp`). When syncing both into one `htn::WorldState`, override `CortexHtnRelations{60u, 61u, 62u, 63u, 64u}`!

**Key Methods (`SensoryCortexSystem`):** `reserve(maxEntities, maxIncoming)`, `registerEvents(bus)`, `registerProfile(CortexProfile)`, `clearStagedObservations()`, `submitObservation(obs)`, `submitObservations(span)`, `drainFromEventBus(bus, cursor)`, `tick(registry, dtSec, simTimeSec, bus, simTimeNs, domain, maxThreads)`, `findEntityBeliefBySource(registry, obs, src)` (spans lifted sideband!), `activeEntityBeliefCount(registry, obs)`, `static syncToHtnWorldState(registry, ws, rels)`, `bytesPerComponent()` (`212`).

| JSON Key | C++ Field | Default | Valid Range | Required / Optional |
|---|---|---:|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Required |
| `max_entities` / `max_incoming_observations` | `maxEntities` / `maxIncomingObservations` | `512` / `4096` | `[1, 1048576]` / `[16, 1048576]` | Required |
| `belief_decay_rate_per_sec` / `fusion_cluster_radius_m` | `beliefDecayRatePerSec` / `fusionClusterRadiusM` | `0.25` / `6.0` | `[0.001, 10.0]` / `[0.25, 100.0]` | Required |
| `cross_modal_synergy_log_odds` | `crossModalSynergyLogOdds` | `1.35` | `[0.0, 10.0]` | Required |
| `sight/hearing/smell/touch/taste_bayes_weight` | `*BayesWeight` | `1.25 / 0.95 / 0.85 / 1.15 / 1.10` | `[0.05, 5.0]` | Required |
| `attention_decay_per_sec` / `sight_focus_routing_gain` | `attentionDecayPerSec` / `sightFocusRoutingGain` | `0.45` / `0.90` | `[0.01, 10.0]` / `[0.0, 2.0]` | Required |
| `overload_coincidence_window_sec` / `overload_recovery_per_sec` | `overloadCoincidenceWindowSec` / `overloadRecoveryPerSec` | `0.65` / `0.35` | `[0.05, 10.0]` / `[0.01, 10.0]` | Required |
| `overload_confidence_penalty` / `fire_fusion_max_distance_m` | `overloadConfidencePenalty` / `fireFusionMaxDistanceM` | `0.65` / `12.0` | `[0.0, 0.95]` / `[0.5, 100.0]` | Required |
| `parallel_min_entities` | `parallelMinEntities` | `32` | `[1, 65536]` | Required |
| `max_fused_beliefs_per_entity` | `maxFusedBeliefsPerEntity` | `4` | `[1, 64]` | Optional (`> 4` allocates sideband) |
| `max_obs_per_entity_per_tick` | `maxObsPerEntityPerTick` | `8` | `[1, 256]` | Optional (sizes `incomingFlat_`) |

---

## 9. Production C++20 Composition Recipes

### 9.1 Recipe 1: Minimal `100 B` Standalone Acoustic Tripwire (Zero Unused Senses, Zero Cortex)

```cpp
#include "Engine/AI/Senses/HearingSense.hpp"
using namespace engine::ai::senses;

void runAcousticTripwire( engine::core::ConfigRegistry& cfgReg, engine::events::EventBus& bus ) {
    engine::ecs::Registry ecs;
    ecs.registerComponent<HearingSenseComponent>();
    bus.registerEvent<SensoryStimulusEvent>();
    auto stimCur = bus.subscribe<SensoryStimulusEvent>();

    HearingSenseSystem hearing( *HearingSenseConfig::loadDefaultConfig( cfgReg ).value() );
    const uint16_t pTrip = hearing.registerProfile( HearingProfile::acousticTripwire() );

    const Entity tripwire = ecs.create();
    ecs.attach( tripwire, SensoryPoseComponent::make( V3{ 0.f, 0.f, 0.5f } ) ); // 32 B
    ecs.attach( tripwire, HearingSenseComponent{ pTrip } );                     // 68 B -> 100 B exact!

    const Entity intruder = ecs.create();
    hearing.submitEvent( AcousticEvent::makeFootstep( intruder, V3{ 6.f, 0.f, 0.f }, 64.0f ) );

    SensoryEnvironment env{ .simTimeSec = 1.0f };
    hearing.tick( ecs, 0.05f, env, &bus, 1'000'000'000ull );
    bus.flush();

    // Pure fx::Effect drain + open Decima QuerySensoryStatusMsg inspection
    engine::events::EventRuntime rt{ &bus, 1'000'000'000ull, engine::events::kGlobalDomain, 0u };
    (void)drainSensoryObservationsEffect( stimCur, []( const SensoryObservation& obs ) noexcept {
        // Trigger alarm bell or forward directly into legacy PerceptionSystem!
        (void)obs;
    } ).run( rt );

    SensoryQueryServices svc{};
    engine::ecs::Context<SensoryQueryServices> qCtx{ ecs, svc };
    const auto status = tripwire.dispatch( QuerySensoryStatusMsg{} ).run( qCtx ).value();
    // status.attachedModalityMask == kModalityBitHearing; 0 B Sight/Smell/Touch/Taste/Cortex!
    (void)status;
}
```

### 9.2 Recipe 2: `448 B` Blind Subterranean Hunter (0-Lux `FireNearby` + MaterialTraits Stone/Mud Tracking)

```cpp
#include "Engine/AI/Senses/SensoryCortex.hpp"
using namespace engine::ai::senses;

void runBlindSubterraneanHunter( engine::core::ConfigRegistry& cfgReg, engine::events::EventBus& bus,
                                 engine::ai::htn::WorldState& htnWs ) {
    engine::ecs::Registry ecs;
    HearingSenseSystem  hearing( *HearingSenseConfig::loadDefaultConfig( cfgReg ).value() );
    OlfactoryPlumeField smell(   *SmellSenseConfig::loadDefaultConfig( cfgReg ).value() );
    SomatosensorySystem touch(   *TouchSenseConfig::loadDefaultConfig( cfgReg ).value() );
    SensoryCortexSystem cortex(  *SensoryCortexConfig::loadDefaultConfig( cfgReg ).value() );
    SensoryCortexSystem::registerEvents( bus );
    auto stimCur = bus.subscribe<SensoryStimulusEvent>();

    const Entity hunter = ecs.create();
    const Entity hearth = ecs.create();
    const Entity intruder = ecs.create();

    ecs.attach( hunter, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.0f }, V3{ 1.f, 0.f, 0.f }, {}, 1u ) );
    ecs.attach( hunter, HearingSenseComponent{ hearing.registerProfile( HearingProfile::blindSubterranean() ) } );
    ecs.attach( hunter, SmellSenseComponent{ smell.registerProfile( SmellProfile::blindSubterranean() ) } );
    ecs.attach( hunter, TouchSenseComponent{ touch.registerProfile( TouchProfile::blindSubterranean() ) } );
    ecs.attach( hunter, SensoryCortexComponent{ cortex.registerProfile( CortexProfile::blindSubterranean() ) } );
    // Exact footprint: 32 + 68 + 68 + 68 + 212 = 448 B (0 B Sight, 0 B Taste)!

    // Stimuli in 0-lux cavern: smoke + radiant brazier + stone footstep
    smell.emitPuff( hearth, V3{ 1.2f, 0.2f, 1.0f }, SensoryTag::Smoke, 2.4f, 1.8f, false );
    touch.addThermalSource( ThermalSource::fromBlackbody( hearth, V3{ 3.5f, 0.5f, 1.0f }, 720.f, 0.5f ) );
    touch.submitSeismic( SeismicImpulseEvent{ intruder, V3{ 12.f, 0.f, 0.f }, 30.0f, 25.0f, 35.0f,
                                              engine::materials::StockWhin, 0.0f, 0.0f, 2u } );

    SensoryEnvironment darkCavern{ .ambientLightLux = 0.0f, .windVelocityMps = V3{ -1.5f, 0.f, 0.f }, .simTimeSec = 2.0f };
    hearing.tick( ecs, 0.1f, darkCavern, &bus );
    smell.tick( ecs, 0.1f, darkCavern, {}, {}, &bus );
    touch.tick( ecs, 0.1f, darkCavern, {}, &bus );
    bus.flush();

    (void)cortex.drainFromEventBus( bus, stimCur );
    cortex.tick( ecs, 0.1f, darkCavern.simTimeSec, &bus );
    bus.flush();

    // Sync to HTN with non-colliding IDs (avoid SquadHtnRelations 20..23!)
    constexpr CortexHtnRelations kCortexRels{ 60u, 61u, 62u, 63u, 64u };
    SensoryCortexSystem::syncToHtnWorldState( ecs, htnWs, kCortexRels );
}
```

### 9.3 Recipe 3: `588 B` Apex Predator with Lifted Config Capacities (`Sight` + `Taste` + `Cortex` Sidebands)

```cpp
// Project overrides lifted beyond inline component array sizes (still 0 steady-state allocs!):
//   sight_sense_config.json:     "max_candidates_per_observer": 12, "los_cache_slots_per_entity": 12
//   taste_sense_config.json:     "aversion_ring_capacity": 24
//   sensory_cortex_config.json:  "max_fused_beliefs_per_entity": 12, "max_obs_per_entity_per_tick": 32

void configureApexPredatorLifted( engine::core::ConfigRegistry& cfgReg, engine::ecs::Registry& ecs ) {
    auto sCfg  = *SightSenseConfig::loadDefaultConfig( cfgReg ).value();
    auto tCfg  = *TasteSenseConfig::loadDefaultConfig( cfgReg ).value();
    auto cxCfg = *SensoryCortexConfig::loadDefaultConfig( cfgReg ).value();

    sCfg.maxCandidatesPerObserver = 12u;
    sCfg.losCacheSlotsPerEntity   = 12u;
    tCfg.aversionRingCapacity     = 24u;
    cxCfg.maxFusedBeliefsPerEntity = 12u;
    cxCfg.maxObsPerEntityPerTick   = 32u;

    SightSenseSystem    sight( sCfg );
    HearingSenseSystem  hearing( *HearingSenseConfig::loadDefaultConfig( cfgReg ).value() );
    OlfactoryPlumeField smell( *SmellSenseConfig::loadDefaultConfig( cfgReg ).value() );
    SomatosensorySystem touch( *TouchSenseConfig::loadDefaultConfig( cfgReg ).value() );
    GustatorySystem     taste( tCfg );
    SensoryCortexSystem cortex( cxCfg );

    const Entity apex = ecs.create();
    ecs.attach( apex, SensoryPoseComponent::make( V3{ 0.f, 0.f, 1.4f }, V3{ 1.f, 0.f, 0.f }, {}, 2u ) );
    ecs.attach( apex, SightSenseComponent{ sight.registerProfile( SightProfile::thermalPredator() ) } );
    ecs.attach( apex, HearingSenseComponent{ hearing.registerProfile( HearingProfile::houndPredator() ) } );
    ecs.attach( apex, SmellSenseComponent{ smell.registerProfile( SmellProfile::houndTracker() ) } );
    ecs.attach( apex, TouchSenseComponent{ touch.registerProfile( TouchProfile::blindSubterranean() ) } );
    ecs.attach( apex, TasteSenseComponent{ taste.registerProfile( TasteProfile::predatorTracker() ) } );
    ecs.attach( apex, SensoryCortexComponent{ cortex.registerProfile( CortexProfile::humanGuard() ) } );
    // Base ECS component footprint: 32 + 68*4 + 72 + 212 = 588 B (27.9x < UE 5.9)!

    // IMPORTANT: When querying lifted Taste aversions (> 8) or Cortex beliefs (> 4),
    // always call the system accessors so sideband arrays are included!
    const float av = taste.queryEntityAversion01( ecs, apex, /*sigId=*/42u );
    const uint32_t totalBeliefs = cortex.activeEntityBeliefCount( ecs, apex );
    (void)av; (void)totalBeliefs;
}
```

### 9.4 Recipe 4: Portal-Diffracted Hearing -> Cortex Visual Focus Routing -> Legacy `PerceptionSystem` Bridge

Shows how audio-engine portal diffraction paths feed `HearingSenseSystem`, narrow a guard's `SightSenseComponent::focusBias` toward a camouflaged prowler around a doorway, and forward observations cleanly into `engine::ai::PerceptionSystem` with zero heap allocations:

```cpp
void routePortalAudioToGuardAttention( engine::ecs::Registry& ecs,
                                       SightSenseSystem& sight,
                                       HearingSenseSystem& hearing,
                                       SensoryCortexSystem& cortex,
                                       engine::ai::PerceptionSystem& legacyPerception,
                                       Entity guard, Entity prowler,
                                       V3 prowlerTruePosM, V3 doorwayPortalPosM,
                                       float dtSec, const SensoryEnvironment& duskEnv ) noexcept {
    // 1. Submit doorway-diffracted acoustic event (guard localizes portalPos, never wallhacking truePos!)
    hearing.submitEvent( AcousticEvent::makePortalDiffracted(
        prowler, prowlerTruePosM, doorwayPortalPosM,
        /*totalPathM=*/14.5f, /*baseSplDb=*/74.0f, /*diffractionLossDb=*/8.5f,
        /*reverb01=*/0.55f, /*bounces=*/2u, toTagU16( SensoryTag::PortalSound ), /*team=*/2u ) );

    hearing.tick( ecs, dtSec, duskEnv );

    // 2. Forward standalone Hearing observations to PerceptionSystem if squad uses legacy alert FSM
    for ( const auto& obs : hearing.observations() )
        forwardObservationToPerception( obs, legacyPerception, /*sourceTeamId=*/2u );

    // 3. Feed SensoryCortex so it routes doorway bearing into guard's SightSenseComponent::focusBias!
    cortex.submitObservations( hearing.observations() );
    cortex.tick( ecs, dtSec, duskEnv.simTimeSec );

    // 4. Next visual evaluation gains up to +45% focusAttentionBoost along the doorway bearing!
    sight.tick( ecs, dtSec, duskEnv );
    if ( const auto* sc = ecs.get<SightSenseComponent>( guard ); sc && sc->sawThisTick() ) {
        // Guard spotted prowler emerging from the doorway thanks to cross-modal audio cue!
        (void)sc->primaryTargetPosM();
    }
}
```

### 9.5 Recipe 5: Vortex Alley Wind Field + Wall Occlusion + Foraging Rodent Garcia Bait-Shyness

Demonstrates zero-allocation `WindFieldCallback::bind()`, sealed-wall `SensoryLosCallback::bind()`, and single-trial conditioned taste aversion on a `376 B` standalone foraging rodent (`0 B` Cortex):

```cpp
void stepAlleyEcosystem( engine::ecs::Registry& ecs,
                         OlfactoryPlumeField& smell,
                         GustatorySystem& taste,
                         Entity rodent, Entity baitEntity, Entity quarry,
                         float dtSec, const SensoryEnvironment& env ) noexcept {
    // Swirling courtyard wind field callback (0 heap allocs via function pointer + void* context)
    auto alleyVortexWind = []( V3 posM, float simTimeSec ) noexcept -> V3 {
        const float swirl = 0.65f * std::sin( posM.x * 0.25f + simTimeSec * 0.4f );
        return V3{ 2.4f, swirl, 0.0f };
    };

    // Sealed courtyard stone wall at x == 5.0 m blocks odor plumes cleanly
    auto stoneWallLos = []( V3 fromM, V3 toM, Entity, Entity ) noexcept -> bool {
        const bool crossesWall = ( fromM.x < 5.0f && toM.x > 5.0f ) || ( fromM.x > 5.0f && toM.x < 5.0f );
        return !crossesWall;
    };

    // Emit persistent ground blood trail + step plumes with vortex wind & wall block
    smell.emitPuff( quarry, V3{ 1.0f, 0.0f, 0.1f }, SensoryTag::Blood, 1.5f, 0.75f, /*groundTrail=*/true );
    smell.tick( ecs, dtSec, env,
                WindFieldCallback::bind( alleyVortexWind ),
                SensoryLosCallback::bind( stoneWallLos ) );

    // Rodent forages poisoned bait (signature 42) once -> learns Garcia-effect bait aversion immediately!
    constexpr uint16_t kRatPoisonSig = 42u;
    taste.submitContact( ChemoContactEvent{
        .tasterEntity = rodent, .sourceEntity = baitEntity,
        .samplePosM = V3{ 2.0f, 0.5f, 0.05f }, .action = ChemoContactAction::Forage,
        .profile = MaterialChemicalProfile::poisonedBait( kRatPoisonSig, /*sweet=*/0.70f, /*toxin=*/0.65f )
    } );
    taste.tick( ecs, dtSec, env );

    // Future encounters with chemicalSignatureId == 42 (even disguised as sweet food) emit kFlagAversiveWarning!
    if ( const auto* tc = ecs.get<TasteSenseComponent>( rodent );
         tc && tc->isSignatureAversive( kRatPoisonSig ) ) {
        // Trigger rodent flee / avoid-bait behavior directly from standalone TasteSenseComponent!
    }
}
```

### 9.6 Recipe 6: Deterministic `1T == 18T` Multi-Archetype Digest & Zero-Alloc Regression Gate

Replicates the production CI verification pattern from `ComposableSensesTest.cpp` Suite 9 to ensure custom profiles or lifted config overrides never break bitwise determinism or introduce steady-state allocations:

```cpp
uint64_t computeSensoryWorldDigest( const engine::ecs::Registry& ecs,
                                    std::span<const Entity> entities,
                                    const engine::events::EventBus& bus ) noexcept {
    uint64_t h = 14695981039346656037ull;
    for ( const Entity e : entities ) {
        if ( const auto* s  = ecs.get<SightSenseComponent>( e ) )
            h = engine::ai::senses::detail::fnv1aMixBytes( h, s, sizeof( *s ) );
        if ( const auto* hr = ecs.get<HearingSenseComponent>( e ) )
            h = engine::ai::senses::detail::fnv1aMixBytes( h, hr, sizeof( *hr ) );
        if ( const auto* sm = ecs.get<SmellSenseComponent>( e ) )
            h = engine::ai::senses::detail::fnv1aMixBytes( h, sm, sizeof( *sm ) );
        if ( const auto* tc = ecs.get<TouchSenseComponent>( e ) )
            h = engine::ai::senses::detail::fnv1aMixBytes( h, tc, sizeof( *tc ) );
        if ( const auto* ts = ecs.get<TasteSenseComponent>( e ) )
            h = engine::ai::senses::detail::fnv1aMixBytes( h, ts, sizeof( *ts ) );
        if ( const auto* cx = ecs.get<SensoryCortexComponent>( e ) )
            h = engine::ai::senses::detail::fnv1aMixBytes( h, cx, sizeof( *cx ) );
    }
    return h ^ bus.digest();
}
```

### 9.7 Recipe 7: Coupling `CortexFusedCueEvent` to `SocialMemoryWorld` & `ContextualResponseDatabase`

Demonstrates loose EventBus wiring from `SensoryCortexSystem` into Living-World physical witness gossip (`SocialMemoryWorld`) and specificity-scored guard barks (`ContextualResponseDatabase`) with zero header coupling inside the sense engines:

```cpp
// Drains CortexFusedCueEvent from EventBus and forwards emergent cues to SocialMemory & Barks!
void forwardCortexCuesToLivingWorld( engine::events::EventBus& bus,
                                     engine::events::EventCursor<CortexFusedCueEvent>& cueCur,
                                     engine::ai::SocialMemoryWorld& social,
                                     engine::ai::ContextualResponseDatabase& barks,
                                     float simTimeSec ) noexcept {
    auto res = bus.tryDrain<CortexFusedCueEvent>( cueCur );
    if ( !res )
        return;

    engine::ai::ResponseQueryContext qCtx{};
    for ( const auto& env : res.value() ) {
        const auto& cue = env.payload;
        const V3 pos{ cue.posM[0], cue.posM[1], cue.posM[2] };
        const uint32_t npcSlot = cue.observerEntity.index;

        if ( cue.semanticTag == toTagU16( SensoryTag::FireNearby ) ) {
            // Seed a physical FireHazard rumor into witness NPC so nearby faction guards react!
            social.recordEpisodicEvent(
                npcSlot, engine::ai::EpisodicEventKind::WitnessedAmbush,
                cue.primarySource.index, npcSlot, pos, cue.confidence01, simTimeSec,
                engine::ai::RumorTopic::FireHazard, /*escapingWitness=*/true, /*playerCaused=*/true, &bus );
            qCtx.clear();
            qCtx.set( engine::ai::response_fact::kRumorTopic,
                      static_cast<int32_t>( engine::ai::RumorTopic::FireHazard ) );
            (void)barks.query( /*conceptFire=*/14u, qCtx, npcSlot, simTimeSec,
                               engine::ai::kAnySpeakerRole, pos, 0u, &bus );
        } else if ( cue.semanticTag == toTagU16( SensoryTag::AmbushBehind ) ) {
            // Immediate rear-ambush witness event + high-priority interrupt bark!
            social.recordEpisodicEvent(
                npcSlot, engine::ai::EpisodicEventKind::WitnessedAmbush,
                cue.primarySource.index, npcSlot, pos, 0.96f, simTimeSec,
                engine::ai::RumorTopic::AlleyAmbush, /*escapingWitness=*/true, /*playerCaused=*/true, &bus );
            qCtx.clear();
            qCtx.set( engine::ai::response_fact::kNearMissRecent, 1 );
            (void)barks.query( /*conceptSpotted=*/10u, qCtx, npcSlot, simTimeSec,
                               engine::ai::kAnySpeakerRole, pos, 0u, &bus );
        }
    }
}
```

---

## 10. Deep Physical Calibration, Worked Numerical Proofs & Struct Reference (All 7 Headers)

### 10.1 Exact `SensoryObservation::auxMetric()` & `subChannel` Decoding Table

Because every sense shares the compact 64-byte `SensoryObservation` transport struct, downstream VFX, telemetry, HTN, and audio systems decode `subChannel` (`uint8_t`) and `auxMetric()` (`auxMetricQ12 / 4096.0f`, range `[0.0, 15.9997]`) according to `obs.modality`:

| `obs.modality` | `obs.subChannel` Meaning | `obs.auxMetric()` Meaning | `obs.flags` Set |
|---|---|---|---|
| `Sight` (`1`) | `SightConeZone` (`1:Foveal`, `2:Binocular`, `3:Monocular`) | `SpectralBand` bitmask (`1:Photopic`, `2:Scotopic`, `4:UV`, `8:NIR`, `16:Thermal`) | `kFlagValid`; `kFlagOverload \| kFlagThreat` on Flashbang |
| `Hearing` (`2`) | `HearingBand` (`0:SubBass .. 4:Ultrasonic`) | `uncertaintyConeRad` (`[0.07 .. 3.1416 rad]`) | `kFlagValid`, `kFlagDiffracted` (`bounceCount > 0`), `kFlagThreat` (`WeaponImpact`/`Footstep`), `kFlagOverload` |
| `Smell` (`3`) | Chemical slot (`1:Blood .. 9:FearSweat`) | `min(15.0, totalConcentration)` | `kFlagValid`, `kFlagUpwindGradient` (`windSpeed > 0.20`), `kFlagThreat` (`Smoke`/`Blood`) |
| `TouchCutaneous` (`4`) | `AnatomicalZone` (`0..10`) | `pressureKPa` | `kFlagValid`, `kFlagThreat` (`BackOfNeck`, `WeaponGraze`, `Grab`) |
| `TouchSeismic` (`5`) | `AnatomicalZone::Feet` (`10`) | `min(15.0, bestSeismicAccel)` | `kFlagValid \| kFlagThreat` |
| `TouchAirDraft` (`6`) | `AnatomicalZone::BackOfNeck` (`3`) | `min(15.0, airShearPa)` | `kFlagValid \| kFlagThreat` |
| `TouchThermal` (`7`) | `AnatomicalZone` (`Face` heat, `TorsoFront` cold, `winPain->zone` pain) | `min(15.0, totalFluxWm2 * 0.01)` (heat) or `0` (cold/pain) | `kFlagValid`, `kFlagThreat` (pain or heat `intensity > 0.55`) |
| `Taste` (`8`) | `TasteChannel` (`1..7`) | `bloodFreshness01` (`IronBlood`) OR `updatedAversion` (all others) | `kFlagValid`, `kFlagAversive \| kFlagThreat` (`aversiveWarn`) |

### 10.2 `SightSense`: Complete `SightProfile` / `SightTarget` Structs & 5-Regime Physical Proof Table

#### `SightTarget` (`12` Fields) & `FlashStimulus` (`4` Fields)
- `SightTarget`: `entity`, `posM`, `velMps`, `baseContrast01 (0.85)`, `camouflageFactor01 (1.0=uncamo, 0.15=heavy)`, `backlitSilhouette01 (0..1)`, `surfaceTempC (34.0)`, `uvReflectance01 (0..1)`, `boundingRadiusM (0.45)`, `teamId`, `semanticTag`, `active (true)`.
- `FlashStimulus`: `sourceEntity`, `posM`, `intensityLux (100000.0)`, `radiusM (18.0)`.
- `SightSenseComponent::kFlag*`: `kFlagEnabled (1<<0)`, `kFlagSawThisTick (1<<1)`, `kFlagFovealLock (1<<2)`, `kFlagGlareOverloaded (1<<3)`, `kFlagMotionPop (1<<4)`, `kFlagBacklitSilhouette (1<<5)`.

#### 5-Regime Optical & Thermal Calibration Matrix (Verified Against `ComposableSensesTest.cpp` Suite 3)

| Scenario Regime | Ambient Lux / Fog / Rain | Target Profile (`dist`, `camo`, `vel`, `backlit`) | `humanGuard()` Result | Specialized Species Result | Dominant Physics Mechanism |
|---|---:|---|---|---|---|
| **Wide Rear Flank (`140 deg`)** | `8000 lx` / `0.0` / `0.0` | `10 m`, `camo=1.0`, stationary | **Missed** (`140 deg > 95 deg` half-angle) | **`preyBird310Deg()` Spotted (`Monocular`)** | Exact NEON `cosMono < 0` wide-cone pass (`155.3 deg` half-angle) |
| **Rear Blind Spot (`176 deg`)** | `8000 lx` / `0.0` / `0.0` | `10 m`, `camo=1.0`, stationary | **Missed** | **`preyBird310Deg()` Missed** | Negative control inside bird's `50 deg` rear blind cone |
| **Dim Alley Dark-Adapt + Flash** | `0.45 lx` / `0.0` / `0.0` | `12 m`, `contrast=0.85`, stationary | Unadapted: **Missed** -> 25 s adapt (`> 0.80`): **Spotted** -> Flashbang: **Glare-Blinded (`adapt < 0.30`)** -> 30 s: **Recovered** | — | Scotopic `adaptedGain = 0.14 + 0.86*adapt`, rod bleaching `1 - 0.85*glare` |
| **Rainy Dusk Camouflage Pop** | `8.0 lx` / `0.20` / `0.85` | `14 m`, `camo=0.14`, `0 m/s` vs `4.5 m/s` lateral | Stationary: **Hidden** -> Sprinting `4.5 m/s`: **Spotted (`kFlagMotionPop`)** | — | Tangential `angVel = 0.32 rad/s` exceeds `motionRef = 0.18 rad/s` |
| **Pitch-Dark Dense Fog** | `0.0005 lx` / `1.0` / `0.70` | `16 m`, `surfaceTempC=36.5 C`, `ambient=6 C` | **Blind** (`exp(-0.1785 * 16) = 0.057`) | **`thermalPredator()` Spotted (`kSpectralThermal`)** | Thermal extinction `0.20x` optical (`exp(-0.0357 * 16) = 0.565`) |

### 10.3 `HearingSense`: Two-Pass Psychoacoustic Masking Pipeline & 5-Band dB Matrix

```mermaid
flowchart LR
    Ev["Submitted AcousticEvent Queue (<= 512)"] --> Floor["Compute 5-Band Weather Floor (dbPowerSum of Ambient + Rain + Wind; Ultra <= 8 dB)"]
    Floor --> Pass1["Pass 1: Accumulate Concurrent Maskers (isMasker OR rxDb > 78 dB) + Upward (-12 dB) / Downward (-22 dB) Spread"]
    Pass1 --> TTS{"peakReceivedAnyDb >= overloadThresholdDb?"}
    TTS -->|Yes| SetTTS["Raise tempThresholdShiftDb (max 45 dB) + Emit Thunder Overload Obs"]
    TTS -->|No| Pass2["Pass 2: 4-Wide ARM64 NEON Range Cull + Band SNR vs max(profThresh + TTS, maskFloor)"]
    SetTTS --> Pass2
    Pass2 --> Win{"Best Weighted SNR >= minSnrDb (2.0 dB)?"}
    Win -->|Yes| Cone["Compute Binaural ITD/ILD Cone (or pi rad if headWidthM == 0) -> apparentEntryPosM"]
    Win -->|No| Silent["Silent Tick (receivedSnrDb = 0)"]
    Cone --> Emit["Write HearingSenseComponent (68 B) + Publish 64 B SensoryObservation"]
```

#### Exact 5-Band Noise Floor, Air Absorption & Occlusion Scaling Matrix

| `HearingBand` | Frequency Range | Rain Noise Floor (`rain=1.0`) | Wind Noise Floor (`wind=18 m/s`) | Air Absorption (`dB/m`) | Wall Occlusion Multiplier (`0.65 + 0.20*b`) | Human Threshold / Weight | Rodent Threshold / Weight |
|---|---|---:|---:|---:|---:|---:|---:|
| `kBandSubBass` (`0`) | `10 – 80 Hz` | `30.0 dB` | `48.0 dB` | `0.002` | `0.65x` | `42 dB / 0.70` | `54 dB / 0.55` |
| `kBandLowMid` (`1`) | `80 – 500 Hz` | `42.0 dB` | `42.0 dB` | `0.008` | `0.85x` | `26 dB / 0.90` | `36 dB / 0.75` |
| `kBandMid` (`2`) | `500 – 4,000 Hz` | `50.0 dB` | `32.0 dB` | `0.025` | `1.05x` | `18 dB / 1.00` | `24 dB / 0.95` |
| `kBandHigh` (`3`) | `4 – 20 kHz` | `52.0 dB` | `24.0 dB` | `0.090` | `1.25x` | `24 dB / 0.95` | `18 dB / 1.05` |
| `kBandUltrasonic` (`4`) | `20 – 80 kHz` | **`6.0 dB`** | **`4.0 dB`** | `0.350` | `1.45x` | `125 dB / 0.00` (deaf) | **`12 dB / 1.25`** (acute) |

### 10.4 `SmellSense`: Weather Decay Kinetics & Full 10-Slot Chemical Affinity Matrix

Under default `smell_sense_config.json` (`baseDecay = 0.06/s`, `rainWashout = 6.5`, `humidityBoost = 1.6`), a `15-second` ground `Blood` trail (`groundTrail = true`) evolves across four weather extremes:

| Weather Regime | `rain01` | `humidity01` | Effective Decay Rate `effDecay` ($s^{-1}$) | 15 s Exponential Factor $e^{-\lambda \cdot 15}$ | Gameplay Effect |
|---|---:|---:|---:|---:|---|
| **High-Humidity Marsh** | `0.00` | `0.95` | `0.0238 / s` | **`0.700`** | Long-lasting scent trails + `1.33x` mucosal sensitivity boost |
| **Mild Dry Day** | `0.00` | `0.40` | `0.0366 / s` | `0.578` | Baseline tracking persistence |
| **Arid Desert Air** | `0.00` | `0.05` | `0.0556 / s` | `0.434` | Trails dry & fade `> 1.45x` faster than humid marsh |
| **Heavy Storm Rain** | `1.00` | `0.40` | **`0.2744 / s`** (`7.5x` dry!) | **`0.0163`** | Heavy rain washes out trails `> 5x` faster than dry weather |

#### Complete 10-Slot `SmellProfile::chemicalAffinity` Table (`0..9`)

| Preset | `0:None` | `1:Blood` | `2:Smoke` | `3:WetWool` | `4:Iron` | `5:Oil` | `6:Carrion` | `7:Food` | `8:Pheromone` | `9:FearSweat` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `humanGuard()` | `0.3` | `0.8` | **`1.5`** | `0.5` | `0.4` | `0.9` | `1.1` | `0.8` | `0.1` | `0.3` |
| `houndTracker()` | `0.6` | **`1.8`** | `1.2` | `1.1` | `0.9` | `1.0` | `1.4` | `1.3` | `1.6` | **`1.7`** |
| `foragingRodent()` | `0.5` | `1.2` | `1.3` | `0.8` | `0.7` | `1.1` | `1.5` | **`1.9`** | `1.7` | `1.4` |
| `blindSubterranean()` | `0.6` | **`1.9`** | `1.4` | `1.0` | `1.0` | `0.9` | `1.5` | `1.1` | `1.3` | **`1.8`** |

### 10.5 `TouchSense`: `AnatomicalZone` Multipliers, `MaterialTraits` Substrates & All 5 Input Structs

#### `AnatomicalZone` (`uint8_t`, `0..10`) Sensitivity Multipliers (`anatomicalSensitivity()`)

| `AnatomicalZone` | Enum | Gain Multiplier | Special Behavioral Trigger |
|---|---:|---:|---|
| `BackOfNeck` | `3` | **`prof.backOfNeckAlertGain` (`2.40x`)** | Forces `SensoryTag::BackOfNeckBrush`, `+0.45` intensity floor, `>= 0.90` confidence, triggers Cortex `AmbushBehind`! |
| `Face` (`2`), `Hands` (`8`) | `2, 8` | `1.65x` | High mechanoreceptor acuity (`Face` also receives radiant heat `subChannel`) |
| `Head` (`1`), `TorsoBack` (`5`) | `1, 5` | `1.25x` | Elevated rear-body brush sensitivity |
| `Feet` (`10`) | `10` | `1.15x` | Default `subChannel` for `TouchSeismic` Rayleigh ground impulses |
| `Generic` (`0`), `TorsoFront` (`4`), `LeftArm` (`6`), `RightArm` (`7`), `Legs` (`9`) | `0,4,6,7,9` | `1.00x` | Baseline cutaneous sensitivity (`TorsoFront` receives `ColdDrain`) |

#### Complete Somatosensory Input Event Schemas (`TouchSense.hpp`)

| Input Struct | Exact Fields | Typical Physical Magnitudes |
|---|---|---|
| `CutaneousContactEvent` | `observerEntity`, `sourceEntity`, `contactPosM`, `pressureKPa (1.0)`, `kind` (`GarmentBrush..WeaponGraze`), `zone` | Light cloak brush `0.35 kPa`, raindrop `0.15 kPa`, weapon graze `3.5 kPa` |
| `SeismicImpulseEvent` | `sourceEntity`, `originPosM`, `impulseEnergyJ (25.0)`, `dominantFreqHz (28.0)`, `maxRangeM (35.0)`, `substrateStockId (StockWhin)`, `substrateWetness01`, `substrateIce01`, `teamId`, `semanticTag` | Footstep `15–45 J` @ `25–30 Hz`; beam collapse `5000+ J` @ `12 Hz`; `StockWhin > StockOak > StockClay(wet)=0` |
| `AirWakeEvent` | `sourceEntity`, `originPosM`, `velocityMps`, `wakeRadiusM (1.6)`, `characteristicWidthM (0.12)`, `kind` (`BladeSwing..ProjectilePass`), `teamId` | Fast blade swing `22 m/s`, `width=0.12 m` -> shear `>> 0.45 Pa` at `0.7 m` in `0 lux` |
| `ThermalSource` | `sourceEntity`, `posM`, `radiantPowerW (12000)`, `maxRangeM (16.0)`, `semanticTag`, `active` (factory: `fromBlackbody`) | Oil lamp `~150 W`, hearth/campfire `10–40 kW`, forge `~80 kW` |
| `PainImpulseEvent` | `observerEntity`, `sourceEntity`, `impactPosM`, `painIntensity01 (0.8)`, `zone` | Overrides radiant heat/cold in Channel 4 with `confidence = 0.98`, `uncertainty = 0.15 m` |

### 10.6 `TasteSense`: Blood Oxidation Curve & Lifted Sideband Memory Formula

- **Blood-Trail Oxidation Kinetics (`bloodFreshness01 = exp(-0.693147 * ageSec / 300.0)`):**
  - `age = 0 s`: `1.000` (active bleed)
  - `age = 15 s`: **`0.966`** (prey seconds away — verified `> 0.93` in Suite 7)
  - `age = 150 s`: `0.707` (recent trail)
  - `age = 300 s`: `0.500` (one half-life)
  - `age = 900 s`: **`0.125`** (3 half-lives stale — verified `< 0.15` in Suite 7)
- **Lifted Aversion Ring Memory Formula (`aversion_ring_capacity = C`):**
  - `C <= 8`: **0 extra bytes** (all 8 `TasteAversionEntry` slots live inline inside `72 B` `TasteSenseComponent`).
  - `C > 8` (up to `256`): `GustatorySystem::reserve()` allocates `maxTasters * 4 * ((C - 8) * 4 + 2)` bytes (`extraAversions_` + `extraAversionCursor_`). Example: `maxTasters = 512, C = 24` adds `2,048 * (16 * 4 + 2) = 135.2 KiB`.

### 10.7 `SensoryCortex`: Worked Bayesian Log-Odds Proof, `CortexProfile`s & `CortexHtnRelations`

#### Worked Numerical Proof: `Smell(Smoke)` + `TouchThermal(RadiantHeat)` -> `FireNearby` in `0 lux` Darkness
Suppose a `blindSubterranean()` hunter (`crossModalSynergyScale = 1.25`) receives:
1. `Smell(Smoke)`: `pos = (1.2, 0.2, 1.0)`, `sigma_S = 2.0 m`, `conf = 0.75` -> `invVarS = 0.25`, `smellWeight * logit(0.75) = 0.85 * 1.099 = +0.934`.
2. `TouchThermal(RadiantHeat)`: `pos = (3.5, 0.5, 1.0)`, `sigma_H = 0.9 m`, `conf = 0.85` -> `invVarH = 1.235`, `touchWeight * logit(0.85) = 1.15 * 1.735 = +1.995`.
3. **Inverse-Variance Fused Location & Shrunk Uncertainty:**
   - `invVarSum = 0.25 + 1.235 = 1.485` -> `fireUnc = 1 / sqrt(1.485) = 0.821 m` (**strictly tighter** than both `2.0 m` and `0.9 m`!).
   - `firePos = (0.25*(1.2, 0.2, 1.0) + 1.235*(3.5, 0.5, 1.0)) / 1.485 = (3.11, 0.45, 1.0)` (weighted toward the sharper radiant measurement!).
4. **Corroborated Log-Odds & Confidence:**
   - `synergy = 1.35 * 1.25 * 1.4 = +2.3625`
   - `fireLogOdds = 0.934 + 1.995 + 2.3625 = +5.2915` -> `fireConf = 1 / (1 + exp(-5.2915)) = 0.995` (`99.5%` confidence `FireNearby` in total `0 lux` darkness!).

#### `CortexProfile` Species Comparison & Lifted Sideband Memory Sizing

| `CortexProfile` Preset | `beliefDecayScale` | `crossModalSynergyScale` | `overloadResistance` | `attentionResponsiveness` | `threatSalienceBoost` |
|---|---:|---:|---:|---:|---:|
| `humanGuard()` | `1.00` | `1.00` | `1.00` | `1.00` | `1.35` |
| `blindSubterranean()` | `1.00` | **`1.25`** | `0.85` (blast-vulnerable) | `1.30` | `1.35` |
| `foragingRodent()` | `1.35` (short memory) | `1.00` | `1.00` | **`1.40`** | **`1.65`** (skittish) |

- **Lifted Cortex Memory Formula:** Raising `max_fused_beliefs_per_entity = B` (`> 4`, up to `64`) allocates `maxEntities * 4 * (B - 4) * 40 B` in `extraBeliefsByEntity_`. Raising `max_obs_per_entity_per_tick = O` (`[1, 256]`) sizes `incomingFlat_` to `maxEntities * O * 64 B`.

#### Exact `CortexHtnRelations` Tuple Schema (`SensoryCortexSystem::syncToHtnWorldState`)

| Field | Header Default ID | Recommended Unified ID | Arity | Exact Tuple Arguments | Quantization / Trigger |
|---|---:|---:|---:|---|---|
| `perceivesSource` | `20` *(collides w/ Squad!)* | **`60`** | `4` | `(entityIdx, sourceIdx, modalityMask, confPermille)` | Emitted per active inline belief with valid `sourceEntity` |
| `fusedHypothesis` | `21` *(collides w/ Squad!)* | **`61`** | `4` | `(entityIdx, emergentTag, confPermille, uncertaintyCm)` | Emitted when `cx.hasEmergentHypothesis()` |
| `attentionBearing` | `22` *(collides w/ Squad!)* | **`62`** | `4` | `(entityIdx, encodeHtnCoordM(dx), encodeHtnCoordM(dy), encodeHtnCoordM(dz))` | Emitted when `cx.attentionSalience01 > 0.10` |
| `sensoryOverload` | `23` *(collides w/ Squad!)* | **`63`** | `2` | `(entityIdx, overloadPermille)` | Emitted when `cx.overloadLevel01 > 0.10` |
| `avoidsChemical` | `24` | **`64`** | `2` | `(entityIdx, chemicalSignatureId)` | Emitted for inline `TasteSenseComponent` entries with `aversion01 >= 0.35` |

### 10.8 Authoring Custom Species Profiles: Complete Field-by-Field Catalog

All six `*Profile` structs are deduplicated via `std::memcmp` in `registerProfile()` (returning a `uint16_t profileIdx`), so authoring dozens of distinct creatures adds only tens of bytes of shared immutable resource storage.

#### `SensoryEnvironment` (Shared Weather & Ambient Input Across All 5 Senses)

| Field | Type | Default | Physical Meaning & Consuming Senses |
|---|---|---:|---|
| `ambientLightLux` | `float` | `1000.0` | `0.001` starless night, `0.45` dim alley, `1.0` moonlight, `1000` overcast, `50000` sun (`Sight`) |
| `fogDensity01` | `float` | `0.0` | `[0..1]` Beer-Lambert optical fog extinction (`Sight`: optical `1.0x`, thermal `0.20x`) |
| `rainIntensity01` | `float` | `0.0` | `[0..1]` Rain extinction (`Sight`), 5-band noise floor (`Hearing`), `6.5x` washout (`Smell`), cold drain (`Touch`) |
| `humidity01` | `float` | `0.50` | `[0..1]` Plume decay slowdown (`1 / (1 + 1.6*h)`) + mucosal sensitivity (`1 + 0.35*h`) (`Smell`) |
| `ambientTempC` | `float` | `14.0` | Degrees Celsius baseline for thermal body contrast (`Sight`) and cold-rain skin drain (`Touch`) |
| `ambientNoiseFloorDb` | `float` | `22.0` | Quiet background floor dB SPL (clamped `<= 8 dB` for `kBandUltrasonic`) (`Hearing`) |
| `windVelocityMps` | `V3` | `{0, 0, 0}` | Default wind vector (`Hearing` wind floor, `Smell` advection & anemotaxis, `Touch` convective cooling) |
| `simTimeSec` | `float` | `0.0` | Monotonic simulation clock in seconds (`LOS cache TTL`, observation timestamps, overload window) |

#### `SightProfile` (All `22` Tunable Fields)

| Field | Default (`humanGuard`) | Units | Physical Role |
|---|---:|---|---|
| `fovealRangeM` / `binocularRangeM` / `monocularRangeM` | `34.0` / `24.0` / `18.0` | `m` | Max detection reach for each concentric cone zone |
| `fovealHalfAngleRad` / `binocularHalfAngleRad` / `monocularHalfAngleRad` | `0.22` / `1.05` / `1.66` | `rad` | Horizontal half-angles (`> pi/2` engages branchless wide-FOV NEON) |
| `verticalHalfAngleRad` | `0.72` | `rad` | Vertical cone elevation half-angle (`tan(vert)` cull) |
| `fovealAcuity` / `binocularAcuity` / `monocularAcuity` | `1.15` / `0.85` / `0.52` | scalar | Contrast signal multiplier per retinal region |
| `monocularMotionGain` | `1.45` | scalar | Peripheral motion-pop multiplier (e.g., `1.90` on rodents) |
| `photopicTransitionLux` / `scotopicMinLux` | `10.0` / `0.002` | `lx` | Cone half-saturation lux and rod absolute detection floor |
| `scotopicSensitivity` | `0.68` | scalar | Peak dark-adapted rod responsiveness (`0.92` on nocturnal predators) |
| `darkAdaptTauSec` / `lightAdaptTauSec` / `glareRecoveryTauSec` | `12.0` / `1.2` / `2.5` | `s` | Asymmetric rod dark-adaptation, fast photopic light-adaptation & flash recovery |
| `uvSensitivity` / `nirSensitivity` / `thermalSensitivity` | `0.0` / `0.0` / `0.0` | scalar | Non-human spectral sensitivity gains (`0` disables band) |
| `thermalRangeM` | `0.0` | `m` | Max infrared body-heat detection distance (cuts fog & `0 lux` darkness) |
| `spectralMask` | `Photopic \| Scotopic` | bitmask | Bitmask of `SpectralBand` (`1:Photopic`, `2:Scotopic`, `4:UV`, `8:NIR`, `16:Thermal`) |

#### `HearingProfile`, `SmellProfile`, `TouchProfile` & `TasteProfile` Tunable Field Catalog

| Profile Struct | Exact Tunable Fields & Defaults | Key Species Calibration Tips |
|---|---|---|
| `HearingProfile` (`8` fields) | `bandThresholdDb[5]` (`{42,26,18,24,125}`), `bandWeight[5]` (`{0.70,0.90,1.00,0.95,0.0}`), `maxRangeM` (`55`), `binauralBaselineConeRad` (`0.12`), `headWidthM` (`0.17`), `overloadThresholdDb` (`108`), `ttsRecoveryDbPerSec` (`10`), `gainScale` (`1.0`) | Set `headWidthM = 0.0f` for monaural sensors (`cone = pi`); lower `bandThresholdDb[4]` (`12–16 dB`) and raise `bandWeight[4]` (`> 1.0`) for ultrasonic creatures |
| `SmellProfile` (`8` fields) | `detectionThreshold` (`0.06`), `sensitivityGain` (`1.0`), `maxSniffRangeM` (`35`), `habituationRatePerSec` (`0.55`), `habituationRecoveryPerSec` (`0.30`), `maxHabituationAtten` (`0.65`), `crossMaskingResistance` (`1.0`), `chemicalAffinity[10]` | Lower `detectionThreshold` (`0.015–0.025`) and raise `sensitivityGain` (`2.1–2.6`) for tracking hounds; tune `crossMaskingResistance` to govern smoke immunity |
| `TouchProfile` (`12` fields) | `enabledChannels` (`kTouchAll`), `cutaneousThresholdKPa` (`0.25`), `cutaneousGain` (`1.0`), `backOfNeckAlertGain` (`2.4`), `seismicThreshold` (`0.035`), `seismicMaxRangeM` (`28`), `seismicGain` (`1.0`), `airDraftSensitivity` (`1.0`), `airDraftMaxRangeM` (`4.5`), `thermalSensitivity` (`1.0`), `thermalMaxRangeM` (`18`), `coldInsulation01` (`0.35`) | Mask `enabledChannels` to skip unused touch sub-channels at `0` cost; tune `coldInsulation01` (`0.8+` for heavy fur/winter cloak) to prevent premature `ColdDrain` |
| `TasteProfile` (`7` fields) | `bitterSensitivity` (`1.0`), `sweetAffinity` (`1.0`), `bloodAffinity` (`0.5`), `saltAffinity` (`0.6`), `poisonSensitivity` (`1.0`), `learningRate` (`0.85`), `detectionThreshold` (`0.08`) | Raise `bloodAffinity` (`1.85`) for trail-licking trackers; raise `learningRate` (`0.92`) and `bitterSensitivity` (`1.5`) for 1-trial bait-shy vermin |

#### Copy-Paste Custom Species Factory Examples (Barn Owl, Pit Viper, Sewer Pressure Trap)

```cpp
// 1. Nocturnal Barn Owl: hyper-scotopic + UV + pinpoint binaural ultrasonic hearing (348 B w/ Cortex)
inline SightProfile makeBarnOwlSight() noexcept {
    SightProfile p = SightProfile::preyBird310Deg();
    p.binocularHalfAngleRad = 0.62f;  // ~71 deg forward binocular hunting overlap
    p.monocularHalfAngleRad = 1.92f;  // ~220 deg total FOV
    p.scotopicSensitivity   = 0.96f;
    p.darkAdaptTauSec       = 4.0f;
    p.spectralMask          = kSpectralPhotopic | kSpectralScotopic | kSpectralUV;
    return p;
}

inline HearingProfile makeBarnOwlHearing() noexcept {
    HearingProfile p = HearingProfile::houndPredator();
    p.bandThresholdDb         = { 44.0f, 18.0f, 8.0f, 6.0f, 10.0f }; // Asymmetric-ear vole rustle detection!
    p.binauralBaselineConeRad = 0.045f; // ~2.6 deg acoustic triangulation accuracy
    return p;
}

// 2. Thermal Pit Viper: infrared pit-organ Sight + Seismic ground vibration + Tongue-flick Taste (240 B, no Cortex)
inline SightProfile makePitViperSight() noexcept {
    SightProfile p{};
    p.fovealRangeM       = 6.0f;
    p.binocularRangeM    = 6.0f;
    p.monocularRangeM    = 8.0f;
    p.thermalSensitivity = 1.45f;
    p.thermalRangeM      = 12.0f;
    p.spectralMask       = kSpectralPhotopic | kSpectralThermal;
    return p;
}
```

### 10.9 Complete 6-System Public API Quick-Reference Matrix

| System Class | Setup / Registration Methods | Per-Tick Submission Methods (`0` Alloc) | Execution & Readback Methods (`0` Alloc) | Static Size & Telemetry |
|---|---|---|---|---|
| `SightSenseSystem` | `reserve(maxObs, maxTgts)`, `registerProfile(SightProfile)`, `addTarget(SightTarget)`, `clearTargets()` | `updateTarget(idx, pos, vel, camo, backlit, active)`, `submitFlash(FlashStimulus)` | `tick(reg, dt, env, losCb, bus, ns, dom, maxT)`, `observations()` | `bytesPerComponent()` (`68`), `lastTickLosChecks()`, `lastEvaluatedCount()`, `profileCount()` |
| `HearingSenseSystem` | `reserve(maxLst, maxEv)`, `registerProfile(HearingProfile)` | `submitEvent(AcousticEvent)`, `clearEvents()` | `tick(reg, dt, env, bus, ns, dom, maxT)`, `observations()` | `bytesPerComponent()` (`68`), `lastEvaluatedCount()`, `profileCount()` |
| `OlfactoryPlumeField` | `reserve(maxSml, maxPuffs)`, `registerProfile(SmellProfile)`, `clearPuffs()` | `emitPuff(src, pos, chem, conc, radius, groundTrail, vel)` | `stepPlumes(dt, env, windCb, maxT)`, `tick(reg, dt, env, windCb, wallCb, bus, ns, dom, maxT)`, `sampleConcentrationAt(pos, chem)`, `observations()` | `bytesPerComponent()` (`68`), `bytesPerPuff()` (`48`), `activePuffCount()`, `lastEvaluatedCount()` |
| `SomatosensorySystem` | `reserve(maxEnt)`, `registerProfile(TouchProfile)`, `addThermalSource(ThermalSource)`, `clearThermalSources()` | `submitCutaneous(...)`, `submitSeismic(...)`, `submitAirWake(...)`, `submitPain(...)` | `tick(reg, dt, env, thermalLos, bus, ns, dom, maxT)`, `observations()`, `evaluateSubstrateSeismic(...)` | `bytesPerComponent()` (`68`), `lastEvaluatedCount()`, `profileCount()` |
| `GustatorySystem` | `reserve(maxTst, maxCont)`, `registerProfile(TasteProfile)` | `submitContact(ChemoContactEvent)`, `static reinforceMalaiseAversion(reg, ent, sigId, sev)` | `tick(reg, dt, env, bus, ns, dom, maxT)`, `queryEntityAversion01(reg, e, sigId)`, `observations()` | `bytesPerComponent()` (`72`), `lastEvaluatedCount()`, `profileCount()` |
| `SensoryCortexSystem` | `reserve(maxEnt, maxIn)`, `static registerEvents(bus)`, `registerProfile(CortexProfile)` | `clearStagedObservations()`, `submitObservation(obs)`, `submitObservations(span)`, `drainFromEventBus(bus, cur)` | `tick(reg, dt, simT, bus, ns, dom, maxT)`, `static syncToHtnWorldState(reg, ws, rels)`, `findEntityBeliefBySource(reg, obs, src)`, `activeEntityBeliefCount(reg, obs)` | `bytesPerComponent()` (`212`), `lastEvaluatedCount()`, `profileCount()` |

### 10.10 Full 512-Entity Heterogeneous Encounter Memory Budgeting Worksheet

To plan district RAM budgets accurately, calculate both **ECS component pool RAM** (strictly proportional to attached archetypes) and **shared system scratch/pool RAM** (allocated once at `reserve()`):

| Allocation Category | Exact Formula (Default Configs) | 512-Entity Mixed World (128 Tripwires + 128 Blind Hunters + 128 Rodents + 128 Guards) |
|---|---|---:|
| **ECS Components (128 Tripwires @ 100 B)** | `128 * (32 + 68)` | `12.5 KiB` |
| **ECS Components (128 Rodents @ 376 B)** | `128 * (32 + 68*4 + 72)` | `47.0 KiB` |
| **ECS Components (128 Blind Hunters @ 448 B)** | `128 * (32 + 68*3 + 212)` | `56.0 KiB` |
| **ECS Components (128 Human Guards @ 448 B)** | `128 * (32 + 68*3 + 212)` | `56.0 KiB` |
| **Total ECS Per-Entity Sensory State (512 Actors)** | Sum of all 4 archetypes | **`171.5 KiB` (`343 B/actor` avg = `47.8x` < UE 5.9's `8,192 KiB`!)** |
| **`OlfactoryPlumeField` Pool (`2,048` Puffs)** | `2,048 * (48 B + 4 B idx + 16 B SoA)` | `136.0 KiB` |
| **`SightSenseSystem` Broadphase & LOS Cache** | `512 * 4 * 12 B + 1,024 * 4 * 16 B + 256 targets` | `~108.0 KiB` |
| **`SensoryCortexSystem` Staging & Scatter Flat** | `4,096 * 64 B staged + 512 * 8 * 64 B incoming` | `512.0 KiB` |
| **`EventBus` Rings (`SensoryStimulus` + `CortexFusedCue`)** | `512 * 64 B + 256 * 48 B` | `44.0 KiB` |
| **Grand Total (512 Mixed Entities + All 6 System Pools)** | ECS + Shared Pools + Rings | **`~1.12 MiB` total (vs. `8.0+ MiB` in UE 5.9 for actors alone!)** |

```mermaid
xychart-beta
    title "512 Mixed-Archetype Actors: Total Sensory ECS RAM (KiB) vs UE 5.9 (8,192 KiB)"
    x-axis ["128 Tripwires", "128 Rodents", "128 Blind Hunters", "128 Human Guards", "All 512 OrraMetal", "UE 5.9 (512 Actors)"]
    y-axis "KiB (Log-Annotated Scale Cap = 8500)" 0 --> 8500
    bar [12.5, 47.0, 56.0, 56.0, 171.5, 8192.0]
```

### 10.11 18-Core Parallelization, ARM64 NEON SIMD & Bitwise Determinism Matrix

Every sense system and `SensoryCortexSystem` obeys the exact same four-stage **Gather -> Parallel Compute -> Deterministic Sequential Writeback -> Clear Queue** discipline so `1T` and `18T` produce identical FNV-1a digests across every byte of every component and `EventBus` ring:

| System | Parallel Dispatch Gate | Chunk Size | ARM64 NEON 4-Wide SIMD Path | Deterministic Sequential Commit |
|---|---|---:|---|---|
| `SightSenseSystem` | Broadphase: `workCount_ >= parallelMinObservers` (`32`); Post-LOS: `workCount_ >= 2048` | `32` / `64` | SoA `tgtPosX_/Y_/Z_` distance + vertical `tanVertSq` + exact branchless narrow/wide horizontal cone (`vld1q_f32`, `vmlaq_f32`, `vaddvq_u32`) | Round-robin LOS pass (`losRoundRobinCursor_`), `registry.replace<SightSenseComponent>()`, `order++` publish |
| `HearingSenseSystem` | `workCount_ >= parallelMinListeners` (`32`) | `32` | SoA `evPosX_/Y_/Z_` + `evMaxRangeSq_` range cull (`vminq_f32`, `vcleq_f32`, `std::countr_zero`) | `registry.replace<HearingSenseComponent>()`, `primaryObs` then `overloadObs` with `order++` |
| `OlfactoryPlumeField` | `stepPlumes`: `nPuffs >= 1024`; `evaluateSmeller`: `workCount_ >= parallelMinSmellers` (`32`) | `128` / `32` | Compacted active-puff SoA `soaPosX_/Y_/Z_` + `soaCutoffSq_` (`3.2 * sigma`) range cull | `registry.replace<SmellSenseComponent>()`, `primaryObs` with `order++` |
| `SomatosensorySystem` | `workCount_ >= parallelMinEntities` (`32`) | `32` | Seismic SoA `seisPosX_/Y_/Z_` + `seisMaxRangeSq_` range cull + `MaterialTraits` cache | `registry.replace<TouchSenseComponent>()`, up to 4 sub-channel `outObs[0..obsCount-1]` with `order++` |
| `GustatorySystem` | `workCount_ >= parallelMinTasters` (`32`) AND `contactCount_ > 0` | `32` | Scalar contact match (direct physical contact stream) | `registry.replace<TasteSenseComponent>()`, `primaryObs` with `order++` |
| `SensoryCortexSystem` | `workCount_ >= parallelMinEntities` (`32`) AND `stagedCount_ >= 64` | `32` | Scalar Bayesian log-odds + inverse-variance fusion per isolated `CortexWork` slot | `registry.replace<SensoryCortexComponent>()`, conditional `SightSenseComponent` focus edit, `CortexFusedCueEvent` with `order++` |

#### Recommended Per-Frame Multi-Sense Tick Order & `EventBus` Overflow Guidance
1. **Submit Stimuli Before Sense Ticks:** `Sight::updateTarget`/`submitFlash`, `Hearing::submitEvent`, `Smell::emitPuff`, `Touch::submit*`/`addThermalSource`, `Taste::submitContact`.
2. **Tick Hearing, Smell, Touch, Taste First (Optional Immediate Focus Loop):** If you want same-frame audio/touch cues to narrow a guard's vision cone within the same frame, tick `Hearing`/`Smell`/`Touch`/`Taste` -> `Cortex` -> `Sight` (or run all 5 -> `Cortex` -> next frame's `Sight` picks up `focusBias`, as verified in `ComposableSensesTest.cpp` Suite 8a).
3. **Use `OverflowPolicy::DropOldestCounted` for Large Encounters:** When ticking `>= 512` entities that all publish `SensoryStimulusEvent` to `EventBus`, register the event with `bus.registerEvent<SensoryStimulusEvent>(OverflowPolicy::DropOldestCounted)` (matching `ComposableSensesTest.cpp` line 1190) or feed `cortex.submitObservations(sense.observations())` directly from each sense's pre-allocated `ObservationStream` to bypass the `512`-slot ring limit completely.
4. **Always Flush `EventBus` Before `drainFromEventBus()`:** `bus.tryPublish()` writes to the staging buffer; call `bus.flush()` before `cortex.drainFromEventBus(bus, stimCursor)`.
5. **Re-Read Lifted Sidebands via System Accessors:** Whenever `max_fused_beliefs_per_entity > 4` or `aversion_ring_capacity > 8`, query via `cortex.findEntityBeliefBySource(...)` / `cortex.activeEntityBeliefCount(...)` and `taste.queryEntityAversion01(...)`.

#### Exact Per-Sense Component Alignment & M5 Max Cache-Line Packing Summary

| Struct | `sizeof` | `alignof` | Instances / 128 B M5 Max Cache Line | Inline Fixed Arrays Included |
|---|---:|---:|---:|---|
| `SenseEmitterTag` | `16 B` | `4 B` | `8.00` | None |
| `SensoryPoseComponent` | `32 B` | `4 B` | `4.00` | `posM[3]`, `forward[3]`, `velCmps[3]` |
| `FusedBelief` | `40 B` | `8 B` | `3.20` | `posM[3]` |
| `ScentPuff` | `48 B` | `8 B` | `2.67` | `posM[3]`, `velMps[3]` |
| `CortexFusedCueEvent` | `48 B` | `8 B` | `2.67` | `posM[3]` |
| `SensoryObservation` / `SensoryStimulusEvent` | `64 B` | `8 B` | `2.00` | `estimatedPos[3]`, `bearing[3]` |
| `SightSenseComponent` | `68 B` | `8 B` | `1.88` | `focusBiasDir[3]`, `primaryTargetPos[3]` |
| `HearingSenseComponent` | `68 B` | `8 B` | `1.88` | `estimatedPos[3]`, `bearing[3]` |
| `SmellSenseComponent` | `68 B` | `8 B` | `1.88` | `estimatedSourcePos[3]`, `chemotaxisDir[3]` |
| `TouchSenseComponent` | `68 B` | `8 B` | `1.88` | `estimatedPos[3]`, `bearing[3]` |
| `TasteSenseComponent` | `72 B` | `8 B` | `1.78` | `aversionRing[8]` (`32 B` inline Garcia ring) |
| `SensoryCortexComponent` | `212 B` | `8 B` | `0.60` (`1.66` lines) | `beliefs[4]` (`160 B` inline Bayesian beliefs) |

#### Complete Cross-System `EventBus` & `fx::Effect` Integration Summary (`SensoryCommon` + `SensoryCortex`)

| Event / Message | Size / Ring | Producer(s) | Consumer(s) | Zero-Alloc Helper |
|---|---:|---|---|---|
| `SensoryStimulusEvent` | `64 B` / `512` | All 5 `*SenseSystem::tick()` | `SensoryCortexSystem::drainFromEventBus()`, custom game listeners | `emitSensoryObservationEffect(obs)`, `drainSensoryObservationsEffect(cur, fn)` |
| `CortexFusedCueEvent` | `48 B` / `256` | `SensoryCortexSystem::tick()` | `SocialMemoryWorld`, `ContextualResponseDatabase`, `PacingDirector`, HUD | `bus.tryDrain<CortexFusedCueEvent>(cur)` |
| `QuerySensoryStatusMsg` | Open ECS Msg | Any caller (`entity.dispatch(...)`) | All 5 `*SenseComponent`s + `SensoryCortexComponent` | `entity.dispatch(QuerySensoryStatusMsg{}).run(qCtx)` |

### 10.12 Cross-Archetype World Stimulus Response Matrix (8 Canonical Gameplay Scenarios)

Use this matrix as a quick gameplay-design verification rubric when composing creature sensory rigs across an open-world level:

| World Stimulus Scenario | Acoustic Tripwire (`100 B`) | Foraging Rodent (`376 B`) | Blind Subterranean (`448 B`) | Human Guard (`448 B`) | Full 5-Sense + Cortex Predator (`588 B`) |
|---|---|---|---|---|---|
| **1. `140 deg` Rear Flank in Daylight** | Silent (no Sight) | **Spotted** (`292 deg` monocular) | Blind (`0 B` Sight) | Missed (`190 deg` FOV) | Missed optically; detects if upwind/footstep |
| **2. `0.45 lx` Dim Alley (Unadapted vs. 25 s Adapted)** | Silent | **Spotted** fast (`darkAdaptTau=6 s`) | Blind (`0 B` Sight) | Missed at `t=0`, **Spotted** at `t=25 s` | **Spotted** via Thermal immediately (`0 s`) |
| **3. Heavy Storm Rain + Quiet Footstep (`58 dB` @ `12 m`)** | Masked by rain | Masked acoustically; **Seismic** if stone | **Seismic** on stone (`StockWhin`), masked on mud | Masked by rain | **Seismic** on stone + **Thermal** if clear LOS |
| **4. `45 kHz` Ultrasonic Cue During Heavy Storm** | Deaf (`wt=0`) | **Heard (`kBandUltrasonic`)** | **Heard (`kBandUltrasonic`)** | Deaf (`125 dB` thresh) | **Heard (`kBandUltrasonic`, `houndPredator`)** |
| **5. `0 lux` Pitch-Dark Smoke + Brazier (`3.5 m`)** | Silent | Smells Smoke only (`0 B` Cortex) | **Emergent `FireNearby` (`> 0.90` conf)** | Feels RadiantHeat only (`0 B` Smell) | **Emergent `FireNearby` + Thermal Sight** |
| **6. Fast Blade Swing Behind Neck (`0 lux`)** | Silent | **AirWake (`2.1x` vibrissae)** | **AirWake -> Cortex `AmbushBehind` (`0.96`)** | **AirWake -> Cortex `AmbushBehind` (`0.96`)** | **AirWake -> Cortex `AmbushBehind` (`0.96`)** |
| **7. Coincident Flashbang + Thunderclap (`<= 0.65 s`)** | Heard (`135 dB` overload cap, no stun) | Glare + TTS (no Cortex combo) | Hearing TTS only (`0 B` Sight) | **Supra-Additive `SensoryOverload`** (clears focus) | **Supra-Additive `SensoryOverload`** |
| **8. Disguised Sweetened Poison Bait (`sig 42`, Trial 2)** | Ignored (`0 B` Taste) | **`kFlagAversiveWarning` (`PoisonedBait`)** | Ignored (`0 B` Taste) | Ignored (`0 B` Taste) | **`kFlagAversiveWarning` + HTN `avoidsChemical`** |

#### Exact Fixed-Point Quantization Precision Across All 7 Senses Headers

| Struct & Field | Storage Type | Encode / Decode Formula | Range | Resolution |
|---|---|---|---:|---:|
| `SensoryObservation::auxMetricQ12` | `uint16_t` | `clamp(lround(v * 4096), 0, 65535)` | `[0.0, 15.99976]` | `2.44e-4` (`1/4096`) |
| `SensoryPoseComponent::velCmps[3]` | `int16_t[3]` | `clamp(lround(mps * 100), -32767, 32767)` | `[-327.67, +327.67] m/s` | `0.01 m/s` (`1 cm/s`) |
| `LosCandidate::signalQ12` | `uint16_t` | `clamp(lround(sig * 4096), 0, 65535)` | `[0.0, 15.99976]` | `2.44e-4` |
| `LosCandidate::distCm` | `uint16_t` | `clamp(lround(dist * 100), 0, 65535)` | `[0.0, 655.35] m` | `0.01 m` (`1 cm`) |
| `TasteAversionEntry::aversionQ16` | `uint16_t` | `lround(clamp01(v) * 65535)` | `[0.0, 1.0]` | `1.53e-5` (`1/65535`) |
| `FusedBelief::salienceQ16` / `emergentConfQ16` | `uint16_t` | `lround(clamp01(v) * 65535)` | `[0.0, 1.0]` | `1.53e-5` (`1/65535`) |

### 10.13 Seven-Module `ConfigRegistry` Load Keys & Minimal Bootstrap Reference

Every Senses module loads its mirrored strict JSON via `ConfigRegistry::loadEngine<T>(key)` (`schema_version: 1`, `finishStrict()`), allowing project-level overrides without modifying engine headers:

| Header | Config Struct | `loadDefaultConfig` Registry Key | Mirrored JSON Path (`OrraMetal/Engine/Config/...`) | Optional Lifted Override Keys |
|---|---|---|---|---|
| `SensoryCommon.hpp` | `SensoryCommonConfig` | `"AI/Senses/SensoryCommon"` | `AI/Senses/sensory_common_config.json` | — (`default_ring_capacity` must be power of 2) |
| `SightSense.hpp` | `SightSenseConfig` | `"AI/Senses/SightSense"` | `AI/Senses/sight_sense_config.json` | `max_candidates_per_observer` (`[1, 64]`), `los_cache_slots_per_entity` (`[1, 64]`) |
| `HearingSense.hpp` | `HearingSenseConfig` | `"AI/Senses/HearingSense"` | `AI/Senses/hearing_sense_config.json` | — (all 14 keys required, incl. 3 x 5-band arrays) |
| `SmellSense.hpp` | `SmellSenseConfig` | `"AI/Senses/SmellSense"` | `AI/Senses/smell_sense_config.json` | — (all 14 keys required) |
| `TouchSense.hpp` | `TouchSenseConfig` | `"AI/Senses/TouchSense"` | `AI/Senses/touch_sense_config.json` | — (all 14 keys required) |
| `TasteSense.hpp` | `TasteSenseConfig` | `"AI/Senses/TasteSense"` | `AI/Senses/taste_sense_config.json` | `aversion_ring_capacity` (`[1, 256]`) |
| `SensoryCortex.hpp` | `SensoryCortexConfig` | `"AI/Senses/SensoryCortex"` | `AI/Senses/sensory_cortex_config.json` | `max_fused_beliefs_per_entity` (`[1, 64]`), `max_obs_per_entity_per_tick` (`[1, 256]`) |

```cpp
// Minimal ECS + EventBus registration helper for projects enabling all 5 senses + SensoryCortex:
void registerAllComposableSenseSystems( engine::ecs::Registry& ecs, engine::events::EventBus& bus ) {
    ecs.registerComponent<SightSenseComponent>();
    ecs.registerComponent<HearingSenseComponent>();
    ecs.registerComponent<SmellSenseComponent>();
    ecs.registerComponent<TouchSenseComponent>();
    ecs.registerComponent<TasteSenseComponent>();
    ecs.registerComponent<SensoryCortexComponent>();
    bus.registerEvent<SensoryStimulusEvent>( engine::events::OverflowPolicy::DropOldestCounted );
    bus.registerEvent<CortexFusedCueEvent>( engine::events::OverflowPolicy::DropOldestCounted );
}
```

---

## 11. M5 Max 18-Core Benchmarks, Memory Charts & UE 5.9 Comparison

All figures below come directly from `OrraMetal/tests/ComposableSensesTest.cpp` (Suites 1–9), verified with compile-time `static_assert` size proofs, global `operator new` instrumentation (`0` steady-state heap allocations in both `1T` and `18T`), and full-state FNV-1a bitwise digests across all 6 components + `EventBus`.

### 11.1 Memory Reduction Factor vs. UE 5.9 (`163.8x` Tripwire to `27.9x` Full Apex Predator)

```mermaid
xychart-beta
    title "Memory Reduction vs UE 5.9 16 KiB Perception Actor (Higher is Better, Gate >= 20x)"
    x-axis ["Acoustic Tripwire (100 B)", "Foraging Rodent (376 B)", "Blind Hunter (448 B)", "Human Guard (448 B)", "All 5 Senses + Cortex (588 B)"]
    y-axis "Smaller Than UE 5.9 (x)" 0 --> 175
    bar [163.8, 43.6, 36.6, 36.6, 27.9]
```

### 11.2 Exact Per-Archetype Component Footprint Breakdown (Bytes / Entity)

```mermaid
xychart-beta
    title "Opt-In Per-Entity Sensory Footprint (Bytes, 0 B Paid for Unattached Senses)"
    x-axis ["Acoustic Tripwire", "Seismic Sensor", "Foraging Rodent", "Blind Hunter", "Human Guard", "All 5 + Cortex"]
    y-axis "Bytes per Entity" 0 --> 620
    bar [100, 100, 376, 448, 448, 588]
```

### 11.3 Complete 9-Suite Verification Matrix (`tests/ComposableSensesTest.cpp`)

| Suite | Physical Phenomena & Invariants Verified | Steady-State Allocs | Determinism & Negative Controls |
|---|---|---:|---|
| **1. Mirrored Configs (7/7)** | Strict loading of all 7 `Config/AI/Senses/*_config.json` files | Setup only | Rejects unknown key, `schema_version != 1`, non-power-of-two `default_ring_capacity` |
| **2. Pure Opt-In Composition** | Standalone `100 B` tripwire + mixed 4-archetype world (`lastEvaluatedCount` & `registry.capacity<T>() == 0`) | **0** | Proves 0 B and 0 CPU cycles for every unattached sense + Cortex; verifies `QuerySensoryStatusMsg` |
| **3. SightSense Physics** | `310 deg` bird vs `190 deg` guard; 25 s rod dark-adapt + flash glare bleach; motion-contrast camo pop-out; fog vs Thermal; backlit silhouette; `losBudget=2` | **0** | `176 deg` bird blind-spot negative control; wall LOS zero-wallhack negative control |
| **4. HearingSense Physics** | Storm rain + thunder masking footsteps; `45 kHz` ultrasonic rodent in storm; binaural ITD/ILD cone widening (`> 2.5x`) on portal diffraction | **0** | Human guard cannot hear `45 kHz`; portal localizes to doorway entry (no wallhack) |
| **5. SmellSense Physics** | `48 B` wind-advected `Blood` plume + upwind chemotaxis (`align > 0.80`); `> 5x` rain washout; `> 1.45x` humidity persistence; smoke cross-desensitization | **0** | Sealed wall blocks plume completely; smoke saturation masks faint blood until clear air |
| **6. TouchSense Physics** | `BackOfNeck` brush (`conf >= 0.90`); `MaterialTraits` seismic `StockWhin > StockOak > StockClay=0`; pitch-black blade air-wake; radiant fire heat + cold rain drain | **0** | Wet clay damps seismic footstep to `0.00`; solid wall blocks radiant fire flux |
| **7. TasteSense Physics** | 1-trial Garcia conditioned aversion to poisoned bait (`sig 42`); disguised sweet bait warning; 8-slot ring wrap; blood freshness (`15 s > 0.93` vs `900 s < 0.15`) | **0** | Unrelated safe signature (`77`) stays palatable (`> 0.5`) |
| **8. SensoryCortex Emergence** | Hearing rustle -> Sight focus bias spots camouflaged prowler; `Smoke + RadiantHeat => FireNearby` in `0 lux`; `Flash + Thunder => SensoryOverload` + decay; EventBus + HTN sync | **0** | Uncued guard misses borderline target; overload clears Sight focus; recovery restores normal state |
| **9. 18-Core Benchmark & Scorecard** | `512` & `2,048` heterogeneous 4-archetype entities (64 targets, 512 puffs, 32 footsteps/seismic, 8 blade wakes) across 40 ticks | **0** (`1T` & `18T` + HTN) | **100% bitwise `1T == 18T`** FNV-1a digest across all 6 components + `EventBus`; `27.9x`–`163.8x` < UE 5.9 |

---

## 12. Troubleshooting, Edge Cases & Verified Header-vs-Config Audit (All 7 Headers)

### 12.1 Operational Troubleshooting Guide

| Symptom | Root Cause | Verified Fix |
|---|---|---|
| **Cortex entity misses incoming observations in large (> 2,048 entity) ECS registries** | `SensoryCortexSystem::reserve()` sizes `entityToWorkSlot_` and `extraBeliefEntities_` to `maxEntities * 4u` (`2,048` default). Entities with `e.index >= maxEntities * 4u` are silently skipped during observation scatter. | Raise `max_entities` in `sensory_cortex_config.json` (or reserve/create AI entities in low ECS indices before static props). Same indexing rule applies to `SightSenseSystem::losCacheEntityCount_` (`maxObservers * 2u`) and `GustatorySystem::extraAversionEntities_` (`maxTasters * 4u`). |
| **Lifted `max_fused_beliefs_per_entity > 4` or `aversion_ring_capacity > 8` missing in `htn::WorldState`** | `SensoryCortexSystem::syncToHtnWorldState()` is `static` and iterates only inline `cx.beliefs[0..3]` and `taste->aversionRing[0..7]`—it has no pointer to the system instance's sideband `extraBeliefsByEntity_` / `extraAversions_`. | Read lifted slots via `cortex.findEntityBeliefBySource(ecs, obs, src)` / `cortex.activeEntityBeliefCount(ecs, obs)` and `taste.queryEntityAversion01(ecs, ent, sigId)` (or keep `<= 4` / `<= 8` when relying strictly on static HTN sync). |
| **Squad roles vanish after `SensoryCortexSystem::syncToHtnWorldState(ecs, ws)`** | `CortexHtnRelations` defaults (`20..24`) collide directly with `SquadHtnRelations` defaults (`20..23`). | Pass disjoint relation IDs: `CortexHtnRelations{60u, 61u, 62u, 63u, 64u}`. |
| **`GustatorySystem::reinforceMalaiseAversion()` does not update sideband slots (`aversion_ring_capacity > 8`)** | `reinforceMalaiseAversion()` is `static` and delegates directly to `TasteSenseComponent::learnAversion()`, which only writes to the 8 inline slots. | Submit a `ChemoContactEvent` or manage delayed malaise for `> 8` signatures within the inline 8-slot working set. |
| **Hearing / Touch cues don't narrow a guard's vision cone** | Either `SightSenseComponent` is not attached, `SensoryCortexComponent` is overloaded (`overloadLevel01 >= 0.40`), or `cortex.tick()` was called *after* `sight.tick()` without stepping a subsequent visual tick. | Attach both `SightSenseComponent` and `SensoryCortexComponent`, ensure `!cx.isOverloaded()`, and drain/tick `hearing`/`touch` -> `cortex` before `sight.tick()`. |
| **Smoke puff ignores `initialVelMps` passed to `OlfactoryPlumeField::emitPuff()`** | On the very first `stepPlumes()` call, `vel` is set directly to `localWind * advScale` (+ `smokeBuoyancyMps` for airborne smoke), overwriting `p.velMps` immediately. | Drive plume drift via `SensoryEnvironment::windVelocityMps` or a custom `WindFieldCallback` rather than relying on `initialVelMps` persistence. |
| **`SightSenseSystem::addTarget()` or `SomatosensorySystem::addThermalSource()` allocates during gameplay** | Both methods push into `std::vector` and grow dynamically if count exceeds reserved `maxTargets` / `maxThermalSources`. | Pre-size `max_targets` / `max_thermal_sources` in config above peak encounter count and reuse slots via `updateTarget()` / `clearThermalSources()`. |

### 12.2 Verified Header-vs-Config Audit Discrepancies (All 7 Senses Files)

Every single config key across all 7 JSON files under `OrraMetal/Engine/Config/AI/Senses/` was cross-checked verbatim against its header:

1. **`SensoryCommon.hpp` vs. `sensory_common_config.json`:** All 5 parameters (`max_observations_per_tick`, `default_ring_capacity`, `min_observation_confidence`, `max_uncertainty_radius_m`, `parallel_min_entities`) match defaults 1-to-1 and enforce power-of-two `default_ring_capacity`, but `SensoryStimulusEvent::kRingCapacity` is compile-time `512u` and each individual sense system owns its own dedicated config struct (`SensoryCommonConfig` serves as shared orchestration/stream-sizing config).
2. **`SightSense.hpp` (lines 841, 865–877) vs. `sight_sense_config.json`:** All 17 parameters (including optional lifted `max_candidates_per_observer` and `los_cache_slots_per_entity`) match 1-to-1. Note that `losCacheEntityCount_` is fixed to `maxObservers * 2u` (high sparse entity indices skip cache safely), and `addTarget()` dynamically resizes target SoA vectors if callers exceed `max_targets`.
3. **`HearingSense.hpp` vs. `hearing_sense_config.json`:** Exact 1-to-1 parity across all 14 parameters including all three 5-element arrays (`rain_band_noise_db`, `wind_band_noise_db`, `air_absorption_db_per_m`).
4. **`SmellSense.hpp` (line 631 & line 662) vs. `smell_sense_config.json`:** Exact 1-to-1 parity across all 14 parameters. Note that `stepPlumes()` hard-codes parallel fan-out at `nPuffs >= 1024u` (independent of `parallel_min_smellers = 32`, which governs smeller evaluation), and `stepPlumes()` overwrites `p.velMps` with local wind (+ smoke buoyancy) on each step.
5. **`TouchSense.hpp` (line 871) vs. `touch_sense_config.json`:** Exact 1-to-1 parity across all 14 parameters. Note that `addThermalSource()` reserves `max_thermal_sources` (`128`) without hard-clamping pushes, whereas `submitCutaneous`/`submitSeismic`/`submitAirWake`/`submitPain` strictly return `false` at cap.
6. **`TasteSense.hpp` (lines 564, 598–603) vs. `taste_sense_config.json`:** Exact 1-to-1 parity across all 8 parameters (including optional lifted `aversion_ring_capacity`). Note `extraAversionEntities_ = maxTasters * 4u` and `static reinforceMalaiseAversion()` writes only to the 8 inline `aversionRing` slots.
7. **`SensoryCortex.hpp` (lines 282–288, 833, 837, 984, 1020–1067) vs. `sensory_cortex_config.json`:** Exact 1-to-1 parity across all 19 parameters (including optional lifted `max_fused_beliefs_per_entity` and `max_obs_per_entity_per_tick`). Note four subtle operational details: (a) `CortexHtnRelations` defaults (`20..24`) collide with `SquadHtnRelations` (`20..23`); (b) `entityToWorkSlot_` & `extraBeliefEntities_` cap at `maxEntities * 4u`; (c) `tick()` requires both `workCount_ >= parallelMinEntities` AND `stagedCount_ >= 64u` before parallel fan-out; and (d) `static syncToHtnWorldState()` reads only inline `cx.beliefs[0..3]` and `taste->aversionRing[0..7]`.
