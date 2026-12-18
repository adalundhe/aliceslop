# Living-World A-Life, Pacing Director, Systemic Affordances & Headless AI Arena

> **Module Mirror:** `OrraMetal/Engine/AI/{SocialMemory,PacingAndResponse,EnvironmentalAffordances,AiArenaHarness}.hpp`  
> **Mirrored Configs:** `OrraMetal/Engine/Config/AI/{social_memory,pacing_and_response,environmental_affordances,ai_arena_harness}_config.json`  
> **Verification Suite:** `OrraMetal/tests/LivingWorldAiTest.cpp`  
> **Related Manuals:** [HTN Planner & Core Tactics](HtnPlannerAndCoreTactics.md) · [Frontier Influence, Utility, MCTS & Tiny Neural AI](FrontierInfluenceUtilityMctsAndNeural.md) · [Composable 5-Sense AI & Sensory Cortex](Senses/ComposableFiveSensesAndCortex.md)

OrraMetal's Living-World AI layer scales city-wide population persistence, non-telepathic witness gossip, non-cheating encounter pacing, specificity-scored contextual barks, systemic material/destruction/weather tactics, and automated 18-core CI encounter verification under a single engineering contract: **strict opt-in composition (`0 B` and `0` cycles when unattached), zero steady-state heap allocations, `24–37×` lower memory than UE 5.9, and exact bitwise `1T == 18T` determinism on Apple Silicon M5 Max**.

---

## 1. Architectural Philosophy & Strict Opt-In Composition

Every subsystem in this layer compiles standalone using trivially copyable value types, strict mirrored JSON configuration (`schema_version: 1`, validated via `ConfigReader::finishStrict()`), typed lock-free `engine::events::EventBus` events, pure `engine::fx::Effect` emitters, and optional Decima-style ECS component traits. None of the four headers include `Perception.hpp`, `SquadDirector.hpp`, `CrowdSteering.hpp`, or each other.

### 1.1 Opt-In ECS Component Traits & Byte Budget

Non-participating entities (static architecture, props, foliage, projectiles, or minimalist enemies) attach none of these traits and incur **0 bytes** and **0 CPU cycles** across all four systems.

| Subsystem | Opt-In ECS Component | ECS Trait Tag(s) | Exact Size | Trivially Copyable | Forced Header Coupling |
|---|---|---|---:|---|---|
| **Social Memory & A-Life LOD** | `SocialMemoryComponent` | `SocialMemoryTrait`, `LivingWorldLodTrait` | `16 B` | Yes | None (`EventBus` + optional `htn::WorldState`) |
| **Contextual Barks** | `DynamicResponseComponent` | `DynamicResponseTrait` | `16 B` | Yes | None (`EventBus` + optional `htn::WorldState`) |
| **Pacing Telemetry** | `PacingParticipantComponent` | `PacingParticipantTrait` | `12 B` | Yes | None (`EventBus`) |
| **Systemic World Source** | `AffordanceSourceComponent` | `SystemicAffordanceTrait` | `12 B` | Yes | `MaterialTraits.hpp`, `DestructionSystem.hpp` |
| **Systemic Agent Reasoner** | `AffordanceReasonerComponent` | `AffordanceReasonerTrait` | `16 B` | Yes | `MaterialTraits.hpp`, `DestructionSystem.hpp` |
| **Headless Arena Actor** | `ArenaParticipantComponent` | `ArenaParticipantTrait` | `12 B` | Yes | None (standalone core runtime only) |

### 1.2 Executive Memory & M5 Max 18-Core Performance Summary

| Subsystem | Core Unit Footprint | Aggregate Reference Budget | UE 5.9 Equivalent | Memory Advantage | Verified M5 Max 18-Core Performance |
|---|---:|---:|---:|---:|---|
| **Off-Screen A-Life NPC** | **32 B** (`12 B` SoA XYZ + `20 B` summary) | `312.5 KiB` for 10,000 NPCs | `~1,024 B` (MassEntity + StateTree) | **32.0x smaller** | `0.090 ms/tick` (10,000 NPCs, 4-wide NEON + 18C) |
| **Active Detailed NPC (T0/T1)** | **512 B** (`32 B` base + `480 B` pooled ring/rumors) | **`465.7 KiB` total** (10,000 NPCs + 256 active) | `~12,288 B` (AAIController + BB + BT + Memory) | **24.0x smaller** | `0` allocs on Tier-3 <-> Tier-0 promote/demote |
| **Contextual Response Rule** | **40 B** rule header + **12 B** criterion | `76 B` avg (3 criteria), `~184 KiB` (2,048 rules) | `~2,048 B` (TagQuery dialogue entry) | **26.9x smaller** | `O(log C)` + 64-bit Bloom early-exit, `0` allocs |
| **Systemic Affordance** | **68 B** (`48 B` record + `12 B` XYZ + `8 B` hash) | `~140 KiB` for 2,048 affordances | `~2,560 B` (SmartObject + GE + NavMod) | **37.6x smaller** | NEON `<= 64` / `O(1)` hash `> 64`, 18C `1T == 18T` |
| **Headless Arena Harness** | **64 B** `ArenaEncounterOutcome` | `~68 KiB` for 1,024 encounter outcomes | N/A (Unreal PIE / Gauntlet headless) | **> 1,000x faster** | **`77.83M ticks/s`** (`> 1,000x` real-time), `1T == 18T` |

### 1.3 Subsystem Composition & Opt-In Decision Tree

```mermaid
flowchart TD
    Start["Entity or System Need"] --> Q1{"Persistent city citizen or witness?"}
    Q1 -->|Yes| SM["Attach SocialMemoryComponent (16 B)"]
    Q1 -->|No| Q2{"Speaks contextual combat or world barks?"}
    SM --> SMCheck{"Near player (< 85 m)?"}
    SMCheck -->|Yes| Pool["Lease Pooled 480 B ActiveNpcSocialDetail (512 B total)"]
    SMCheck -->|No| Distill["Keep 32 B Off-Screen Summary (Tier 2 or Tier 3)"]
    Pool --> Q2
    Distill --> Q2

    Q2 -->|Yes| DR["Attach DynamicResponseComponent (16 B)"]
    Q2 -->|No| Q3{"Contributes to or reacts to combat tempo?"}
    DR --> Q3

    Q3 -->|Yes| PP["Attach PacingParticipantComponent (12 B) + Feed PacingDirector"]
    Q3 -->|No| Q4{"Uses terrain, wet conductivity, fire, rubble, beams, or shelter?"}
    PP --> Q4

    Q4 -->|"World object or zone"| AS["Attach AffordanceSourceComponent (12 B)"]
    Q4 -->|"Tactical AI agent"| AR["Attach AffordanceReasonerComponent (16 B)"]
    Q4 -->|Neither| Q5{"Running headless balance or CI regression suite?"}
    AS --> Q5
    AR --> Q5

    Q5 -->|Yes| AH["Run AiArenaHarness (18C, 6 Defect Detectors, Optional ArenaParticipantComponent 12 B)"]
    Q5 -->|No| Done["Zero Overhead on Unused Subsystems (0 B, 0 Cycles)"]
    AH --> Done
```

### 1.4 Cross-System EventBus, Material, Destruction & HTN Dataflow

```mermaid
flowchart LR
    subgraph WorldSources["World Physics, Materials & Weather"]
        MT["MaterialTraits (LocalMaterialProfile)"]
        DS["DestructionSystem (StructureBreachedEvent, DebrisDetachedEvent)"]
        WE["WeatherTransitionEvent (Rain, Wind, TimeOfDay)"]
    end

    subgraph LivingWorld["Living-World AI Subsystems (Standalone)"]
        AFF["EnvironmentalAffordanceRegistry (68 B/rec, 18C Batch)"]
        SMW["SocialMemoryWorld (10K NPCs, 32 B/512 B, 4-Tier LOD)"]
        PD["PacingDirector (5-Phase Tempo FSM)"]
        CRDB["ContextualResponseDatabase (40 B/rule, O(log C) Bloom)"]
    end

    subgraph Consumers["Loose Downstream Consumers"]
        BUS["Typed Lock-Free EventBus + fx::Effect"]
        HTN["htn::WorldState (Rel 30..33 Social, Rel 40..43 Affordance)"]
        AUDIO["Audio / Bark / Gaze & Hand-Signal Rig"]
        ARENA["AiArenaHarness (18C Headless CI Gate)"]
    end

    MT --> AFF
    DS --> BUS
    WE --> BUS
    BUS --> AFF
    AFF -->|"exportEvaluationToHtnWorldState (Rel 40..43)"| HTN
    AFF -->|"AffordanceTriggeredEvent, AffordanceStateChangedEvent"| BUS
    SMW -->|"syncToHtnWorldState (Rel 30..33)"| HTN
    SMW -->|"RumorSpreadEvent, MoraleStateChangedEvent, LodTierChangedEvent"| BUS
    PD -->|"PacingPhaseChangedEvent, PacingDirectiveEvent"| BUS
    HTN -->|"populateFromHtnWorldState"| CRDB
    CRDB -->|"ContextualResponseEvent (Line + NonVerbalSignal + GazePointKind)"| BUS
    BUS --> AUDIO
    ARENA -->|"ArenaDefectDetectedEvent, ArenaBatchCompletedEvent"| BUS
```

---

## 2. 10,000-NPC 4-Tier A-Life LOD & Social Memory (`Engine/AI/SocialMemory.hpp`)

**Header:** `#include "Engine/AI/SocialMemory.hpp"`  
**Namespace:** `engine::ai`  
**Config:** `OrraMetal/Engine/Config/AI/social_memory_config.json`  
**Core Constants:** `kEpisodicRingCapacity = 16`, `kMaxRumorsPerCarrier = 4`, `kNoDetailSlot = 0xFFFF`, `kInvalidInhabitantSlot = UINT32_MAX`, `kSocialHashBuckets = 1024`, `kSocialHashMask = 1023`.

`SocialMemoryWorld` implements a S.T.A.L.K.E.R. A-Life / Decima Living-World simulation engine that keeps **10,000 persistent inhabitants** alive across a `1 km x 1 km` (or larger) city in **465.7 KiB total RAM** while ticking all 10,000 inhabitants in **`0.090 ms`** across 18 Apple Silicon M5 Max cores with zero heap allocations.

### 2.1 Split Compact Storage & Exact Byte-Offset Maps

Rather than giving every citizen an active memory ring, `SocialMemoryWorld` splits storage into:
1. **Always-resident 32 B/inhabitant arrays** (`posX_`, `posY_`, `posZ_` 16-byte-aligned SoA floats = `12 B` + `summaries_` `InhabitantSummary` = `20 B`), rounded up to a multiple of 4 (`capacity_ = (maxInhabitants + 3u) & ~3u`) so 4-wide ARM64 NEON distance loops never read past buffer bounds.
2. **Pre-allocated pool of `maxActiveDetailedNpcs` (`256` default) `ActiveNpcSocialDetail` slots (`480 B` each)** managed by an $O(1)$ LIFO `freeDetailStack_`. Only `Tier0_FullCombat` and `Tier1_TacticalNav` NPCs lease a slot (`32 B + 480 B = 512 B` total).
3. **Optional zero-overhead lifted sideband storage** (`extraEpisodic_`, `totalEventCursor_`, `totalEventCount_`, `extraRumors_`, `totalRumorCount_`, `packetScratch_`) allocated **only** when `max_episodic_events_per_npc > 16` (up to `256`) or `max_rumors_per_carrier > 4` (up to `64`).

#### Exact Byte Layout: 32-Byte Off-Screen Inhabitant (`12 B` SoA XYZ + `20 B` `InhabitantSummary`)

```text
SoA Position Streams (16-byte aligned, 12 bytes/NPC -> 4 NPCs per 48 B SIMD triplet):
  posX_[i] : float (4 B)   |   posY_[i] : float (4 B)   |   posZ_[i] : float (4 B)

InhabitantSummary (sizeof == 20 B, alignof == 4 B, trivially copyable):
Offset  Size  Field               Encoding / Semantics
------  ----  ------------------  -----------------------------------------------------------
0x00     4 B  inhabitantId        Unique uint32_t actor identifier (auto-assigned if 0)
0x04     2 B  factionId           uint16_t faction ID (rumors propagate ONLY within equal ID)
0x06     2 B  detailPoolIdx       uint16_t index into detailPool_ (0xFFFF == kNoDetailSlot)
0x08     2 B  knownRumorMask      uint16_t bitmask: bit (1 << uint8_t(RumorTopic)) for 1..15
0x0A     1 B  moraleQ8            uint8_t Q0.8 [0..255] -> [0.0..1.0], default 204 (~0.80)
0x0B     1 B  fearQ8              uint8_t Q0.8 [0..255] -> [0.0..1.0], default 0
0x0C     1 B  braveryQ8           uint8_t Q0.8 [0..255] -> [0.0..1.0], default 140 (~0.55)
0x0D     1 B  griefQ8             uint8_t Q0.8 [0..255] -> [0.0..1.0], default 0
0x0E     1 B  factionTrustQ7      int8_t  Q0.7 [-127..127] -> [-1.0..+1.0], default 0
0x0F     1 B  packedState         [7:Active | 6:WitnessCarrier | 5:Alive | 4..2:MoraleState | 1..0:SimLodTier]
0x10     1 B  witnessConfQ8       uint8_t Q0.8 confidence of distilled primaryRumor
0x11     1 B  primaryRumor        RumorTopic enum (0..15) retained across Tier-0/1 -> Tier-2/3 demotion
0x12     1 B  responseFlags       rumor_response::* bitmask (Torches | Reinforce | FearHesit | Vigilance)
0x13     1 B  profileAndSchedule  [7..5: SchedulePhase (0..7) | 4..0: profileIdx (0..31)]
------  ----
Total:  20 B  (+ 12 B SoA XYZ = 32 B exact per off-screen inhabitant; 4 NPCs per 128 B cache line!)
```

#### Exact Byte Layout: `EpisodicEvent` (`24 B`), `RumorPacket` (`16 B`), and `ActiveNpcSocialDetail` (`480 B`)

```text
EpisodicEvent (sizeof == 24 B, 16 slots -> EpisodicMemoryRing == 384 B exact):
Offset  Size  Field           Encoding / Semantics
------  ----  --------------  -------------------------------------------------------------
0x00     4 B  actorId         Instigator entity/inhabitant ID (e.g. player ID or speaker)
0x04     4 B  targetId        Affected entity ID (e.g. fallen ally or rescued NPC)
0x08     6 B  posDm[3]        int16_t[3] decimeters (+-3,276.7 m at 0.1 m resolution)
0x0E     2 B  timestampDs     uint16_t deciseconds (fmod(simTimeSec, 6553.0f) * 10)
0x10     2 B  intensityQ16    uint16_t Q0.16 [0..65535] -> [0.0..1.0]
0x12     2 B  confidenceQ16   uint16_t Q0.16 [0..65535] -> [0.0..1.0] (65535 for firsthand)
0x14     1 B  kind            EpisodicEventKind (0..11)
0x15     1 B  rumorTopic      RumorTopic (0..15)
0x16     1 B  hopCount        uint8_t hops from firsthand witness (0 == firsthand)
0x17     1 B  flags           [bit0:Valid | bit1:Propagatable | bit2:PlayerCaused]

RumorPacket (sizeof == 16 B, 4 inline slots -> 64 B exact):
Offset  Size  Field           Encoding / Semantics
------  ----  --------------  -------------------------------------------------------------
0x00     4 B  sourceActorId   Original instigator/actor ID
0x04     6 B  originPosDm[3]  int16_t[3] decimeters of witnessed incident
0x0A     2 B  confidenceQ16   uint16_t Q0.16 confidence (decays by hop & time)
0x0C     1 B  topic           RumorTopic (0..15)
0x0D     1 B  hopCount        uint8_t hop counter (< rumorMaxHops to keep relaying)
0x0E     1 B  urgencyQ8       uint8_t Q0.8 urgency (intensity * 255, or 180 when hydrated)
0x0F     1 B  flags           [bit0:Valid | bit1:EscapingWitness | bit2:NeedsReinforce | bit3:NeedsTorches]

ActiveNpcSocialDetail (sizeof == 480 B -> + 32 B base == 512 B total = 4 cache lines):
Offset  Size   Field
------  -----  ----------------------------------------------------------------------------
0x000   384 B  ring                  EpisodicMemoryRing (16 x 24 B inline ring slots)
0x180    64 B  rumors                std::array<RumorPacket, 4> inline carrier slots
0x1C0     4 B  ownerSlot             uint32_t slot index into SocialMemoryWorld
0x1C4     4 B  rallyHoldTimerSec     float accumulated hold time in MoraleState::Rallying
0x1C8     4 B  lastRumorEmitTimeSec  float timestamp (-100.0f init; reserved for emit pacing)
0x1CC    12 B  witnessedThreatPosRaw float[3] full-precision last witnessed threat XYZ (m)
0x1D8     2 B  rumorEmittedMask      uint16_t mask (reserved for caller emit tracking)
0x1DA     1 B  ringCursor            uint8_t write cursor modulo 16
0x1DB     1 B  ringCount             uint8_t populated inline ring count [0..16]
0x1DC     1 B  rumorCount            uint8_t populated inline rumor count [0..4]
0x1DD     1 B  responseFlags         uint8_t mirrored rumor_response::* flags
0x1DE     2 B  activeFlag            uint16_t (1 == leased, 0 == free)
------  -----
Total:  480 B
```

#### Exact Total RAM Breakdown for 10,000 Inhabitants + 256 Active Detailed NPCs (Default Config)

`SocialMemoryWorld::memoryFootprintBytes()` computes the exact live footprint of every resident container:

| Buffer / Member | Element Size | Count (Default Config) | Bytes | KiB |
|---|---:|---:|---:|---:|
| `posX_`, `posY_`, `posZ_` (SoA XYZ) | `12 B` | `10,000` | `120,000 B` | `117.2 KiB` |
| `summaries_` (`InhabitantSummary`) | `20 B` | `10,000` | `200,000 B` | `195.3 KiB` |
| `detailPool_` (`ActiveNpcSocialDetail`) | `480 B` | `256` | `122,880 B` | `120.0 KiB` |
| `desiredTiers_` | `1 B` | `10,000` | `10,000 B` | `9.8 KiB` |
| `activeTierList_` + `hashNext_` (`activeListCap = 2,048`) | `4 B + 4 B` | `2,048` | `16,384 B` | `16.0 KiB` |
| `carrierList_` (`min(2048, max(512, 256*2)) = 512`) | `4 B` | `512` | `2,048 B` | `2.0 KiB` |
| `profiles_` (`SocialPersonalityProfile`, reserved `32`) | `48 B` | `32` | `1,536 B` | `1.5 KiB` |
| `freeDetailStack_` | `2 B` | `256` | `512 B` | `0.5 KiB` |
| `sizeof(SocialMemoryWorld)` (includes `hashHead_[1024]`) | `~4,600 B` | `1` | `~4,600 B` | `~4.5 KiB` |
| **Total Default 10,000-NPC A-Life World** | — | **10,000 + 256 active** | **`~477,960 B` (`~465.7 KiB`)** | **`0.455 MiB` (< 1 MiB)** |

> **Lifted Sideband Overhead:** Raising `max_episodic_events_per_npc` from `16` to `E` (`17..256`) adds `maxActiveDetailedNpcs * ((E - 16) * 24 + 4)` bytes. Raising `max_rumors_per_carrier` from `4` to `R` (`5..64`) adds `maxActiveDetailedNpcs * ((R - 4) * 16 + 2) + R * 16` bytes. At default `16` and `4`, all sideband vectors remain **0 bytes**.

### 2.2 4-Tier A-Life Simulation LOD & Hysteresis State Machine

Every `SocialMemoryWorld::tick()` executes three deterministic phases:
1. **Phase 1 (Parallel 18-Core + 4-Wide ARM64 NEON):** `allCoreTeam().parallelForRangesDynamic(count_, 128u, ...)` runs `classifyLodRange()` followed by `tickStatisticalDynamicsRange()`. On AArch64, `classifyLodRange()` computes `dSq` for 4 inhabitants at a time using `vld1q_f32` + `vsubq_f32` + `vmlaq_f32` and tests `vcgtq_f32(dSq, vR2OutSq)`. Whenever `vminvq_u32(farMask) == 0xFFFFFFFFu` (all 4 NPCs strictly outside `tier2RadiusM + lodHysteresisM = 206 m`), it writes `Tier3_StatisticalWorld` directly and skips scalar classification—culling > 80% of a 10,000-citizen city in a few nanoseconds.
2. **Phase 2 (Deterministic Sequential Commit):** Applies tier promotions/demotions in canonical index order (`0..count_-1`), leasing/hydrating or distilling/releasing `ActiveNpcSocialDetail` slots with zero heap allocations, advances morale hysteresis transitions, emits `LodTierChangedEvent` and `MoraleStateChangedEvent`, and builds the transient `1,024`-bucket spatial hash over living Tier-0/1/2 NPCs plus `carrierList_`.
3. **Phase 3 (Physical Witness & Rumor Propagation):** Iterates `carrierList_` in deterministic order and propagates valid `RumorPacket`s strictly within `rumorShareRadiusM` (`12.0 m`) to same-faction neighbors.

```mermaid
stateDiagram-v2
    [*] --> Tier3_StatisticalWorld : "Spawn off-screen (32 B, 0.1 Hz)"

    state Tier3_StatisticalWorld {
        [*] --> T3Body
        T3Body : "32 B summary only / 0.1 Hz cadence (stride 600 at 60 Hz)"
    }
    state Tier2_AbstractSchedule {
        [*] --> T2Body
        T2Body : "32 B summary + spatial hash / 1.0 Hz cadence (stride 60)"
    }
    state Tier1_TacticalNav {
        [*] --> T1Body
        T1Body : "512 B total (480 B detail pool) / 10 Hz cadence (stride 6)"
    }
    state Tier0_FullCombat {
        [*] --> T0Body
        T0Body : "512 B total (480 B detail pool) / 30 Hz cadence (stride 2)"
    }

    Tier3_StatisticalWorld --> Tier2_AbstractSchedule : "dist <= 200 m (tier2_radius_m)"
    Tier2_AbstractSchedule --> Tier3_StatisticalWorld : "dist > 206 m (tier2 + 6 m hysteresis)"

    Tier2_AbstractSchedule --> Tier1_TacticalNav : "dist <= 85 m (Acquire Pool + Hydrate)"
    Tier1_TacticalNav --> Tier2_AbstractSchedule : "dist > 91 m (Distill + Release Pool)"

    Tier1_TacticalNav --> Tier0_FullCombat : "dist <= 35 m (tier0_radius_m)"
    Tier0_FullCombat --> Tier1_TacticalNav : "dist > 41 m (tier0 + 6 m hysteresis)"

    Tier3_StatisticalWorld --> Tier0_FullCombat : "dist <= 35 m (Instant Promote + Hydrate)"
    Tier0_FullCombat --> Tier3_StatisticalWorld : "dist > 206 m (Instant Distill + Release)"
```

#### Seamless Promotion Hydration & Demotion Distillation
- **Promotion (`Tier2/3 -> Tier0/1`):** `acquireDetailSlot(i)` pops an index from `freeDetailStack_` in $O(1)$ (`kNoDetailSlot` if all 256 pool slots are busy—gracefully degrades without crashing or allocating). `hydrateDetailFromSummary()` reconstructs `det.responseFlags`, seeds `det.rumors[0]` and `det.ring.slots[0]` (`EpisodicEventKind::RumorHeard`) from `sum.primaryRumor` and `sum.witnessConfQ8`, preserving off-screen witness knowledge seamlessly.
- **Demotion (`Tier0/1 -> Tier2/3`):** `distillDetailToSummary()` merges `det.responseFlags` into `sum.responseFlags`, scans all valid carried rumors (`0..maxRumorCap_`), ORs every topic into `sum.knownRumorMask`, retains the highest-confidence `primaryRumor` and `witnessConfQ8`, preserves `kFlagWitnessCarrier`, and returns the `480 B` pool slot to `freeDetailStack_`.

### 2.3 Physical Witness & Rumor Propagation (Zero Telepathy)

Unlike games that broadcast player actions instantaneously to every enemy in a level, `SocialMemoryWorld` enforces **strict physical causality**:
1. Only an NPC that directly experiences an event (`recordEpisodicEvent`) acquires a firsthand `RumorPacket` (`hopCount = 0`, `confidence = max(0.65, intensity01)` in detail slot, `max(0.5, intensity01)` in summary).
2. During Phase 3, each carrier in `carrierList_` queries cells `[scx - cellRad .. scx + cellRad] x [scy - cellRad .. scy + cellRad]` (`cellRad = max(1, ceil(rumorShareRadiusM / spatialCellSizeM))`) in the transient `1,024`-bucket hash.
3. A neighbor `dstSlot` receives a rumor **if and only if**:
   - `dstSlot != srcSlot` and `dstSum.factionId == srcSum.factionId` (rival factions never share gossip),
   - 3D squared distance `<= rumorShareRadiusM^2` (`12.0 m` default),
   - `srcPkt.hopCount < cfg_.rumorMaxHops` (`4` default),
   - `decayedConf = srcPkt.confidence01() * cfg_.rumorHopConfidenceDecay` (`0.78`) `>= cfg_.rumorMinConfidence` (`0.15`),
   - Receiver does not already know this topic at equal or higher confidence (`!(known && dstSum.witnessConf01() >= decayedConf - 0.02f)`).
4. If the relayed topic sets `rumor_response::kFearHesitation`, the receiver suffers fear/morale contagion immediately: `fear += decayedConf * dstProf.rumorFearScale * dstProf.fearSensitivity`, `morale -= decayedConf * 0.12 * (1.2 - 0.5 * bravery)`.
5. If `dstSum` holds a detail slot, it receives both the relayed `RumorPacket` (`hopCount + 1`) via `upsertRumorPacket()` (replaces same-topic if stronger, or evicts weakest confidence slot if full) and an `EpisodicEventKind::RumorHeard` entry in its episodic ring, then emits `RumorSpreadEvent` on `EventBus`.

```mermaid
sequenceDiagram
    participant Player as "Player Action"
    participant Witness as "Witness Guard (Faction 1, Slot 0)"
    participant World as "SocialMemoryWorld"
    participant NearGuard as "Near Guard (Faction 1, 8 m)"
    participant Rival as "Rival Agent (Faction 2, 4 m)"
    participant FarGuard as "Distant Guard (Faction 1, 48 m)"
    participant Bus as "EventBus & HTN WorldState"

    Player->>Witness: "Stealth ambush observed"
    Witness->>World: "recordEpisodicEvent(WitnessedStealth, escapingWitness=true)"
    Note over Witness: "hopCount=0, conf=0.92, flags=kDeployTorches|kHeightenVigilance"

    World->>World: "tick() Phase 1 (NEON LOD) + Phase 2 (Transient Spatial Hash)"
    World->>NearGuard: "Phase 3: dist=8 m <= 12 m, Faction 1 == 1 -> Relay (hop=1, conf=0.72)"
    NearGuard->>Bus: "RumorSpreadEvent + kDeployTorches + kHeightenVigilance"
    World--xRival: "REJECTED: Faction 2 != Faction 1 (Zero cross-faction leak)"
    World--xFarGuard: "REJECTED: dist=48 m > 12 m (Zero telepathy)"

    Witness->>World: "setPosition(42, 0, 0) (Witness physically flees to FarGuard)"
    World->>FarGuard: "Next tick() Phase 3: dist=6 m <= 12 m -> Relay (hop=1, conf=0.72)"
    FarGuard->>Bus: "RumorSpreadEvent + syncToHtnWorldState(Rel 30..33)"
```

#### Complete `EpisodicEventKind` Psychological Impact & Default Topic Table

| `EpisodicEventKind` | Enum | Morale Delta (`m`) | Fear Delta (`f`) | Grief Delta (`g`) | Trust Delta (`tr`) | Auto-Default `RumorTopic` (if `None`) |
|---|---:|---|---|---|---|---|
| `None` | `0` | `0` | `0` | `0` | `0` | `None` |
| `WoundTaken` | `1` | `-woundMoraleShock * i * (1.25 - 0.5*brv)` | `+0.25 * i * fearSens` | `0` | `-0.15 * i` (if `playerCaused`) | `None` |
| `AllyRescued` | `2` | `+rescueMoraleBoost * i` | `-0.20 * i` | `0` | `+0.25 * i` | `None` |
| `WitnessedStealth` | `3` | `0` | `+0.14 * i * fearSens` | `0` | `0` | `PlayerUsesStealth` |
| `WitnessedAmbush` | `4` | `-0.18 * i` | `+0.26 * i * fearSens` | `0` | `0` | `AlleyAmbush` |
| `WitnessedBreach` | `5` | `-0.20 * i` | `+0.28 * i * fearSens` | `0` | `0` | `WallBreached` |
| `AllyFallen` | `6` | `-allyFallenMoraleShock * i * (1.20 - 0.45*brv)` | `+0.30 * i * fearSens` | `+allyFallenGriefGain * i * griefSens` | `0` | `AllyFallen` |
| `PlayerSpared` | `7` | `0` | `-0.15 * i` | `0` | `+0.35 * i` | `PlayerMerciful` |
| `PlayerExecuted` | `8` | `-0.18 * i` | `+0.30 * i` | `0` | `-0.40 * i` | `PlayerLethal` |
| `LeaderRally` | `9` | `+leaderRallyBoost * i * (0.65 + 0.35*loyalty)` | `-0.30 * i` | `0` | `0` | `None` |
| `RumorHeard` | `10` | Handled by Phase 3 contagion | Handled by Phase 3 | `0` | `0` | Preserves relayed topic |
| `ReinforcementCalled` | `11` | `0` | `0` | `0` | `0` | `None` |

#### Complete `RumorTopic` -> `rumor_response::*` Behavioral Trigger Mapping

| `RumorTopic` (Enum) | Bit (`rumorTopicBit`) | Behavioral Response Flags (`responseFlagsForTopic`) | Tactical Meaning |
|---|---:|---|---|
| `PlayerUsesStealth` (`1`), `LightExtinguished` (`10`) | `1<<1`, `1<<10` | `kDeployTorches \| kHeightenVigilance` | Guards ignite/raise torches and widen scan sweeps |
| `AlleyAmbush` (`2`), `WallBreached` (`3`), `GuardReinforceRequested` (`9`) | `1<<2`, `1<<3`, `1<<9` | `kCallReinforcements \| kHeightenVigilance` | Squad summons nearby patrols and hardens perimeter |
| `AllyFallen` (`4`), `PlayerLethal` (`5`) | `1<<4`, `1<<5` | `kCallReinforcements \| kFearHesitation` | Triggers fear/morale contagion on listeners + backup call |
| `FireHazard` (`7`), `ShockThreat` (`8`), `HighGroundThreat` (`11`), `BossEngaged` (`12`) | `1<<7,8,11,12` | `kHeightenVigilance` | Heightened tactical awareness without fear penalty |
| `RetreatOrdered` (`13`) | `1<<13` | `kFearHesitation` | Spreads withdrawal hesitation across faction |
| `PlayerMerciful` (`6`), `RallyCalled` (`14`), `Custom` (`15`), `None` (`0`) | `1<<6,14,15`, `0` | `kNone` | Recorded in `knownRumorMask` / episodic ring for custom HTN rules |

### 2.4 Morale, Fear, Grief & Trust Hysteresis FSM

Natural cadence decay runs in `tickStatisticalDynamicsRange()`:
- `fear = max(0, fear - baseFearDecayPerSec * effDt)`
- `grief = max(0, grief - baseGriefDecayPerSec * effDt)`
- `targetMorale = clamp(0.50 + 0.45 * bravery - 0.35 * grief, 0.15, 0.95)`
- If `morale < targetMorale`: `morale = min(targetMorale, morale + baseMoraleRecoveryPerSec * prof.moraleRecoveryScale * effDt)`

Bravery shifts the effective break threshold (`effRoutThresh = clamp(routMoraleThreshold * (1.35 - 0.70 * bravery), 0.05, 0.70)`), while `effRallyThresh = max(effRoutThresh + 0.12, rallyMoraleThreshold)` enforces a strict deadband hysteresis gap (`>= 0.12` morale) plus a `rallyHoldSec` (`1.5 s`) stability hold to eliminate rout/rally oscillation.

```mermaid
stateDiagram-v2
    [*] --> Steady

    Steady --> Resolved : "morale >= 0.88 AND fear <= 0.10"
    Resolved --> Steady : "morale < 0.88 OR fear > 0.10"

    Steady --> Shaken : "morale <= shaken_morale_threshold (0.52)"
    Resolved --> Shaken : "morale <= shaken_morale_threshold (0.52)"
    Shaken --> Steady : "morale > 0.52 AND morale < 0.88"
    Shaken --> Resolved : "morale >= 0.88 AND fear <= 0.10"

    Steady --> Routing : "morale <= effRoutThresh OR fear >= fear_rout_threshold (0.85)"
    Shaken --> Routing : "morale <= effRoutThresh OR fear >= fear_rout_threshold (0.85)"
    Resolved --> Routing : "morale <= effRoutThresh OR fear >= fear_rout_threshold (0.85)"

    Routing --> Rallying : "morale >= effRallyThresh AND fear < (fear_rout_threshold - 0.15)"
    Rallying --> Routing : "morale <= effRoutThresh OR fear >= fear_rout_threshold (resets timer)"
    Rallying --> Steady : "rallyHoldTimerSec >= rally_hold_sec (1.5 s)"
```

### 2.5 `SocialMemoryWorld` API & HTN Bridge Reference

| Method / Symbol | Signature | Allocates? | Notes |
|---|---|---:|---|
| Constructor | `explicit SocialMemoryWorld(const SocialMemoryConfig& cfg = {})` | Startup only | Pre-allocates all pools, scratch, and optional lifted sideband arrays |
| `registerEvents` | `static void registerEvents(EventBus& bus)` | Startup only | Registers `RumorSpreadEvent`, `MoraleStateChangedEvent`, `LodTierChangedEvent` |
| `registerPersonalityProfile` | `uint8_t registerPersonalityProfile(const SocialPersonalityProfile& prof)` | No (reserved 32) | Deduplicates via `memcmp`; returns `0` if 32-profile table is full |
| `addInhabitant` | `uint32_t addInhabitant(const InhabitantDesc& desc, SimLodTier initialTier = Tier3, float simTimeSec = 0.f) noexcept` | **0** | Acquires & hydrates detail slot immediately if `initialTier` is Tier 0 or 1 |
| `attachToEntity` | `bool attachToEntity(Registry& world, Entity entity, const InhabitantDesc& desc, SimLodTier initialTier = Tier3, float simTimeSec = 0.f)` | ECS attach | Registers inhabitant and attaches 16 B `SocialMemoryComponent` |
| `syncComponent` | `void syncComponent(SocialMemoryComponent& comp) const noexcept` | **0** | Mirrors `currentTier`, `moraleState`, `responseFlags`, `knownRumorMask` |
| `setPosition` / `position` | `void setPosition(uint32_t slotIdx, V3 posM) noexcept` / `V3 position(uint32_t slotIdx) const noexcept` | **0** | Updates/reads SoA `posX_/posY_/posZ_` streams |
| `recordEpisodicEvent` | `void recordEpisodicEvent(uint32_t slotIdx, EpisodicEventKind kind, uint32_t actorId, uint32_t targetId, V3 eventPosM, float intensity01, float simTimeSec, RumorTopic topic = None, bool escapingWitness = false, bool playerCaused = true, EventBus* bus = nullptr, SimTimeNs simTimeNs = 0, DomainId sourceDomain = kGlobalDomain) noexcept` | **0** | Updates psychology, morale FSM, episodic ring, and carrier `RumorPacket` |
| `tick` | `SocialTickSummary tick(float dtSec, float simTimeSec, V3 focalPosM, EventBus* bus = nullptr, SimTimeNs simTimeNs = 0, DomainId sourceDomain = kGlobalDomain, uint32_t maxThreads = 0) noexcept` | **0** | 3-phase 18-core NEON LOD + pool swap + physical rumor relay (`1T == 18T`) |
| `syncToHtnWorldState` | `void syncToHtnWorldState(htn::WorldState& ws, const SocialHtnRelations& rels = {}) const noexcept` | **0** | Syncs active Tier-0/1 NPCs (`moraleState=30`, `knownRumor=31`, `rumorResponse=32`, `simLodTier=33`) |
| `emitRumorEffect` | `static auto emitRumorEffect(RumorSpreadEvent ev, Entity target = {})` | **0** | Pure `fx::Effect` wrapper via `engine::events::emit<RumorSpreadEvent>` |
| Lifted-Cap Accessors | `episodicEventCount(slot)`, `episodicEventAt(slot, idx)`, `carrierRumorCount(slot)`, `carrierRumorAt(slot, idx)` | **0** | Transparently spans both inline arrays and lifted `extraEpisodic_`/`extraRumors_` |
| Queries & Telemetry | `inhabitantCount()`, `activeDetailedCount()`, `summary(slot)`, `detailOf(slot)`, `knowsRumor(slot, topic)`, `hasResponseFlag(slot, flag)`, `memoryFootprintBytes()` | **0** | Static helpers: `bytesPerOffscreenInhabitant()` (`32`), `bytesPerEpisodicRing()` (`384`), `bytesPerActiveNpcTotal()` (`512`) |

> **HTN Relation ID Collision Warning:** `SocialHtnRelations` defaults to `{30u, 31u, 32u, 33u}`, which overlaps `UtilityHtnRelations` defaults (`{30u, 31u, 32u}` in `UtilityAdaptiveAI.hpp`). Whenever both systems write into the same `htn::WorldState`, assign non-overlapping IDs—for example `SocialHtnRelations{50u, 51u, 52u, 53u}`!

### 2.6 Mirrored Configuration Reference (`Engine/Config/AI/social_memory_config.json`)

All 28 keys are validated by `SocialMemoryConfig::fromConfig()` (`schema_version: 1`, `finishStrict()`). Cross-field validation enforces `tier0_radius_m < tier1_radius_m < tier2_radius_m` and `rout_morale_threshold < rally_morale_threshold`.

| JSON Key | C++ Field | Default | Valid Range | Required / Optional | Runtime Behavior |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Required | Fails with `SchemaVersionMismatch` if `!= 1` |
| `max_inhabitants` | `maxInhabitants` | `10000` | `[16, 1048576]` | Required | Capacity of SoA XYZ & `InhabitantSummary` arrays (padded to mult of 4) |
| `max_active_detailed_npcs` | `maxActiveDetailedNpcs` | `256` | `[8, 65534]` | Required | Size of `detailPool_` (`480 B` each); `0xFFFF` reserved as `kNoDetailSlot` |
| `tier0_radius_m` | `tier0RadiusM` | `35.0` | `[2.0, 500.0]` | Required | Entry radius for `Tier0_FullCombat` |
| `tier1_radius_m` | `tier1RadiusM` | `85.0` | `[5.0, 1000.0]` | Required | Entry radius for `Tier1_TacticalNav` (must exceed `tier0_radius_m`) |
| `tier2_radius_m` | `tier2RadiusM` | `200.0` | `[10.0, 5000.0]` | Required | Entry radius for `Tier2_AbstractSchedule` (must exceed `tier1_radius_m`) |
| `lod_hysteresis_m` | `lodHysteresisM` | `6.0` | `[0.5, 100.0]` | Required | Outward exit margin added to each tier radius to prevent boundary thrashing |
| `tier0_update_hz` | `tier0UpdateHz` | `30.0` | `[1.0, 120.0]` | Required | Statistical dynamics cadence for Tier 0 (`stride = round(60 / hz)`) |
| `tier1_update_hz` | `tier1UpdateHz` | `10.0` | `[0.5, 60.0]` | Required | Statistical dynamics cadence for Tier 1 |
| `tier2_update_hz` | `tier2UpdateHz` | `1.0` | `[0.1, 30.0]` | Required | Statistical dynamics cadence for Tier 2 |
| `tier3_update_hz` | `tier3UpdateHz` | `0.1` | `[0.01, 10.0]` | Required | Statistical dynamics cadence for Tier 3 |
| `rumor_share_radius_m` | `rumorShareRadiusM` | `12.0` | `[0.5, 100.0]` | Required | Maximum 3D physical distance for same-faction witness rumor relay |
| `rumor_hop_confidence_decay` | `rumorHopConfidenceDecay` | `0.78` | `[0.10, 0.99]` | Required | Multiplicative confidence attenuation per rumor relay hop |
| `rumor_confidence_decay_per_sec` | `rumorConfidenceDecayPerSec` | `0.008` | `[0.0, 1.0]` | Required | Linear per-second decay of rumor freshness in summaries & detail slots |
| `rumor_min_confidence` | `rumorMinConfidence` | `0.15` | `[0.01, 0.95]` | Required | Expiration and relay cutoff threshold for rumor confidence |
| `rumor_max_hops` | `rumorMaxHops` | `4` | `[1, 128]` | Required | Maximum hop count before rumor stops propagating further |
| `rout_morale_threshold` | `routMoraleThreshold` | `0.25` | `[0.01, 0.80]` | Required | Base morale break point (scaled by `1.35 - 0.70 * bravery`) |
| `rally_morale_threshold` | `rallyMoraleThreshold` | `0.48` | `[0.05, 0.95]` | Required | Minimum morale required to transition `Routing -> Rallying` (`> rout`) |
| `fear_rout_threshold` | `fearRoutThreshold` | `0.85` | `[0.20, 1.0]` | Required | Immediate fear rout trigger; rallying requires `fear < threshold - 0.15` |
| `shaken_morale_threshold` | `shakenMoraleThreshold` | `0.52` | `[0.10, 0.95]` | Required | Threshold below which `Steady`/`Resolved` enters `Shaken` |
| `rally_hold_sec` | `rallyHoldSec` | `1.5` | `[0.0, 30.0]` | Required | Continuous seconds in `Rallying` before returning to `Steady` |
| `base_morale_recovery_per_sec` | `baseMoraleRecoveryPerSec` | `0.04` | `[0.0, 2.0]` | Required | Base recovery rate toward bravery-grief equilibrium |
| `base_fear_decay_per_sec` | `baseFearDecayPerSec` | `0.06` | `[0.0, 2.0]` | Required | Base linear fear decay rate per second |
| `base_grief_decay_per_sec` | `baseGriefDecayPerSec` | `0.015` | `[0.0, 2.0]` | Required | Base linear grief decay rate per second |
| `spatial_cell_size_m` | `spatialCellSizeM` | `16.0` | `[2.0, 256.0]` | Required | Cell edge length of transient Phase-3 spatial hash |
| `parallel_min_inhabitants` | `parallelMinInhabitants` | `256` | `[16, 65536]` | Required | Population threshold above which Phase 1 fans out to `allCoreTeam()` |
| `max_episodic_events_per_npc` | `maxEpisodicEventsPerNpc` | `16` | `[4, 256]` | Optional | Lifted per-NPC episodic ring depth (`> 16` allocates `extraEpisodic_`) |
| `max_rumors_per_carrier` | `maxRumorsPerCarrier` | `4` | `[1, 64]` | Optional | Lifted per-carrier rumor slot count (`> 4` allocates `extraRumors_`) |

---

## 3. Pacing Director & $O(\log C)$ Contextual Response Database (`Engine/AI/PacingAndResponse.hpp`)

**Header:** `#include "Engine/AI/PacingAndResponse.hpp"`  
**Namespace:** `engine::ai`  
**Config:** `OrraMetal/Engine/Config/AI/pacing_and_response_config.json`  
**Core Constants:** `kMaxQueryFacts = 32`, `kWildcardConcept = 0`, `kAnySpeakerRole = 0xFFFF`, `kInvalidRuleId = 0`.

This header provides two loosely coupled narrative/tempo engines:
1. **`PacingDirector`:** An Alien: Isolation / Left 4 Dead-inspired non-cheating emotional intensity integrator that cycles encounters cleanly through **`Calm -> BuildUp -> Peak -> SustainPeak -> Relax -> Calm`** without secretly nerfing player damage or rubber-banding enemy stats.
2. **`ContextualResponseDatabase`:** A Valve / Elan Ruskin Dynamic Response Rules engine packed into **40-byte `ResponseRule` headers** + **12-byte `ResponseCriterion` clauses** with $O(\log C)$ binary-searched concept partitions, 64-bit Bloom rejection, descending-specificity early exit, priority speech interruption, and synchronized non-verbal hand signals & gaze targets.

### 3.1 `PacingDirector`: Telemetry Integration & 5-Phase FSM

#### Target Intensity Formula (`computeTargetIntensity`)
Given a `PacingTelemetrySample`, `PacingDirector` computes six clamped normalized stress components plus a threat/combat presence term:
- `exertion = clamp(max(playerExertion01, playerFatigue01), 0, 1)`
- `hpStress = clamp(1.0 - playerHealth01, 0, 1)`
- `posture = clamp(playerPostureStress01, 0, 1)`
- `nearMiss = clamp(nearMissRatePerSec * 0.50, 0, 1)`
- `killTempo = clamp(killRatePerSec * 0.65, 0, 1)`
- `envTension = clamp(0.55 * stormIntensity01 + 0.45 * darkness01, 0, 1)`
- `threatBonus = clamp(activeThreatCount * 0.12, 0, 0.36) + (inCombat ? 0.15 : 0.0)`

$$I_{\text{target}} = \operatorname{clamp}_{[0,1]}\!\Big(w_{\text{ex}}\,\text{exertion} + w_{\text{hp}}\,\text{hpStress} + w_{\text{pos}}\,\text{posture} + w_{\text{nm}}\,\text{nearMiss} + w_{\text{kill}}\,\text{killTempo} + w_{\text{env}}\,\text{envTension} + \text{threatBonus}\Big)$$

Asymmetric exponential smoothing tracks spikes rapidly while letting tension linger naturally:
- **Rising (`target > intensity01_`):** $\alpha = 1 - e^{-r_{\text{rise}} \cdot \Delta t}$ (`intensityRiseRate = 1.40/s`, ~0.50 s half-life).
- **Falling (`target <= intensity01_`):** $\alpha = 1 - e^{-r_{\text{decay}} \cdot s_{\text{phase}} \cdot \Delta t}$ (`intensityDecayRate = 0.28/s`, where $s_{\text{phase}} = 1.45$ during `Relax` and $1.0$ otherwise).

```mermaid
stateDiagram-v2
    [*] --> Calm

    Calm --> BuildUp : "intensity >= 0.22 (buildup_enter_threshold) OR inCombat"

    BuildUp --> Peak : "intensity >= 0.72 (peak_enter_threshold)"
    BuildUp --> Calm : "intensity < 0.154 (0.70 * buildup) AND !inCombat AND phaseTimer >= 2.0 s"

    Peak --> SustainPeak : "peakAccum >= 1.2 s AND intensity >= 0.648 (0.90 * peak)"
    Peak --> Relax : "intensity < 0.468 (0.65 * peak) AND !inCombat"

    SustainPeak --> Relax : "phaseTimer >= 10.0 s (max) OR (phaseTimer >= 3.0 s AND (fatigue >= 0.85 OR hp <= 0.25 OR intensity < 0.432))"

    Relax --> Calm : "phaseTimer >= 5.0 s (relax_min) AND (intensity <= 0.26 OR phaseTimer >= 16.0 s)"
```

#### Non-Cheating `PacingDirective` Output Matrix

`PacingDirector::tick()` emits a `PacingDirective` (and optional `PacingDirectiveEvent` + `PacingPhaseChangedEvent` on `EventBus`) every tick. Downstream patrol, squad, and audio systems consume these cues to sculpt pacing organically—never mutating hitboxes, armor, or damage rolls:

| `PacingPhase` | `patrolProximityBias` | `reinforcementCooldownMult` | `ambientMenaceCue01` | `allowFlankEscalation` | `allowAmbientMenaceBark` |
|---|---:|---:|---:|---|---|
| `Calm` (`0`) | `0.00` | `1.25x` | `0.15 * intensity` | `false` | `false` |
| `BuildUp` (`1`) | `+0.35` (`buildupPatrolProximityBias`) | `1.00x` | `clamp(0.35 + 0.55 * I, 0, 1)` | `true` | `true` |
| `Peak` (`2`) | `+0.15` | `0.90x` (`peakReinforcementCooldownMult`) | `clamp(0.70 + 0.30 * I, 0, 1)` | `true` | `true` |
| `SustainPeak` (`3`) | `+0.05` | `1.15x` | `0.90` | `true` | `false` (keep audio clean!) |
| `Relax` (`4`) | `-0.45` (`relaxPatrolProximityBias`) | `2.25x` (`relaxReinforcementCooldownMult`) | `0.10` | `false` | `false` |

### 3.2 `ContextualResponseDatabase`: Compact Byte Layouts & Query Pipeline

#### Exact Byte Layouts: `ResponseRule` (`40 B`), `ResponseCriterion` (`12 B`), `ResponseFact` (`8 B`), `SpeakerTrack` (`20 B`)

```text
ResponseRule (sizeof == 40 B, alignof == 8 B, 3.2 rules per 128 B cache line):
Offset  Size  Field                Encoding / Semantics
------  ----  -------------------  -----------------------------------------------------------
0x00     8 B  requiredKeyBloom     uint64_t OR of factKeyBloomBit(crit.factKey) for O(1) reject
0x08     4 B  ruleId               uint32_t unique rule ID (auto-assigned if 0)
0x0C     4 B  lineId               uint32_t dialogue / bark line asset ID
0x10     4 B  firstCriterion       uint32_t starting index inside criteriaPool_
0x14     2 B  conceptKey           uint16_t partition key (0 == kWildcardConcept)
0x16     2 B  criterionCount       uint16_t clause count (specificity = count*100 + bonus)
0x18     2 B  specificityBonus     int16_t authored specificity bias (-32768..+32767)
0x1A     2 B  cooldownDs           uint16_t per-rule cooldown in deciseconds (0.1 s step)
0x1C     2 B  groupCooldownDs      uint16_t post-line speaker/group cooldown in deciseconds
0x1E     2 B  durationDs           uint16_t speech duration in deciseconds
0x20     2 B  weightQ8             uint16_t tie-break weight in Q8.8 (256 == 1.0x)
0x22     2 B  requiredSpeakerRole  uint16_t speaker role filter (0xFFFF == kAnySpeakerRole)
0x24     1 B  priority             uint8_t interrupt hierarchy priority (higher interrupts lower)
0x25     1 B  nonVerbal            NonVerbalSignal (0..11) synchronized hand/body gesture
0x26     1 B  gazeKind             GazePointKind (0..5) synchronized head/eye target type
0x27     1 B  flags                [0:OncePerEncounter | 1:CanInterrupt | 2:Interruptible | 3:WorldCooldown]

ResponseCriterion (sizeof == 12 B):
  0x00 uint16_t factKey | 0x02 CriterionOp op (0..6) | 0x03 uint8_t pad | 0x04 int32_t minVal | 0x08 int32_t maxVal

ResponseFact (sizeof == 8 B):
  0x00 uint16_t key     | 0x02 uint16_t flags        | 0x04 int32_t value

ConceptIndexEntry (sizeof == 12 B):
  0x00 uint16_t conceptKey | 0x02 uint16_t pad | 0x04 uint32_t beginIdx | 0x08 uint32_t endIdx

SpeakerTrack (sizeof == 20 B):
  0x00 uint32_t speakerId | 0x04 uint32_t activeLineId | 0x08 float speechEndsAtSec
  0x0C float cooldownUntilSec | 0x10 uint8_t activePriority | 0x11 uint8_t activeInterruptible | 0x12 uint16_t pad
```

#### Zero-Allocation Specificity Query & Interruption Pipeline

```mermaid
flowchart LR
    Ctx["ResponseQueryContext (<= 32 inline + optional extraFacts up to 512)"] --> Sort["finalizeSort() (Insertion Sort only if out-of-order)"]
    Sort --> Slices["Binary Search ConceptIndexEntry: Exact conceptKey + kWildcardConcept (O(log C))"]
    Slices --> SpecGate{"Matched rule exists AND next rule.specificity < bestSpec?"}
    SpecGate -->|Yes| EarlyExit["Early Exit Partition Scan"]
    SpecGate -->|No| Bloom{"(ctx.keyBloom & rule.requiredKeyBloom) == rule.requiredKeyBloom?"}
    Bloom -->|No| NextRule["Reject in O(1) (Zero Criterion Reads)"]
    Bloom -->|Yes| MetaGates["Check Role, OnceFired Bitset, Rule Cooldown, World Cooldown"]
    MetaGates -->|Fail| NextRule
    MetaGates -->|Pass| SpeakerGate{"Speaker currently speaking (t < speechEndsAtSec)?"}
    SpeakerGate -->|Yes| IntGate{"canInterrupt AND activeInterruptible AND priority > activePriority?"}
    IntGate -->|No| NextRule
    IntGate -->|Yes| CritEval["Evaluate criterionCount Clauses via ctx.find() (Bloom + Binary Search)"]
    SpeakerGate -->|No| CoolGate{"t >= speaker.cooldownUntilSec OR canInterrupt?"}
    CoolGate -->|No| NextRule
    CoolGate -->|Yes| CritEval
    CritEval -->|All Pass| TieBreak["Deterministic Weighted Tie-Break: (mix32(ruleId, speakerId, salt) & 0xFFFF) * weightQ8"]
    CritEval -->|Fail| NextRule
    TieBreak --> NextRule
    EarlyExit --> Commit["Mark OnceFired, Cooldowns, SpeakerTrack + Publish ContextualResponseEvent"]
```

#### Standard `response_fact::*` Keys, `CriterionOp`, `NonVerbalSignal`, and `GazePointKind`

- **Standard Fact Keys (`namespace response_fact`):** `kConcept (1)`, `kSurfaceWet (2: 0/1)`, `kSurfaceKind (3: 1=stone, 2=stairs, 3=wood, 4=mud, 5=iron)`, `kLocationTag (4: 1=archway, 2=alley, 3=courtyard, 4=roof)`, `kSpeakerBleeding (5: 0/1)`, `kSpeakerHealthPct (6: 0..100)`, `kWeatherRainPct (7: 0..100)`, `kDarknessPct (8: 0..100)`, `kPacingPhase (9)`, `kAlertState (10)`, `kMoraleState (11)`, `kRumorTopic (12)`, `kTargetDistCm (13)`, `kNearMissRecent (14: 0/1)`, `kPlayerExertionPct (15: 0..100)`, `kAlliesNearby (16)`, `kHazardNearby (17)`, `kCustomBase (100+)`.
- **`CriterionOp` Factory Helpers on `ResponseCriterion`:** `eq(k, v)`, `neq(k, v)`, `ge(k, v)`, `le(k, v)`, `range(k, lo, hi)` (inclusive `[minVal, maxVal]`), `maskAny(k, bits)` (`(v & bits) != 0`), `maskAll(k, bits)` (`(v & bits) == bits`).
- **`NonVerbalSignal` (`uint8_t`, 12 values):** `None (0)`, `PointThreat (1)`, `HandHalt (2)`, `HandAdvance (3)`, `HandFlankLeft (4)`, `HandFlankRight (5)`, `HandRegroup (6)`, `GazeCheckFlank (7)`, `GazeOverhead (8)`, `TouchWound (9)`, `ShieldBrace (10)`, `RaiseTorch (11)`.
- **`GazePointKind` (`uint8_t`, 6 values):** `None (0)`, `Threat (1)`, `Location (2)`, `Ally (3)`, `Overhead (4)`, `GroundHazard (5)`.

### 3.3 `PacingDirector` & `ContextualResponseDatabase` API Reference

| Class | Method | Signature | Allocates? | Notes |
|---|---|---|---:|---|
| `PacingDirector` | `registerEvents` | `static void registerEvents(EventBus& bus)` | Startup | Registers `PacingPhaseChangedEvent` & `PacingDirectiveEvent` |
| `PacingDirector` | `tick` | `PacingDirective tick(float dtSec, const PacingTelemetrySample& sample, EventBus* bus = nullptr, SimTimeNs simTimeNs = 0, DomainId sourceDomain = kGlobalDomain) noexcept` | **0** | Clamps `dtSec` to `[0, 1]`, updates intensity & FSM, publishes events |
| `PacingDirector` | `reset` / Accessors | `reset()`, `phase()`, `intensity01()`, `phaseTimerSec()`, `currentDirective()`, `emitPacingDirectiveEffect(ev, target)` | **0** | Pure `fx::Effect` emitter available for loose pipelines |
| `ResponseQueryContext` | `configure` / `reserveFacts` | `void configure(const PacingAndResponseConfig& cfg)` / `void reserveFacts(uint16_t limit)` | Setup only | Required if inserting `> 32` facts (`max_query_facts` up to `512`) |
| `ResponseQueryContext` | `set` / `find` / `clear` | `bool set(uint16_t key, int32_t value, uint16_t flags = 0)`, `const ResponseFact* find(uint16_t key) const noexcept`, `clear()` | **0** (if reserved) | Deduplicates keys in place; maintains 64-bit `keyBloom` (`(key * 37) & 63`) |
| `ResponseQueryContext` | `populateFromHtnWorldState` | `void populateFromHtnWorldState(const htn::WorldState& ws, uint32_t subjectId, std::span<const std::pair<uint16_t, uint16_t>> relToFactKey) noexcept` | **0** | Reads arity-2 keyed tuples `(rel, subjectId -> val)` directly into facts |
| `ContextualResponseDatabase` | `addRule` | `uint32_t addRule(const ResponseRuleDesc& desc)` | Startup only | Returns `kInvalidRuleId` if `maxResponseRules` or `maxResponseCriteria` exceeded; sets `compiled_ = false` |
| `ContextualResponseDatabase` | `compile` | `void compile()` | Startup only | Sorts rules by `(conceptKey, specificity DESC, ruleId)`, builds `conceptIndex_`, resets timers & once-bits |
| `ContextualResponseDatabase` | `resetEncounter` | `void resetEncounter() noexcept` | **0** | Clears `onceFiredBits_`, rule cooldowns, `speakers_`, and `globalBarkCooldownUntilSec_` |
| `ContextualResponseDatabase` | `query` | `ResponseSelection query(uint16_t conceptKey, ResponseQueryContext& ctx, uint32_t speakerId, float simTimeSec, uint16_t speakerRole = kAnySpeakerRole, V3 gazeTargetPosM = {}, uint32_t deterministicSalt = 0, EventBus* bus = nullptr, SimTimeNs simTimeNs = 0, DomainId sourceDomain = kGlobalDomain) noexcept` | **0** | Returns `ResponseSelection` (`matched`, `ruleId`, `lineId`, `interruptedPrevious`, `interruptedLineId`, `nonVerbal`, `gazeKind`, `rulesScanned`) |
| `ContextualResponseDatabase` | Telemetry & `fx::Effect` | `ruleCount()`, `criterionCount()`, `conceptCount()`, `isCompiled()`, `bytesPerRuleHeader()` (`40`), `bytesPerCriterion()` (`12`), `bytesPerRuleAverage()`, `memoryFootprintBytes()`, `emitResponseEffect(ev, target)` | **0** | `bytesPerRuleAverage()` includes per-rule `float` cooldown storage |

### 3.4 Mirrored Configuration Reference (`Engine/Config/AI/pacing_and_response_config.json`)

Cross-field validation in `PacingAndResponseConfig::fromConfig()` enforces `buildup_enter_threshold < peak_enter_threshold`, `sustain_peak_min_sec <= sustain_peak_max_sec`, and `relax_min_sec <= relax_max_sec`.

| JSON Key | C++ Field | Default | Valid Range | Required / Optional | Runtime Behavior |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Required | Strict schema version guard |
| `intensity_rise_rate` | `intensityRiseRate` | `1.40` | `[0.05, 20.0]` | Required | Exponential attack rate ($s^{-1}$) when target > current intensity |
| `intensity_decay_rate` | `intensityDecayRate` | `0.28` | `[0.01, 10.0]` | Required | Base decay rate ($s^{-1}$); multiplied by `1.45` in `Relax` |
| `weight_exertion` | `weightExertion` | `0.22` | `[0.0, 2.0]` | Required | Weight on `max(playerExertion01, playerFatigue01)` |
| `weight_health_stress` | `weightHealthStress` | `0.24` | `[0.0, 2.0]` | Required | Weight on `1.0 - playerHealth01` |
| `weight_posture_stress` | `weightPostureStress` | `0.16` | `[0.0, 2.0]` | Required | Weight on `playerPostureStress01` |
| `weight_near_miss` | `weightNearMiss` | `0.20` | `[0.0, 2.0]` | Required | Weight on `clamp(nearMissRatePerSec * 0.50, 0, 1)` |
| `weight_kill_rate` | `weightKillRate` | `0.14` | `[0.0, 2.0]` | Required | Weight on `clamp(killRatePerSec * 0.65, 0, 1)` |
| `weight_environment_tension` | `weightEnvironmentTension` | `0.14` | `[0.0, 2.0]` | Required | Weight on `0.55 * storm + 0.45 * darkness` |
| `buildup_enter_threshold` | `buildupEnterThreshold` | `0.22` | `[0.05, 0.85]` | Required | Enters `BuildUp` from `Calm`; de-escalates below `0.70x` |
| `peak_enter_threshold` | `peakEnterThreshold` | `0.72` | `[0.20, 0.99]` | Required | Enters `Peak` from `BuildUp` (`> buildup_enter_threshold`) |
| `sustain_peak_enter_sec` | `sustainPeakEnterSec` | `1.2` | `[0.0, 30.0]` | Required | Seconds held near peak (`>= 0.90 * peak`) to enter `SustainPeak` |
| `sustain_peak_min_sec` | `sustainPeakMinSec` | `3.0` | `[0.1, 60.0]` | Required | Minimum dwell before fatigue/drop-off can exit `SustainPeak` |
| `sustain_peak_max_sec` | `sustainPeakMaxSec` | `10.0` | `[0.5, 120.0]` | Required | Hard upper cap forcing `SustainPeak -> Relax` breather |
| `sustain_exit_fatigue_threshold` | `sustainExitFatigueThreshold` | `0.85` | `[0.20, 1.0]` | Required | Fatigue level triggering early `SustainPeak -> Relax` (after min sec) |
| `relax_min_sec` | `relaxMinSec` | `5.0` | `[0.5, 120.0]` | Required | Guaranteed minimum breathing-room duration in `Relax` |
| `relax_max_sec` | `relaxMaxSec` | `16.0` | `[1.0, 300.0]` | Required | Maximum duration in `Relax` before returning to `Calm` |
| `relax_exit_threshold` | `relaxExitThreshold` | `0.26` | `[0.02, 0.80]` | Required | Intensity ceiling allowing `Relax -> Calm` once `relax_min_sec` met |
| `buildup_patrol_proximity_bias` | `buildupPatrolProximityBias` | `0.35` | `[-1.0, 1.0]` | Required | Non-cheating patrol routing tightening during `BuildUp` |
| `relax_patrol_proximity_bias` | `relaxPatrolProximityBias` | `-0.45` | `[-1.0, 1.0]` | Required | Patrol loosen/recede bias during `Relax` |
| `relax_reinforcement_cooldown_mult` | `relaxReinforcementCooldownMult` | `2.25` | `[1.0, 10.0]` | Required | Reinforcement cooldown multiplier during `Relax` |
| `peak_reinforcement_cooldown_mult` | `peakReinforcementCooldownMult` | `0.90` | `[0.5, 5.0]` | Required | Reinforcement cooldown multiplier during `Peak` |
| `max_response_rules` | `maxResponseRules` | `2048` | `[16, 1048576]` | Required | Pre-reserved `ResponseRule` capacity (`40 B` each) |
| `max_response_criteria` | `maxResponseCriteria` | `8192` | `[32, 4194304]` | Required | Pre-reserved `ResponseCriterion` pool capacity (`12 B` each) |
| `max_tracked_speakers` | `maxTrackedSpeakers` | `256` | `[8, 65536]` | Required | Fixed `speakers_` LRU-by-`speechEndsAtSec` table (`20 B` each) |
| `max_query_facts` | `maxQueryFacts` | `32` | `[4, 512]` | Optional | Lifted fact bag limit (apply via `ResponseQueryContext::configure(cfg)`) |
| `default_global_bark_cooldown_sec` | `defaultGlobalBarkCooldownSec` | `1.25` | `[0.0, 30.0]` | Required | Minimum world-wide bark spacing when `kFlagWorldCooldown` is set |

---

## 4. Systemic Material, Destruction & Weather Affordances (`Engine/AI/EnvironmentalAffordances.hpp`)

**Header:** `#include "Engine/AI/EnvironmentalAffordances.hpp"`  
**Namespace:** `engine::ai`  
**Config:** `OrraMetal/Engine/Config/AI/environmental_affordances_config.json`  
**Core Constants:** `kAffordanceHashBuckets = 1024`, `kAffordanceHashMask = 1023`, `kInvalidAffordanceIdx = UINT32_MAX`, `kAllAffordanceKindsMask = 0xFFFFFFFFu`.

`EnvironmentalAffordanceRegistry` implements immersive-sim / systemic AI reasoning directly on top of OrraMetal's live physical material traits (`LocalMaterialProfile`), structural destruction events (`StructureBreachedEvent`, `DebrisDetachedEvent`), and dynamic weather (`WeatherTransitionEvent`) at **68 bytes per affordance** (**37.6x smaller** than UE 5.9 SmartObject + GameplayEffect + NavModifier volume stacks).

### 4.1 Compact `68 B/Affordance` Layout & Dual-Path Spatial Query

Every registered affordance occupies **48 B** in `records_`, **12 B** in 16-byte-aligned SoA `posX_/posY_/posZ_` streams, and **8 B** in the intrusive open spatial hash (`slotNext_` `4 B` + `slotCellX_/slotCellY_` `4 B`).

```text
AffordanceRecord (sizeof == 48 B, alignof == 4 B, 2.67 records per 128 B cache line):
Offset  Size  Field              Encoding / Semantics
------  ----  -----------------  ---------------------------------------------------------------
0x00     4 B  affordanceId       Unique uint32_t ID (auto-assigned if 0; breaks utility ties)
0x04     4 B  sourceObjectId     Originating structureId, islandId, or world object ID
0x08    12 B  posRaw[3]          float[3] world-space center in meters
0x14     4 B  radiusM            float effective influence radius in meters (clamped >= 0.25 m)
0x18     6 B  dirQ15[3]          int16_t[3] unit direction vector quantized to Q0.15 (-32767..32767)
0x1E     2 B  intensityQ16       uint16_t Q0.16 live weather-modulated intensity [0..1]
0x20     2 B  massKgQ4           uint16_t Q12.4 mass in 1/16 kg steps (0..4,095.94 kg)
0x22     2 B  integrityQ16       uint16_t Q0.16 structural integrity [0..1] (beams)
0x24     2 B  frictionQ15        uint16_t Q1.15 surface friction coefficient (0..2.0)
0x26     2 B  materialStockId    uint16_t engine::materials stock ID (e.g. StockPine, StockTarBlock)
0x28     2 B  cooldownDs         uint16_t decisecond cooldown slot (reserved for caller pacing)
0x2A     2 B  baseIntensityQ16   uint16_t Q0.16 unmodulated baseline intensity (prevents weather drift)
0x2C     1 B  kind               AffordanceKind (0..9)
0x2D     1 B  flags              [bit0:Active | bit1:Consumed | bit2:WeatherDriven | bit3:Overhead]
0x2E     2 B  pad                Alignment padding
------  ----
Total:  48 B  (+ 12 B SoA XYZ + 4 B slotNext + 4 B slotCellXY = 68 B exact per affordance!)
```

#### Hybrid Dual-Path Query Execution (`findBestTacticalAffordance` & `evaluateBatchParallel`)
- **Small Registries (`records_.size() <= 64`):** Uses a **4-wide ARM64 NEON** linear sweep (`vld1q_f32` + `vmlaq_f32` + `vcleq_f32` + `vaddvq_u32` lane bitmask extraction via `std::countr_zero`) directly over `posX_/posY_/posZ_`, avoiding spatial hash indirection completely.
- **Large Registries (`records_.size() > 64`):** Queries the `1,024`-bucket 2D cell hash over `[minCx..maxCx] x [minCy..maxCy]` (`spatialCellSizeM = 12.0 m`) with exact `(slotCellX_, slotCellY_)` collision filtering and 3D squared distance check.
- **18-Core Deterministic Parallelism:** `evaluateBatchParallel(queries, outResults, maxThreads)` dispatches through `allCoreTeam().parallelForDeterministic` when `n >= cfg_.parallelMinQueries` (`16` default), producing bitwise identical `1T == 18T` outputs with **0 heap allocations**. Deterministic tie-breaking prefers lower `affordanceId` whenever two affordances score identical utility.

### 4.2 Live World Ingestion Pipelines

#### 1. MaterialTraits Derivation (`registerFromMaterialProfile`)
Reads `engine::materials::LocalMaterialProfile` directly:
- `effWet = clamp(mat.stateMetrics.x, 0, 1)`
- `iceFrac = clamp(mat.phaseMetrics.y, 0, 1)`
- `effFriction = clamp(mat.depositMetrics.z, 0.01, 2.0)`
- `metallic = clamp(mat.optical.metallic, 0, 1)`

From one surface probe, `registerFromMaterialProfile()` can register up to three live weather-driven affordances simultaneously:
1. **`ConductiveWetZone`** if `effWet >= cfg_.conductiveWetThreshold` (`0.35`): `intensity01 = clamp(effWet * (0.70 + 0.30 * metallic + 0.15 * mat.phaseMetrics.w), 0, 1)`.
2. **`FlammableSurface`** if `primaryStockId` is in `{StockPine, StockOak, StockWoodBlock, StockTarBlock, StockGrease}` AND `effWet <= cfg_.flammableMaxWetness` (`0.45`): `intensity01 = clamp(1.0 - effWet / max(0.1, flammableMaxWetness), 0.2, 1.0)`.
3. **`SlickSlope`** if `(effFriction <= cfg_.slickFrictionThreshold (0.38) || iceFrac >= 0.25)` AND `slopeAngleRad >= cfg_.slickMinSlopeRad` (`0.14 rad` ~ `8.0 deg`): `intensity01 = clamp(max(iceFrac, 1.0 - effFriction / slickFrictionThreshold), 0.2, 1.0)`.

#### 2. DestructionSystem Event Ingestion (`consumeDestructionEvents`)
Drains `DebrisDetachedEvent` and `StructureBreachedEvent` from `EventBus`:
- **`DebrisDetachedEvent`:** Any detached fragment with `massKg` inside `[minKickableMassKg (2.0), maxKickableMassKg (85.0)]` spawns a `KickableRubble` affordance (`posM = worldPosCm * 0.01`, `radiusM = max(0.6, max(halfExtX, halfExtY)*0.01 + 0.5)`, `intensity = 0.90`) and publishes `AffordanceStateChangedEvent`.
- **`StructureBreachedEvent`:** Computes `affectR = max(2.0, sqrt(max(0.25, openingAreaM2)) + 2.0)`. Matching by `sourceObjectId == ev.structureId` OR proximity `<= affectR`:
  - Existing `WeakenedSupportBeam`s lose `clamp(brokenBondCount * 0.12, 0.15, 0.85)` integrity (clamped `>= 0.08`) and publish `AffordanceStateChangedEvent`.
  - Existing `RainShelterOverhang`s lose `ev.shelterLossDelta` base intensity; if `< 0.10`, `kFlagActive` is cleared (roof breached!).
  - If no existing beam matched and `brokenBondCount > 0`, a new overhead `WeakenedSupportBeam` is spawned at `centerM + (0, 0, 2.5 m)` with `integrity01 = clamp(0.65 - brokenBondCount * 0.08, 0.15, 0.60)`.

#### 3. Non-Drifting Weather Modulation (`applyWeatherState`)
Because every record stores immutable `baseIntensityQ16` separately from live `intensityQ16`, calling `applyWeatherState()` every frame or weather transition **never drifts**:
- `ConductiveWetZone` (`weatherDriven`): `max(base, 0.30 + 0.70 * rain)`
- `FlammableSurface` (`weatherDriven`): `base * (1.0 - 0.85 * rain)` (heavy rain snuffs dry tinder utility)
- `HighWindCorridor`: `clamp(base * (0.35 + 0.65 * clamp(windSpeedMps / 22.0, 0, 1)), 0, 1)`
- `ShadowConcealment`: `clamp(base * (0.60 + 0.40 * (1.0 - ambientLight01)), 0, 1)`

### 4.3 Tactical Utility Formulas & Systemic Decision Tree

Let $p_d = d_{\text{agent}} \cdot \text{distanceDecayPerMeter}$ (`0.055/m`). Each active candidate matching `q.allowedKindMask` is evaluated as follows:

| `AffordanceKind` (Enum) | Guard Conditions | `AffordanceActionIntent` | Exact Utility Formula | `targetPosM` / Side Effect |
|---|---|---|---|---|
| `ConductiveWetZone` (`1`) | `threatUsesShock && dist <= R + 0.35 && inten >= 0.25` | `AvoidConductiveHazard` (`1`) | `shockAvoidancePriority (2.60) * sev` (`sev = clamp(inten * (1.15 - 0.35*d/max(0.5,R)), 0, 1)`) | Computes dry `safeAvoidancePosM` outside `R + hazardEscapeMarginM` (`1.5 m`); sets `localHazardPenalty01` |
| `ConductiveWetZone` (`1`) | `agentHasShock && hasThreat && threatDist <= R + 0.5 && !agentInside` | `ElectrifyWetThreat` (`7`) | `1.95 * inten - p_d` | `recPos` |
| `FlammableSurface` (`2`) | `threatUsesFire && dist <= R + 0.35 && inten >= 0.25` | `AvoidFireHazard` (`2`) | `fireAvoidancePriority (2.40) * inten` | Escapes outside `R + 1.5 m`; sets `localHazardPenalty01` |
| `FlammableSurface` (`2`) | `agentHasFire && hasThreat && threatDist <= R + 0.75 && !agentInside && inten >= 0.30` | `IgniteFlammableNearThreat` (`6`) | `1.85 * inten - p_d` | `recPos` |
| `KickableRubble` (`3`) | `hasThreat && dist <= 5.5 && threatDist <= 14.0 && mass in [2, 85]` | `KickRubbleAtThreat` (`4`) | `rubbleKickPriority (1.65) * (0.55 + 0.25*massFit + 0.20*rangeFit) - p_d` (`massFit` peaks at `22 kg`) | `recPos` |
| `WeakenedSupportBeam` (`4`) | `hasThreat && integrity <= 0.70 && threatHorizDist <= R + 1.25 && (!overhead \|\| recZ >= threatZ + 0.8)` | `CollapseBeamOntoThreat` (`5`) | `beamCollapsePriority (2.15) * (0.55 + 0.45*(1-integ)) * (0.65 + 0.35*alignBonus) - p_d` | `recPos` |
| `RainShelterOverhang` (`5`) | `(seekingShelter \|\| stormActive \|\| rain >= 0.45) && inten >= 0.25` | `ClaimRainShelter` (`8`) | `stormShelterPriority (1.85) * inten * max(rain, seekingShelter ? 0.85 : 0.50) - p_d` | `recPos` |
| `ShadowConcealment` (`6`) | `max(stealthDesire, seekingAmbush ? 0.85 : 0) >= 0.30 && inten >= 0.25` | `HideInShadowAmbush` (`9`) | `shadowAmbushPriority (1.55) * stealthDrive * inten * (0.65 + 0.35*(1-light)) - p_d` | `recPos` |
| `HighWindCorridor` (`7`) | `inten >= 0.35 && windSpeedMps >= 8.0` | `ExploitWindCorridor` (`10`) | `0.95 * inten - p_d` | `recPos` |
| `SlickSlope` (`8`) | `dist <= R && friction <= 0.38` | `AvoidSlickSlope` (`3`) | `1.25 * clamp(1 - mu/0.38, 0.2, 1.0)` | Escapes outside `R + 1.5 m`; sets `localHazardPenalty01` |
| `SlickSlope` (`8`) | `!agentInside && hasThreat && threatDist <= R + 1.5` | `PushThreatOntoSlickSlope` (`11`) | `1.20 * inten - p_d` | `recPos` |
| `LightSource` (`9`) | `seekingAmbush && inten >= 0.30` | `UseOrExtinguishLight` (`12`) | `1.05 * inten - p_d` | `recPos` |

```mermaid
flowchart TD
    In["World Inputs: MaterialTraits + DestructionSystem + WeatherTransitionEvent"] --> Derive{"Derive AffordanceKind (68 B/record)"}
    Derive -->|"Wet / Flammable / Icy Slope"| Mat["ConductiveWetZone / FlammableSurface / SlickSlope"]
    Derive -->|"Debris 2..85 kg / Breached Beam"| Dest["KickableRubble / WeakenedSupportBeam"]
    Derive -->|"Overhang / Dark / Wind / Torch"| Env["RainShelterOverhang / ShadowConcealment / HighWindCorridor / LightSource"]

    Mat --> Eval["findBestTacticalAffordance / evaluateBatchParallel (NEON <= 64 or O(1) Hash)"]
    Dest --> Eval
    Env --> Eval

    Eval --> SafeCheck{"Agent inside active Shock, Fire, or Slick hazard?"}
    SafeCheck -->|Yes| Def["Defensive Escape: AvoidConductive / AvoidFire / AvoidSlick + safeAvoidancePosM"]
    SafeCheck -->|No| OffCheck{"Threat near Weakened Beam, Rubble, Puddle, Fuel, or Slope?"}
    OffCheck -->|Yes| Off["Offensive Exploit: CollapseBeam (2.15) / Electrify (1.95) / Ignite (1.85) / KickRubble (1.65) / PushSlope (1.20)"]
    OffCheck -->|No| Util["Environmental Posture: ClaimRainShelter (1.85) / HideInShadowAmbush (1.55) / ExtinguishLight / WindCorridor"]

    Def --> HTN["exportEvaluationToHtnWorldState (Rel 40: bestAffordance, 41: affordanceAction, 42: hazardWarning, 43: worldAffordanceAt)"]
    Off --> HTN
    Util --> HTN
```

### 4.4 `EnvironmentalAffordanceRegistry` API & Mirrored Config Reference

| Method | Signature | Allocates? | Notes |
|---|---|---:|---|
| Constructor | `explicit EnvironmentalAffordanceRegistry(const EnvironmentalAffordancesConfig& cfg = {})` | Startup only | Pre-reserves all SoA/hash vectors to `cfg_.maxAffordances` |
| `registerEvents` | `static void registerEvents(EventBus& bus)` | Startup | Registers `AffordanceTriggeredEvent`, `AffordanceStateChangedEvent`, `StructureBreachedEvent`, `DebrisDetachedEvent`, `WeatherTransitionEvent` |
| `addAffordance` | `uint32_t addAffordance(const AffordanceDesc& desc)` | **0** (within cap) | Inserts record, populates SoA XYZ, hashes `(floor(x/cell), floor(y/cell))` |
| `attachAffordanceToEntity` | `bool attachAffordanceToEntity(Registry& world, Entity entity, const AffordanceDesc& desc)` | ECS attach | Adds affordance and attaches 12 B `AffordanceSourceComponent` |
| `registerFromMaterialProfile` | `uint32_t registerFromMaterialProfile(V3 posM, float radiusM, const LocalMaterialProfile& mat, float slopeAngleRad = 0.f, V3 slopeDownDirM = {1,0,0}, uint32_t sourceObjectId = 0)` | **0** | Returns count (`0..3`) of derived affordances |
| `consumeDestructionEvents` | `uint32_t consumeDestructionEvents(EventBus& bus, EventCursor<StructureBreachedEvent>& breachCursor, EventCursor<DebrisDetachedEvent>& debrisCursor, SimTimeNs simTimeNs = 0, DomainId sourceDomain = kGlobalDomain)` | **0** | Spawns `KickableRubble`, weakens/spawns `WeakenedSupportBeam`, degrades `RainShelterOverhang` |
| `applyWeatherState` | `void applyWeatherState(const AffordanceWeatherState& env) noexcept` | **0** | Non-drifting modulation from `baseIntensityQ16` |
| `markConsumed` | `bool markConsumed(uint32_t slotIdx) noexcept` | **0** | Sets `kFlagConsumed`; excluded from future queries |
| `findBestTacticalAffordance` | `AffordanceEvaluation findBestTacticalAffordance(const AffordanceQuery& q) const noexcept` | **0** | NEON 4-wide (`<= 64`) or 1024-bucket spatial hash (`> 64`) |
| `evaluateBatchParallel` | `void evaluateBatchParallel(std::span<const AffordanceQuery> queries, std::span<AffordanceEvaluation> outResults, uint32_t maxThreads = 0) const noexcept` | **0** | 18-core `parallelForDeterministic` when `n >= parallelMinQueries` (`1T == 18T`) |
| `exportEvaluationToHtnWorldState` | `static void exportEvaluationToHtnWorldState(htn::WorldState& ws, uint32_t agentId, const AffordanceEvaluation& eval, const AffordanceHtnRelations& rels = {}) noexcept` | **0** | Asserts `bestAffordance` (arity 4, rel 40), `affordanceAction` (arity 3, rel 41), `hazardWarning` (arity 3, rel 42) |
| `exportActiveAffordancesToHtn` | `void exportActiveAffordancesToHtn(htn::WorldState& ws, const AffordanceHtnRelations& rels = {}, uint32_t maxFactsToEmit = 64) const noexcept` | **0** | Asserts `worldAffordanceAt` (arity 4, rel 43, centimeter-encoded XY) |
| `emitAffordanceTriggeredEffect` | `static auto emitAffordanceTriggeredEffect(AffordanceTriggeredEvent ev, Entity target = {})` | **0** | Pure `fx::Effect` wrapper |
| Accessors & Telemetry | `config()`, `affordanceCount()`, `affordance(idx)`, `affordances()`, `bytesPerAffordance()` (`68`), `memoryFootprintBytes()` | **0** | Exact resident RAM accounting |

#### Complete Configuration Schema (`Engine/Config/AI/environmental_affordances_config.json`)

Cross-field validation enforces `min_kickable_mass_kg < max_kickable_mass_kg`. All 23 keys are required.

| JSON Key | C++ Field | Default | Valid Range | Runtime Effect |
|---|---|---:|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Strict schema version check |
| `max_affordances` | `maxAffordances` | `2048` | `[16, 1048576]` | Pre-allocated SoA/record/hash capacity (`68 B/slot`) |
| `spatial_cell_size_m` | `spatialCellSizeM` | `12.0` | `[1.0, 128.0]` | 2D spatial hash grid cell edge length in meters |
| `conductive_wet_threshold` | `conductiveWetThreshold` | `0.35` | `[0.05, 1.0]` | Minimum `LocalMaterialProfile::stateMetrics.x` to derive `ConductiveWetZone` |
| `flammable_max_wetness` | `flammableMaxWetness` | `0.45` | `[0.05, 1.0]` | Maximum wetness for wood/tar/grease to derive `FlammableSurface` |
| `slick_friction_threshold` | `slickFrictionThreshold` | `0.38` | `[0.05, 0.90]` | Friction ceiling for `SlickSlope` derivation & avoidance severity |
| `slick_min_slope_rad` | `slickMinSlopeRad` | `0.14` | `[0.01, 1.20]` | Minimum terrain slope angle (~8.0 deg) for `SlickSlope` |
| `min_kickable_mass_kg` | `minKickableMassKg` | `2.0` | `[0.1, 100.0]` | Minimum debris mass (`DebrisDetachedEvent`) eligible as `KickableRubble` |
| `max_kickable_mass_kg` | `maxKickableMassKg` | `85.0` | `[1.0, 1000.0]` | Maximum debris mass (`> min_kickable_mass_kg`) for `KickableRubble` |
| `kick_approach_radius_m` | `kickApproachRadiusM` | `5.5` | `[0.5, 30.0]` | Max agent-to-rubble distance to consider kicking |
| `kick_throw_range_m` | `kickThrowRangeM` | `14.0` | `[1.0, 60.0]` | Max rubble-to-threat throw/kick range |
| `beam_collapse_horizontal_margin_m` | `beamCollapseHorizontalMarginM` | `1.25` | `[0.1, 15.0]` | Extra horizontal margin added to beam `radiusM` when checking threat alignment |
| `beam_weakened_integrity_threshold` | `beamWeakenedIntegrityThreshold` | `0.70` | `[0.05, 1.0]` | Integrity ceiling below which a beam becomes tactically collapsible |
| `shock_avoidance_priority` | `shockAvoidancePriority` | `2.60` | `[0.1, 10.0]` | Base defensive utility weight for escaping `ConductiveWetZone` |
| `fire_avoidance_priority` | `fireAvoidancePriority` | `2.40` | `[0.1, 10.0]` | Base defensive utility weight for escaping `FlammableSurface` |
| `beam_collapse_priority` | `beamCollapsePriority` | `2.15` | `[0.1, 10.0]` | Base offensive utility weight for `CollapseBeamOntoThreat` |
| `rubble_kick_priority` | `rubbleKickPriority` | `1.65` | `[0.1, 10.0]` | Base offensive utility weight for `KickRubbleAtThreat` |
| `storm_shelter_rain_threshold` | `stormShelterRainThreshold` | `0.45` | `[0.05, 1.0]` | Rain threshold triggering `ClaimRainShelter` (see Section 8 audit note!) |
| `storm_shelter_priority` | `stormShelterPriority` | `1.85` | `[0.1, 10.0]` | Base utility weight for claiming `RainShelterOverhang` |
| `shadow_ambush_priority` | `shadowAmbushPriority` | `1.55` | `[0.1, 10.0]` | Base utility weight for `HideInShadowAmbush` |
| `distance_decay_per_meter` | `distanceDecayPerMeter` | `0.055` | `[0.0, 2.0]` | Linear utility penalty subtracted per meter from agent to affordance |
| `hazard_escape_margin_m` | `hazardEscapeMarginM` | `1.5` | `[0.25, 15.0]` | Extra dry clearance beyond hazard `radiusM` for `safeAvoidancePosM` |
| `parallel_min_queries` | `parallelMinQueries` | `16` | `[1, 65536]` | Batch size threshold to fan out `evaluateBatchParallel` across `allCoreTeam()` |

---

## 5. 77.83M-Tick/s 18-Core Headless AI Arena Harness (`Engine/AI/AiArenaHarness.hpp`)

**Header:** `#include "Engine/AI/AiArenaHarness.hpp"`  
**Namespace:** `engine::ai`  
**Config:** `OrraMetal/Engine/Config/AI/ai_arena_harness_config.json`  
**Core Constant:** `kArenaMaxAgentsPerEncounter = 16`.

`AiArenaHarness` runs hundreds to thousands of headless, seeded, fully deterministic combat/stealth/morale encounters concurrently across all 18 Apple Silicon M5 Max cores at **`> 1,000x` real-time (measured `77.83M simulated ticks/s`)** with **0 steady-state heap allocations** and **bitwise identical `1T == 18T` replay digests**. It replaces slow, flaky Play-In-Editor smoke tests with a sub-millisecond CI behavioral regression gate.

### 5.1 Compact `64 B` Outcome Layout, Lifted Worker Scratch & Deterministic Digest

```text
ArenaEncounterOutcome (sizeof == 64 B exact -> 2 outcomes per 128 B M5 Max cache line!):
Offset  Size  Field                    Encoding / Semantics
------  ----  -----------------------  --------------------------------------------------------
0x00     8 B  seed                     uint64_t SplitMix64 per-encounter deterministic seed
0x08     8 B  stateDigest              uint64_t FNV/Wyhash digest over final positions/HP/defects
0x10     4 B  encounterIndex           uint32_t 0-based index in batch
0x14     4 B  ticksSimulated           uint32_t total fixed_dt ticks executed
0x18     4 B  defectMask               uint32_t bitmask of arena_defect::* violations
0x1C     4 B  firstDefectTick          uint32_t first tick where any defect triggered
0x20     4 B  offendingAgentId         uint32_t agentId (or 0 for squad/global defect)
0x24     4 B  timeToKillSec            float ticksSimulated * fixedDtSec
0x28     4 B  playerRemainingHp        float player HP at encounter end
0x2C     4 B  peakIntensity01          float peak pacingIntensity01 reached
0x30     2 B  enemiesDefeated          uint16_t count of dead enemies
0x32     2 B  enemiesInitial           uint16_t initial enemy count (1..maxAgentsPerEncounter)
0x34     2 B  simultaneousAttackPeak   uint16_t peak rolling attack sum within dogpileWindowSec
0x36     2 B  maxRallyFlipCount        uint16_t peak rout/rally transitions observed in window
0x38     1 B  winner                   ArenaWinner (0:Draw, 1:Player, 2:AiSquad, 3:Timeout)
0x39     1 B  scenario                 ArenaScenarioKind (0..3)
0x3A     2 B  pad                      Alignment padding
0x3C     4 B  totalAttacksIssued       uint32_t cumulative enemy attacks across encounter
------  ----
Total:  64 B
```

#### Zero-Alloc Lifted Capacity (`max_agents_per_encounter > 16` or `dogpileWindowTicks > 64`)
- At default (`<= 16` enemies, `dogpileWindowTicks <= 64`), every encounter runs entirely on the worker thread's **CPU stack** (`ArenaEncounterState stackSt`, `stackPrevRouting[16]`, `stackAttackRing[64]`)—`workerScratch_` stays completely empty (**0 extra heap bytes**).
- When `max_agents_per_encounter > 16` (up to `256`) or `ceil(dogpileWindowSec / fixedDtSec) > 64`, the constructor pre-allocates `allCoreTeam().maxThreads() + 1` isolated `WorkerSimScratch` structs once at startup (`extraEnemies`, `prevRouting`, `attackRing`), indexed cleanly by `workerId % workerScratch_.size()` so parallel workers share **zero mutable state** and perform **zero steady-state allocations**.

#### Order-Invariant `1T == 18T` Determinism Proof
1. Each encounter `idx` derives its independent seed purely from `(baseSeed, idx)`:
   `seedMixer = baseSeed ^ (uint64_t(idx) * 0x9e3779b97f4a7c15ull + 0x517cc1b727220a95ull); encSeed = splitMix64(seedMixer);`
2. Workers execute `runSingleEncounter()` completely independently via `allCoreTeam().parallelForRangesDynamic(n, 1u, runRange, effThreads)` and write exclusively to `outcomes_[idx]`.
3. After the parallel barrier, the sequential reduction walks `i = 0..n-1` in strict index order, folding `batchDigest = hashMix(batchDigest, outcomes_[i].stateDigest)`, sorting `ttkScratch_` for exact `min / p50 / p90 / max` TTK quantiles, and publishing `ArenaDefectDetectedEvent` / `ArenaBatchCompletedEvent`. Result: `rep1T.deterministicReplayDigest == rep18T.deterministicReplayDigest` **bitwise identically on every run**.

### 5.2 All 6 Automated Behavioral Defect Detectors & 5 Fault-Injection Negative Controls

| Defect Bit (`arena_defect::*`) | Bit | Trigger Algorithm (Exact Conditions) | Matching Injection (`arena_inject::*`) | What Bug It Catches in Production |
|---|---:|---|---|---|
| `kStuckAgent` | `1<<0` | While `e.wantsMove != 0`, accumulates `stuckAccumSec += dt`. Resets anchor when `hypot(pos - stuckAnchor) >= stuckMinDisplacementM` (`0.35 m`); flags defect if `stuckAccumSec >= stuckWindowSec` (`2.0 s`). | `kStuckAgent` (`1<<0`): Agent 0 sets `wantsMove = 1`, `vel = (0, 0)` | Navmesh snags, ORCA deadlocks, stuck cover transitions |
| `kOscillatingAgent` | `1<<1` | When `spdSq > 0.04` (`> 0.2 m/s`), counts heading reversals where `dot(dir, prevDir) < -0.50` (`> 120 deg` flip). Every `oscillationWindowSec` (`2.0 s`), flags if `oscReversals >= oscillationReversalLimit` (`5`) AND `netProgress < oscillationMinNetProgressM` (`0.65 m`). | `kOscillatingAgent` (`1<<1`): Agent 0 alternates `velX = +/-2.5 m/s` every tick | Missing utility/target hysteresis, corridor ping-pong |
| `kFrame1Dogpile` | `1<<2` | Maintains rolling ring buffer of `attacksThisTick` over `ceil(dogpileWindowSec / dt)` ticks (`0.25 s` = 5 ticks). Flags if `(tick <= dogpileEarlyTicks && attacksThisTick > maxSimultaneousAttacks)` OR `rollingAttackSum > maxSimultaneousAttacks` (`2`). | `kFrame1Dogpile` (`1<<2`): All enemies attack simultaneously for `tick <= dogpileEarlyTicks` | Broken `SquadDirector` attack-token leases or missing stagger |
| `kInfinitePacingStall` | `1<<3` | While `aliveEnemies > 0 && playerHp > 0`, flags if BOTH `timeSinceProgressSec >= pacingStallLimitSec` (`10.0 s`) AND `pacingPhaseTimerSec >= pacingStallLimitSec` (`10.0 s`). | `kPacingStall` (`1<<3`): Freezes combat progress and pacing phase transitions | Passive standoff deadlocks, stuck `PacingDirector` phases |
| `kBrokenRetreatRallyLoop` | `1<<4` | Counts `e.routing != prevRouting[i]` flips inside `retreatRallyWindowSec` (`4.0 s`). Flags if `rallyFlips >= maxRetreatRallyTransitions` (`4`). | `kBrokenRallyLoop` (`1<<4`): Agent 0 toggles `routing = tick & 1` every tick | Missing morale rout/rally hysteresis deadband |
| `kNonFiniteState` | `1<<5` | Checks `std::isfinite` every tick on `playerX/Y/Hp`, `pacingIntensity01`, and every living enemy's `posX/Y`, `velX/Y`, `hp`. | *(Triggered by any custom hook or math NaN/Inf)* | Division by zero, unguarded normalizations, NaN propagation |

### 5.3 18-Core Headless Arena Execution Sequence

```mermaid
sequenceDiagram
    participant CI as "CI / Balance Runner"
    participant Harness as "AiArenaHarness"
    participant Team as "allCoreTeam (18 M5 Max Cores)"
    participant Worker as "Worker Lane k (Isolated Scratch)"
    participant Det as "6 Defect Detectors + HashMix"
    participant Bus as "EventBus"

    CI->>Harness: "runBatch(128, baseSeed, spec, maxThreads=0, customHook, &bus)"
    Harness->>Team: "parallelForRangesDynamic(128, chunk=1, effThreads)"
    loop "Independent Encounter idx on Worker k"
        Team->>Worker: "Derive encSeed = splitMix64(baseSeed ^ mix(idx))"
        Worker->>Worker: "initEncounterState (stack or pre-allocated WorkerSimScratch)"
        loop "tick = 0 .. maxTicksPerEncounter - 1"
            Worker->>Worker: "customHook.fn ? customHook() : stepBuiltinScenario()"
            Worker->>Det: "Check Stuck, Oscillating, Dogpile Ring, PacingStall, RallyLoop, NonFinite"
        end
        Worker->>Harness: "Write 64 B outcomes_[idx] (stateDigest, winner, TTK, defectMask)"
    end
    Team-->>Harness: "Barrier Complete"
    Harness->>Harness: "Sequential 0..n-1 Reduction: Fold batchDigest + Sort ttkScratch_ (p50/p90)"
    Harness->>Bus: "Publish ArenaDefectDetectedEvent (per defect) + ArenaBatchCompletedEvent"
    Harness-->>CI: "Return ArenaBatchReport (77.83M ticks/s, 1T == 18T Digest)"
```

### 5.4 `AiArenaHarness` API & Mirrored Config Reference

| Symbol / Method | Signature | Allocates? | Notes |
|---|---|---:|---|
| Constructor | `explicit AiArenaHarness(const AiArenaHarnessConfig& cfg = {})` | Startup only | Allocates `outcomes_`, `ttkScratch_`, and `workerScratch_` (only if `maxAgents > 16` or `dogpileTicks > 64`) |
| `registerEvents` | `static void registerEvents(EventBus& bus)` | Startup | Registers `ArenaDefectDetectedEvent` & `ArenaBatchCompletedEvent` |
| `runBatch` | `ArenaBatchReport runBatch(uint32_t encounterCount, uint64_t baseSeed, const ArenaEncounterSpec& spec, uint32_t maxThreads = 0, ArenaCustomStepHook customHook = {}, EventBus* bus = nullptr, SimTimeNs simTimeNs = 0, DomainId sourceDomain = kGlobalDomain) noexcept` | **0** | Clamps `encounterCount` to `outcomes_.size()`; executes `1T` if `< parallelMinEncounters` |
| `ArenaCustomStepHook::bind` | `template <class Callable> static ArenaCustomStepHook bind(Callable& callable) noexcept` | **0** | Binds any stateful/stateless callable `(ArenaEncounterState&, uint32_t tick, float dt, uint64_t& rng) noexcept` |
| `emitBatchCompletedEffect` | `static auto emitBatchCompletedEffect(ArenaBatchCompletedEvent ev, Entity target = {})` | **0** | Pure `fx::Effect` helper |
| `lastOutcomes` | `std::span<const ArenaEncounterOutcome> lastOutcomes(uint32_t count) const noexcept` | **0** | Zero-copy inspection of per-encounter seeds, digests, and `firstDefectTick` |
| Telemetry | `config()`, `bytesPerEncounterOutcome()` (`64`), `bytesPerStackSimState()`, `memoryFootprintBytes()` | **0** | See Section 8 audit regarding `workerScratch_` accounting |

#### Complete Configuration Schema (`Engine/Config/AI/ai_arena_harness_config.json`)

| JSON Key | C++ Field | Default | Valid Range | Required / Optional | Runtime Behavior |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `1` | Required | Strict schema version guard |
| `max_encounters_per_batch` | `maxEncountersPerBatch` | `1024` | `[1, 1048576]` | Required | Pre-allocated `outcomes_` (`64 B`) and `ttkScratch_` (`4 B`) capacity |
| `fixed_dt_sec` | `fixedDtSec` | `0.05` | `[0.005, 0.25]` | Required | Fixed headless simulation step (`0.05 s` = `20 Hz`) |
| `max_ticks_per_encounter` | `maxTicksPerEncounter` | `600` | `[10, 10000000]` | Required | Max simulated ticks before `ArenaWinner::Timeout` (`600 * 0.05 = 30 s`) |
| `max_simultaneous_attacks` | `maxSimultaneousAttacks` | `2` | `[1, 256]` | Required | Attack-token cap and dogpile violation threshold |
| `dogpile_early_ticks` | `dogpileEarlyTicks` | `2` | `[1, 1000]` | Required | Initial tick window checked strictly for frame-1 multi-attacker spikes |
| `dogpile_window_sec` | `dogpileWindowSec` | `0.25` | `[0.05, 5.0]` | Required | Rolling attack ring duration (`> 64` ticks allocates `workerScratch_`) |
| `stuck_window_sec` | `stuckWindowSec` | `2.0` | `[0.25, 30.0]` | Required | Time window before immobile moving agent triggers `kStuckAgent` |
| `stuck_min_displacement_m` | `stuckMinDisplacementM` | `0.35` | `[0.02, 10.0]` | Required | Minimum displacement resetting stuck anchor |
| `oscillation_window_sec` | `oscillationWindowSec` | `2.0` | `[0.25, 30.0]` | Required | Sliding window for counting `> 120 deg` heading reversals |
| `oscillation_reversal_limit` | `oscillationReversalLimit` | `5` | `[2, 10000]` | Required | Minimum heading reversals in window to trigger `kOscillatingAgent` |
| `oscillation_min_net_progress_m` | `oscillationMinNetProgressM` | `0.65` | `[0.05, 10.0]` | Required | Max net displacement below which reversals count as oscillation |
| `pacing_stall_limit_sec` | `pacingStallLimitSec` | `10.0` | `[1.0, 120.0]` | Required | Stagnant combat + frozen phase duration triggering `kInfinitePacingStall` |
| `retreat_rally_window_sec` | `retreatRallyWindowSec` | `4.0` | `[0.5, 60.0]` | Required | Sliding window for counting `routing` state flips |
| `max_retreat_rally_transitions` | `maxRetreatRallyTransitions` | `4` | `[2, 10000]` | Required | Flip count triggering `kBrokenRetreatRallyLoop` |
| `default_arena_radius_m` | `defaultArenaRadiusM` | `24.0` | `[4.0, 500.0]` | Required | Caller/custom-hook arena radius parameter (stored in `cfg_`) |
| `parallel_min_encounters` | `parallelMinEncounters` | `4` | `[1, 65536]` | Required | Minimum batch size to dispatch across `allCoreTeam()` |
| `max_agents_per_encounter` | `maxAgentsPerEncounter` | `16` | `[1, 256]` | Optional | Lifted enemy cap (`> 16` pre-allocates `workerScratch_::state.extraEnemies`) |

---

## 6. Production C++20 Integration Recipes

### 6.1 Recipe 1: Living City Encounter (10K A-Life + Witness Gossip + Pacing + Wet-Stairs Bark + Systemic Affordances)

Demonstrates zero-allocation runtime integration of all three live-world systems with **non-colliding `htn::WorldState` relation IDs** (`SocialHtnRelations{50..53}` + `AffordanceHtnRelations{40..43}`) and pure `fx::Effect` chaining:

```cpp
#include "Engine/AI/EnvironmentalAffordances.hpp"
#include "Engine/AI/PacingAndResponse.hpp"
#include "Engine/AI/SocialMemory.hpp"

#include <array>
#include <utility>

using namespace engine::ai;
using namespace engine::core;
using namespace engine::ecs;
using namespace engine::events;
using namespace engine::materials;
using namespace engine::world::destruction;

struct LivingCityRuntime {
    SocialMemoryWorld social;
    PacingDirector pacing;
    ContextualResponseDatabase barks;
    EnvironmentalAffordanceRegistry affordances;
    ResponseQueryContext barkCtx{};
    EventCursor<StructureBreachedEvent> breachCur{};
    EventCursor<DebrisDetachedEvent> debrisCur{};

    LivingCityRuntime( ConfigRegistry& cfgReg, EventBus& bus )
        : social( *requireConfigOrThrow( SocialMemoryConfig::loadDefaultConfig( cfgReg ) ) )
        , pacing( *requireConfigOrThrow( PacingAndResponseConfig::loadDefaultConfig( cfgReg ) ) )
        , barks( *requireConfigOrThrow( PacingAndResponseConfig::loadDefaultConfig( cfgReg ) ) )
        , affordances( *requireConfigOrThrow( EnvironmentalAffordancesConfig::loadDefaultConfig( cfgReg ) ) ) {
        SocialMemoryWorld::registerEvents( bus );
        PacingDirector::registerEvents( bus );
        ContextualResponseDatabase::registerEvents( bus );
        EnvironmentalAffordanceRegistry::registerEvents( bus );

        breachCur = bus.subscribe<StructureBreachedEvent>();
        debrisCur = bus.subscribe<DebrisDetachedEvent>();

        // Apply lifted max_query_facts from config once at startup!
        barkCtx.configure( *requireConfigOrThrow( PacingAndResponseConfig::loadDefaultConfig( cfgReg ) ) );

        // Author specificity-ranked contextual response rules (4-crit exact > 2-crit medium > 0-crit generic)
        constexpr uint16_t kConceptSpot = 10u;
        const std::array<ResponseCriterion, 4> exactCrit = {
            ResponseCriterion::eq( response_fact::kSurfaceWet, 1 ),
            ResponseCriterion::eq( response_fact::kSurfaceKind, 2 ),      // stairs
            ResponseCriterion::eq( response_fact::kSpeakerBleeding, 1 ),
            ResponseCriterion::eq( response_fact::kLocationTag, 1 ),      // archway
        };
        barks.addRule( ResponseRuleDesc{
            .ruleId = 404u, .lineId = 4040u, .conceptKey = kConceptSpot,
            .cooldownSec = 10.0f, .durationSec = 2.8f, .priority = 3u,
            .nonVerbal = NonVerbalSignal::TouchWound, .gazeKind = GazePointKind::Location,
            .oncePerEncounter = true, .interruptible = true, .criteria = exactCrit
        } );

        const std::array<ResponseCriterion, 1> urgentCrit = {
            ResponseCriterion::eq( response_fact::kNearMissRecent, 1 ),
        };
        barks.addRule( ResponseRuleDesc{
            .ruleId = 911u, .lineId = 9110u, .conceptKey = kConceptSpot,
            .cooldownSec = 2.0f, .durationSec = 1.5f, .priority = 9u,
            .nonVerbal = NonVerbalSignal::PointThreat, .gazeKind = GazePointKind::Threat,
            .canInterrupt = true, .criteria = urgentCrit
        } );
        barks.compile();
    }

    // Zero steady-state heap allocations per simulation frame!
    void stepFrame( float dtSec, float simTimeSec, SimTimeNs simTimeNs,
                    V3 playerPosM, const PacingTelemetrySample& telem,
                    const WeatherTransitionEvent& weatherEv,
                    EventBus& bus, htn::WorldState& htnWs ) noexcept {
        // 1. Ingest live destruction & non-drifting weather into Systemic Affordances
        (void)affordances.consumeDestructionEvents( bus, breachCur, debrisCur, simTimeNs );
        const AffordanceWeatherState wState = AffordanceWeatherState::fromWeatherEvent( weatherEv );
        affordances.applyWeatherState( wState );

        // 2. Advance 10,000-NPC 4-tier A-Life LOD + physical witness rumor relay on 18 cores
        const SocialTickSummary socialSum = social.tick( dtSec, simTimeSec, playerPosM, &bus, simTimeNs );
        (void)socialSum;

        // 3. Advance non-cheating PacingDirector (Calm -> BuildUp -> Peak -> SustainPeak -> Relax)
        const PacingDirective dir = pacing.tick( dtSec, telem, &bus, simTimeNs );

        // 4. Sync SocialMemory into HTN with non-colliding relation IDs (avoid UtilityHtnRelations 30..32!)
        constexpr SocialHtnRelations kSocialRels{ 50u, 51u, 52u, 53u };
        social.syncToHtnWorldState( htnWs, kSocialRels );

        // 5. Evaluate systemic affordance for hero captain (agent 101) & export to HTN (Rel 40..43)
        AffordanceQuery aq{};
        aq.agentId = 101u;
        aq.agentPosM = social.position( 0u );
        aq.threatPosM = playerPosM;
        aq.hasThreat = telem.inCombat;
        aq.threatUsesShock = true;
        aq.weather = wState;
        const AffordanceEvaluation eval = affordances.findBestTacticalAffordance( aq );
        EnvironmentalAffordanceRegistry::exportEvaluationToHtnWorldState( htnWs, 101u, eval );

        // 6. Query contextual bark pulling morale directly from HTN WorldState!
        barkCtx.clear();
        const std::array<std::pair<uint16_t, uint16_t>, 1> htnMap = {{
            { kSocialRels.moraleState, response_fact::kMoraleState }
        }};
        barkCtx.populateFromHtnWorldState( htnWs, 101u, htnMap );
        barkCtx.set( response_fact::kPacingPhase, static_cast<int32_t>( dir.phase ) );
        barkCtx.set( response_fact::kSurfaceWet, wState.rainIntensity01 >= 0.35f ? 1 : 0 );
        barkCtx.set( response_fact::kSurfaceKind, 2 );
        barkCtx.set( response_fact::kLocationTag, 1 );
        barkCtx.set( response_fact::kSpeakerBleeding, 1 );
        if ( dir.allowAmbientMenaceBark ) {
            const ResponseSelection sel = barks.query(
                10u, barkCtx, /*speakerId=*/101u, simTimeSec,
                kAnySpeakerRole, playerPosM, /*salt=*/1u, &bus, simTimeNs );
            (void)sel; // Dispatches lineId + NonVerbalSignal + GazePointKind via EventBus
        }
    }
};
```

### 6.2 Recipe 2: Safely Lifting Config Caps for Hero Witnesses, Deep Dialogue & Large Skirmishes

When authoring a detective district, high-density battle, or deeply branched dialogue scene, override the optional lifted fields via project JSON overrides—never fork header constants:

```cpp
// Project override JSONs (merged via ConfigRegistry override layer):
//   social_memory_config.json:        "max_episodic_events_per_npc": 64, "max_rumors_per_carrier": 16
//   pacing_and_response_config.json:  "max_query_facts": 96
//   ai_arena_harness_config.json:     "max_agents_per_encounter": 48

SocialMemoryConfig smCfg = *SocialMemoryConfig::loadDefaultConfig( cfgReg ).value();
smCfg.maxEpisodicEventsPerNpc = 64u; // Allocates extraEpisodic_: 256 * 48 * 24 B = +294.9 KiB
smCfg.maxRumorsPerCarrier     = 16u; // Allocates extraRumors_:   256 * 12 * 16 B = +49.2 KiB
SocialMemoryWorld detectiveCity( smCfg );

// Always read lifted rings/rumors via the unified accessors (NOT detailOf(s)->ring.slots directly!):
const uint32_t evCount = detectiveCity.episodicEventCount( witnessSlot );
for ( uint32_t i = 0u; i < evCount; ++i ) {
    const EpisodicEvent* ev = detectiveCity.episodicEventAt( witnessSlot, i );
    // Transparently spans inline [0..15] AND sideband extraEpisodic_ [16..63]!
    (void)ev;
}
const uint32_t rumCount = detectiveCity.carrierRumorCount( witnessSlot );
for ( uint32_t i = 0u; i < rumCount; ++i ) {
    const RumorPacket* pkt = detectiveCity.carrierRumorAt( witnessSlot, i );
    (void)pkt;
}

// ResponseQueryContext MUST call configure(cfg) once so extraFacts is pre-reserved before hot-path set()!
PacingAndResponseConfig prCfg = *PacingAndResponseConfig::loadDefaultConfig( cfgReg ).value();
prCfg.maxQueryFacts = 96u;
ResponseQueryContext richCtx{};
richCtx.configure( prCfg ); // Reserves 64 overflow slots once -> 0 allocs during query!

// Large 48-enemy skirmish arena: workerScratch_ pre-allocates 32 extraEnemies per worker lane once!
AiArenaHarnessConfig arCfg = *AiArenaHarnessConfig::loadDefaultConfig( cfgReg ).value();
arCfg.maxAgentsPerEncounter = 48u;
AiArenaHarness battleArena( arCfg );
```

### 6.3 Recipe 3: Headless CI Regression Gate with `ArenaCustomStepHook` & Negative Controls

```cpp
bool runNightlyAiCiGate( ConfigRegistry& cfgReg ) {
    const auto cfg = *AiArenaHarnessConfig::loadDefaultConfig( cfgReg ).value();
    AiArenaHarness harness( cfg );

    ArenaEncounterSpec spec{};
    spec.scenario = ArenaScenarioKind::SquadSkirmish;
    spec.enemyCount = 6u;
    constexpr uint64_t kCiSeed = 0xA1CE51092026ull;

    // 1. Self-test all 5 behavioral defect detectors (guarantees CI gate cannot silently pass broken AI!)
    const uint32_t injections[5] = {
        arena_inject::kStuckAgent, arena_inject::kOscillatingAgent,
        arena_inject::kFrame1Dogpile, arena_inject::kPacingStall, arena_inject::kBrokenRallyLoop
    };
    for ( uint32_t inj : injections ) {
        ArenaEncounterSpec bad = spec;
        bad.injectionFlags = inj;
        const ArenaBatchReport negRep = harness.runBatch( 16u, kCiSeed, bad );
        if ( negRep.totalDefectEncounters != 16u )
            return false; // Detector regression!
    }

    // 2. Bind custom production controller step hook (MUST be thread-safe & touch only ArenaEncounterState!)
    auto customController = []( ArenaEncounterState& st, uint32_t /*tick*/, float dt, uint64_t& rng ) noexcept {
        // Drive st.enemyAt(i) via your live SquadDirector / HTN / Utility bridge!
        for ( uint16_t i = 0u; i < st.enemyCount; ++i ) {
            auto& e = st.enemyAt( i );
            if ( !e.alive ) continue;
            const float dx = st.playerX - e.posX;
            const float dy = st.playerY - e.posY;
            const float d  = std::hypot( dx, dy );
            if ( d > 2.0f ) {
                e.wantsMove = 1u;
                e.velX = ( dx / d ) * 4.0f;
                e.velY = ( dy / d ) * 4.0f;
                e.posX += e.velX * dt;
                e.posY += e.velY * dt;
            } else {
                e.wantsMove = 0u;
                e.velX = e.velY = 0.0f;
            }
        }
        st.playerHp = std::max( 0.0f, st.playerHp - 15.0f * dt );
        st.timeSinceProgressSec = 0.0f;
        (void)rng;
    };

    // 3. Prove 1T == 18T bitwise determinism + zero behavioral defects + balanced TTK!
    const auto rep1T  = harness.runBatch( 128u, kCiSeed, spec, 1u, ArenaCustomStepHook::bind( customController ) );
    const auto rep18T = harness.runBatch( 128u, kCiSeed, spec, 0u, ArenaCustomStepHook::bind( customController ) );
    return rep1T.deterministicReplayDigest == rep18T.deterministicReplayDigest &&
           rep18T.totalDefectEncounters == 0u &&
           rep18T.p50TtkSec >= 4.0f && rep18T.p90TtkSec <= 20.0f;
}
```

### 6.4 Recipe 4: Pure `fx::Effect` Cross-System Composition & Chaining

Because all four subsystems expose static `emit*Effect()` helpers wrapping `engine::events::emit<T>()`, narrative/director code can compose multi-subsystem consequences declaratively without adding header dependencies between subsystems:

```cpp
// Composes a witness rumor spread, a contextual guard bark, a pacing directive update,
// and an affordance trigger into a single zero-coupling EventRuntime transaction.
auto composeAmbushCascade( EventBus& bus, SimTimeNs simTimeNs,
                           Entity witnessEnt, Entity captainEnt, Entity beamEnt ) {
    EventRuntime rt{ &bus, simTimeNs, kGlobalDomain, 0u };

    auto pipeline =
        SocialMemoryWorld::emitRumorEffect(
            RumorSpreadEvent{
                .senderId = 101u, .receiverId = 102u, .factionId = 1u,
                .topic = RumorTopic::AlleyAmbush, .hopCount = 1u, .confidence01 = 0.72f,
                .originPosM = { 12.0f, -4.0f, 0.0f },
                .responseFlags = rumor_response::kCallReinforcements | rumor_response::kHeightenVigilance
            }, witnessEnt )
        .andThen( [&]( engine::fx::Unit ) {
            return ContextualResponseDatabase::emitResponseEffect(
                ContextualResponseEvent{
                    .speakerId = 102u, .ruleId = 911u, .lineId = 9110u, .interruptedLineId = 4040u,
                    .conceptKey = 10u, .specificityScore = 100, .priority = 9u, .interruptedPrevious = 1u,
                    .nonVerbal = NonVerbalSignal::PointThreat, .gazeKind = GazePointKind::Threat,
                    .gazeTargetPosM = { 12.0f, -4.0f, 1.5f }
                }, captainEnt );
        } )
        .andThen( [&]( engine::fx::Unit ) {
            return PacingDirector::emitPacingDirectiveEffect(
                PacingDirectiveEvent{
                    .phase = PacingPhase::Peak, .allowFlankEscalation = 1u, .allowAmbientMenaceBark = 1u,
                    .intensity01 = 0.82f, .patrolProximityBias = 0.15f,
                    .reinforcementCooldownMult = 0.90f, .ambientMenaceCue01 = 0.95f
                } );
        } )
        .andThen( [&]( engine::fx::Unit ) {
            return EnvironmentalAffordanceRegistry::emitAffordanceTriggeredEffect(
                AffordanceTriggeredEvent{
                    .agentId = 102u, .affordanceId = 88u, .sourceObjectId = 8u,
                    .kind = AffordanceKind::WeakenedSupportBeam,
                    .action = AffordanceActionIntent::CollapseBeamOntoThreat,
                    .posM = { 12.0f, -4.0f, 2.5f }, .utilityScore = 1.92f
                }, beamEnt );
        } );

    const auto result = pipeline.run( rt );
    const size_t committed = bus.flush(); // Commits all 4 typed events atomically on EventBus
    return std::pair{ bool( result ), committed };
}
```

### 6.5 Recipe 5: Systemic Weather-to-Affordance Material Pipeline (`LocalMaterialProfile` + `WeatherTransitionEvent`)

Shows how to seed an entire harbor district from OrraMetal's `MaterialTraits` synthesis engine (`synthesizeLocalMaterial`) and modulate flammability, conductivity, wind corridors, and shadow concealment continuously with zero floating-point drift across storm cycles:

```cpp
void seedHarborDistrictAffordances( EnvironmentalAffordanceRegistry& reg,
                                    const WeatherTransitionEvent& initialWeather ) {
    // 1. Wet canal-side stone quayside -> derives ConductiveWetZone (and SlickSlope if sloped >= 0.14 rad)
    LocalMaterialQuery canalQ{};
    canalQ.worldPosCmAndTide = Vec4{ 1200.f, -400.f, 0.f, -50.f };
    canalQ.districtId = 0u;
    canalQ.zone = ZoneChannel;
    canalQ.shelterExposure = 1.0f;
    canalQ.ageYears = 25.0f;
    canalQ.wetness01 = 0.88f;
    canalQ.surfaceTempK = 284.0f;
    const LocalMaterialProfile wetCanalStone = synthesizeLocalMaterial( canalQ );
    (void)reg.registerFromMaterialProfile( V3{ 12.f, -4.f, 0.f }, /*radiusM=*/4.0f, wetCanalStone,
                                           /*slopeAngleRad=*/0.18f, V3{ 0.f, -1.f, 0.f }, /*sourceId=*/301u );

    // 2. Dry tarred pine warehouse deck -> derives FlammableSurface (primaryStockId in StockPine..StockGrease)
    LocalMaterialQuery dockQ = canalQ;
    dockQ.wetness01 = 0.10f;
    LocalMaterialProfile tarredTimber = synthesizeLocalMaterial( dockQ );
    tarredTimber.primaryStockId = engine::materials::StockTarBlock;
    tarredTimber.stateMetrics.x = 0.10f; // effWet <= flammableMaxWetness (0.45)
    (void)reg.registerFromMaterialProfile( V3{ 26.f, 2.f, 0.f }, /*radiusM=*/3.5f, tarredTimber,
                                           /*slopeAngleRad=*/0.0f, V3{ 1.f, 0.f, 0.f }, /*sourceId=*/302u );

    // 3. Static authored architectural shadow nook & rain overhang
    reg.addAffordance( AffordanceDesc{
        .sourceObjectId = 401u, .kind = AffordanceKind::RainShelterOverhang,
        .posM = V3{ 30.f, 8.f, 0.f }, .radiusM = 4.5f, .intensity01 = 0.95f, .overhead = true
    } );
    reg.addAffordance( AffordanceDesc{
        .sourceObjectId = 402u, .kind = AffordanceKind::ShadowConcealment,
        .posM = V3{ 18.f, 6.f, 0.f }, .radiusM = 2.5f, .intensity01 = 0.90f, .weatherDriven = true
    } );

    // 4. Apply non-drifting weather modulation (safe to invoke every frame or weather step!)
    // Note: if your config overrides storm_shelter_rain_threshold > 0.45, override stormActive explicitly:
    AffordanceWeatherState wState = AffordanceWeatherState::fromWeatherEvent( initialWeather );
    wState.stormActive = ( initialWeather.stormActive != 0u ) ||
                         ( initialWeather.rainIntensity >= reg.config().stormShelterRainThreshold );
    reg.applyWeatherState( wState );
}
```

#### Exact `LocalMaterialProfile` Field & Stock Mapping in `registerFromMaterialProfile()`

| `LocalMaterialProfile` Source | Consumed Metric | Threshold / Match Rule | Derived `AffordanceKind` | Weather Modulation (`applyWeatherState`) |
|---|---|---|---|---|
| `mat.stateMetrics.x` + `mat.optical.metallic` + `mat.phaseMetrics.w` | Effective wetness, metal conductivity, brine/salinity term | `effWet >= 0.35` (`conductive_wet_threshold`) | `ConductiveWetZone` (`weatherDriven=true`) | `max(base, 0.30 + 0.70 * rain)` |
| `mat.primaryStockId` + `mat.stateMetrics.x` | Stock ID in `{StockPine, StockOak, StockWoodBlock, StockTarBlock, StockGrease}` | `effWet <= 0.45` (`flammable_max_wetness`) | `FlammableSurface` (`weatherDriven=true`) | `base * (1.0 - 0.85 * rain)` |
| `mat.depositMetrics.z` + `mat.phaseMetrics.y` + `slopeAngleRad` | Surface friction `mu`, ice fraction, terrain slope | `(mu <= 0.38 \|\| ice >= 0.25) && slope >= 0.14 rad` | `SlickSlope` (`weatherDriven=true`) | Fixed from derivation (re-register on thaw/freeze) |

---

## 7. Deep Reference: EventBus Contracts, HTN Relation Map, Calibration & Arena Schemas

### 7.1 Decima Resource / Instance Ownership Class Diagram

```mermaid
classDiagram
    class SocialMemoryWorld {
        +SocialMemoryConfig cfg_
        +vector~SocialPersonalityProfile~ profiles_
        +vector~float~ posX_ posY_ posZ_
        +vector~InhabitantSummary~ summaries_
        +vector~ActiveNpcSocialDetail~ detailPool_
        +tick(dt, simTime, focalPos, bus) SocialTickSummary
        +recordEpisodicEvent(...)
        +syncToHtnWorldState(ws, rels)
    }
    class ActiveNpcSocialDetail {
        +EpisodicMemoryRing ring
        +array~RumorPacket,4~ rumors
        +uint32_t ownerSlot
        +float rallyHoldTimerSec
        +uint8_t ringCursor ringCount rumorCount
    }
    class InhabitantSummary {
        +uint32_t inhabitantId
        +uint16_t factionId detailPoolIdx knownRumorMask
        +uint8_t moraleQ8 fearQ8 braveryQ8 griefQ8
        +uint8_t packedState profileAndSchedule
    }
    class PacingDirector {
        +PacingAndResponseConfig cfg_
        +PacingPhase phase_
        +float intensity01_ phaseTimerSec_
        +tick(dt, sample, bus) PacingDirective
    }
    class ContextualResponseDatabase {
        +vector~ResponseRule~ rules_
        +vector~ResponseCriterion~ criteriaPool_
        +vector~ConceptIndexEntry~ conceptIndex_
        +vector~SpeakerTrack~ speakers_
        +compile()
        +query(concept, ctx, speaker, t) ResponseSelection
    }
    class EnvironmentalAffordanceRegistry {
        +vector~AffordanceRecord~ records_
        +vector~float~ posX_ posY_ posZ_
        +registerFromMaterialProfile(...)
        +consumeDestructionEvents(...)
        +applyWeatherState(env)
        +evaluateBatchParallel(queries, out)
    }
    class AiArenaHarness {
        +AiArenaHarnessConfig cfg_
        +vector~ArenaEncounterOutcome~ outcomes_
        +vector~WorkerSimScratch~ workerScratch_
        +runBatch(count, seed, spec, threads, hook) ArenaBatchReport
    }

    SocialMemoryWorld "1" *-- "10000" InhabitantSummary : "32 B w/ SoA XYZ"
    SocialMemoryWorld "1" *-- "256" ActiveNpcSocialDetail : "480 B pooled (T0/T1)"
    PacingDirector ..> ContextualResponseDatabase : "PacingPhase -> response_fact::kPacingPhase"
    EnvironmentalAffordanceRegistry ..> SocialMemoryWorld : "Loosely coupled via EventBus & htn::WorldState"
    AiArenaHarness ..> PacingDirector : "Optional ArenaCustomStepHook"
```

### 7.2 Complete Typed `EventBus` Payload & Ring-Capacity Contract (All 10 Events)

All 10 cross-system events are `static_assert(std::is_trivially_copyable_v<T>)` and declare a compile-time `kRingCapacity` consumed by `EventBus::registerEvent<T>()`. Callers must invoke `bus.flush()` before draining subscribed `EventCursor<T>` views.

| Event Struct | Header | `kRingCapacity` | Exact Fields (In Declaration Order) | Emission Trigger & Ordering |
|---|---|---:|---|---|
| `RumorSpreadEvent` | `SocialMemory.hpp` | `256` | `senderId`, `receiverId` (`uint32_t`), `factionId` (`uint16_t`), `topic` (`RumorTopic`), `hopCount` (`uint8_t`), `confidence01` (`float`), `originPosM[3]` (`float`), `responseFlags` (`uint8_t`), `pad[3]` | Emitted per accepted physical relay in Phase 3 with monotonically increasing `rumorEvOrder++` |
| `MoraleStateChangedEvent` | `SocialMemory.hpp` | `256` | `inhabitantId` (`uint32_t`), `factionId` (`uint16_t`), `previousState`, `newState` (`MoraleState`), `morale01`, `fear01`, `grief01` (`float`) | Emitted on immediate shock in `recordEpisodicEvent()` and in Phase 2 `tick()` (`moraleEvOrder++`) |
| `LodTierChangedEvent` | `SocialMemory.hpp` | `256` | `inhabitantId` (`uint32_t`), `previousTier`, `newTier` (`SimLodTier`), `hasDetailedRing` (`uint8_t`), `pad` (`uint8_t`), `distanceM` (`float`) | Emitted in Phase 2 whenever hysteresis tier changes (`lodEvOrder++`) |
| `PacingPhaseChangedEvent` | `PacingAndResponse.hpp` | `128` | `previousPhase`, `newPhase` (`PacingPhase`), `pad` (`uint16_t`), `intensity01`, `phaseDurationSec` (`float`) | Emitted by `PacingDirector::tick()` on phase transition (`phaseDurationSec` = dwell in previous phase) |
| `PacingDirectiveEvent` | `PacingAndResponse.hpp` | `128` | `phase` (`PacingPhase`), `allowFlankEscalation`, `allowAmbientMenaceBark`, `pad` (`uint8_t`), `intensity01`, `patrolProximityBias`, `reinforcementCooldownMult`, `ambientMenaceCue01` (`float`) | Emitted every `PacingDirector::tick()` when `bus != nullptr` |
| `ContextualResponseEvent` | `PacingAndResponse.hpp` | `256` | `speakerId`, `ruleId`, `lineId`, `interruptedLineId` (`uint32_t`), `conceptKey` (`uint16_t`), `specificityScore` (`int16_t`), `priority`, `interruptedPrevious` (`uint8_t`), `nonVerbal` (`NonVerbalSignal`), `gazeKind` (`GazePointKind`), `gazeTargetPosM[3]` (`float`) | Emitted by `ContextualResponseDatabase::query()` on every matched bark |
| `AffordanceTriggeredEvent` | `EnvironmentalAffordances.hpp` | `256` | `agentId`, `affordanceId`, `sourceObjectId` (`uint32_t`), `kind` (`AffordanceKind`), `action` (`AffordanceActionIntent`), `pad` (`uint16_t`), `posM[3]` (`float`), `utilityScore` (`float`) | Emitted by caller / `emitAffordanceTriggeredEffect()` when agent executes tactical affordance |
| `AffordanceStateChangedEvent` | `EnvironmentalAffordances.hpp` | `256` | `affordanceId`, `sourceObjectId` (`uint32_t`), `kind` (`AffordanceKind`), `active` (`uint8_t`), `pad` (`uint16_t`), `intensity01`, `integrity01` (`float`) | Emitted by `consumeDestructionEvents()` on spawned rubble or weakened beam (`evOrder++`) |
| `ArenaDefectDetectedEvent` | `AiArenaHarness.hpp` | `256` | `encounterIndex`, `offendingAgentId`, `defectMask`, `detectedAtTick` (`uint32_t`), `encounterSeed` (`uint64_t`) | Emitted during sequential post-batch reduction for every encounter with `defectMask != kNone` (`evOrder++`) |
| `ArenaBatchCompletedEvent` | `AiArenaHarness.hpp` | `64` | `totalEncounters`, `totalDefectEncounters` (`uint32_t`), `playerWinRate01`, `meanTtkSec` (`float`), `totalSimTicks`, `replayDigest` (`uint64_t`) | Emitted once at the end of `AiArenaHarness::runBatch()` when `bus != nullptr` |

### 7.3 Global AI `htn::WorldState` Relation ID Allocation Map

Because `htn::WorldState` keys tuples by `uint16_t` relation ID and each AI subsystem calls `ws.retractMatching(rel, arity)` during sync, studios combining multiple AI subsystems in one `htn::WorldState` should enforce the following non-overlapping relation table:

| Subsystem | Relation Struct | Header Default IDs | Recommended Unified IDs | Arity & Exact Tuple Schema |
|---|---|---:|---:|---|
| **Perception** | `PerceptionHtnRelations` | `10..15` | `10..15` | `alertState(2)`, `primaryTarget(2)`, `targetLastKnown(4)`, `targetVelocity(4)`, `heardSound(4)`, `lineOfSight(3)` |
| **SquadDirector** | `SquadHtnRelations` | `20..23` | `20..23` | `assignedRole(2)`, `hasAttackToken(2)`, `flankSlot(3)`, `regroupOrder(2)` |
| **UtilityAdaptiveAI** | `UtilityHtnRelations` | `30..32` | `30..32` | `activeGoal(2)`, `actionScorePermille(3)`, `adaptationBias(3)` |
| **EnvironmentalAffordances** | `AffordanceHtnRelations` | `40..43` | `40..43` | `40: bestAffordance(4): (agentId, affordanceId, kind, utilityPermille)` / `41: affordanceAction(3): (agentId, actionIntent, affordanceId)` / `42: hazardWarning(3): (agentId, hazardKind, severityPermille)` / `43: worldAffordanceAt(4): (affordanceId, kind, encXCm, encYCm)` |
| **SocialMemory** | `SocialHtnRelations` | **`30..33` (COLLIDES w/ Utility!)** | **`50..53` (override!)** | `50: moraleState(2): (inhabitantId, MoraleState)` / `51: knownRumor(2): (inhabitantId, RumorTopic)` / `52: rumorResponse(2): (inhabitantId, responseFlagsMask)` / `53: simLodTier(2): (inhabitantId, SimLodTier)` |
| **SensoryCortex** | `CortexHtnRelations` | **`20..24` (COLLIDES w/ Squad!)** | **`60..64` (override!)** | `60: perceivesSource(4)`, `61: fusedHypothesis(4)`, `62: attentionBearing(4)`, `63: sensoryOverload(2)`, `64: avoidsChemical(2)` (see [Composable 5-Sense AI](Senses/ComposableFiveSensesAndCortex.md)) |

> **Centimeter Coordinate Encoding (`AffordanceHtnRelations::worldAffordanceAt`):** `encodeCoordCm(meters)` casts `int32_t(lround(meters * 100.0f))` to `uint32_t` (two's-complement bit pattern). HTN predicates reading `encXCm` / `encYCm` reconstruct meters via `float(static_cast<int32_t>(raw)) * 0.01f` (range `+/-21,474,836 m` at `1 cm` resolution).

### 7.4 `SocialPersonalityProfile` Calibration Presets & Rumor Hop Decay Table

`SocialMemoryWorld` supports up to **32 deduplicated shared `SocialPersonalityProfile` resources** (`48 B` each, 5-bit `profileIdx` packed inside `InhabitantSummary::profileAndSchedule`). Registering an identical profile returns the existing index via `std::memcmp`.

| Archetype Preset | `baseBravery01` | `moraleRecoveryScale` | `fearSens` / `griefSens` | `woundShock` / `allyFallenShock` | `rallyBoost` / `loyaltyWeight` | Effective Rout Threshold (`effRoutThresh`) | Effective Rally Threshold (`effRallyThresh`) |
|---|---:|---:|---:|---:|---:|---:|---:|
| **Default Guard (`SocialPersonalityProfile{}`)** | `0.55` | `1.00` | `1.00 / 1.00` | `0.22 / 0.30` | `0.40 / 0.70` | `0.241` | `0.480` |
| **Panicked Townsfolk (Tier-2/3 Citizen)** | `0.20` | `0.75` | `1.45 / 1.30` | `0.35 / 0.40` | `0.25 / 0.40` | `0.303` | `0.480` |
| **Harbor Watch Militia** | `0.45` | `0.95` | `1.10 / 1.00` | `0.25 / 0.32` | `0.38 / 0.65` | `0.259` | `0.480` |
| **Royal Guard Veteran** | `0.85` | `1.35` | `0.65 / 0.85` | `0.14 / 0.20` | `0.52 / 0.90` | `0.189` | `0.480` |
| **Fanatic Zealot / Boss Retinue** | `0.98` | `1.60` | `0.35 / 0.40` | `0.08 / 0.12` | `0.60 / 1.00` | `0.166` | `0.480` |

#### Physical Rumor Confidence & Spatial Bounds Calibration
- **Hop Attenuation (`rumor_hop_confidence_decay = 0.78`, `rumor_min_confidence = 0.15`, `rumor_max_hops = 4`):**
  - Firsthand witness (`hop 0`, `intensity = 0.92`): `conf = 0.920` (detail slot) / `0.920` (summary).
  - Hop 1 neighbor (`<= 12 m`): `conf = 0.920 * 0.78 = 0.718` (sets `isWitnessCarrier = true` since `1 < 4`).
  - Hop 2 neighbor: `conf = 0.718 * 0.78 = 0.560`.
  - Hop 3 neighbor: `conf = 0.560 * 0.78 = 0.437`.
  - Hop 4 neighbor: `conf = 0.437 * 0.78 = 0.341` (does NOT set `isWitnessCarrier`, because `hopCount + 1 == 4` reaches `rumor_max_hops`, stopping infinite gossip loops!).
- **Time Decay (`rumor_confidence_decay_per_sec = 0.008`):** A `0.92` firsthand rumor remains above `0.15` for `(0.92 - 0.15) / 0.008 = 96.25 seconds` before naturally expiring; a Hop-3 rumor (`0.437`) expires in `35.9 seconds`.
- **Decimeter Coordinate Bounds (`EpisodicEvent::posDm[3]`, `RumorPacket::originPosDm[3]`):** Stored as `int16_t` decimeters (`clamp(lround(m * 10), -32767, 32767)`), covering **`-3,276.7 m` to `+3,276.7 m`** (`6.55 km x 6.55 km`) at `10 cm` precision. Worlds larger than `+/-3.27 km` should rebase coordinates relative to the active district origin before calling `recordEpisodicEvent()`.

### 7.5 `AiArenaHarness` Data Structures & Built-In Scenario Reference

#### `ArenaAgentSimState` (`100 B` per Enemy) & `ArenaEncounterState`
Every enemy slot in `ArenaEncounterState` tracks kinematics, combat cooldowns, attack-token lease state, and all three per-agent defect-detector windows inline:

| Field Group | Fields & Types | Semantics |
|---|---|---|
| **Identity & Kinematics (`20 B`)** | `uint32_t agentId`, `float posX, posY, velX, velY` | 2D arena plane coordinates & velocity (`m`, `m/s`) |
| **Combat & Morale (`16 B`)** | `float hp, morale01, attackCooldownSec, tokenLeaseRemainingSec` | Built-in skirmish HP, morale (`0.78..0.96` init), cooldown, and `0.90 s` attack-token lease |
| **Stuck Detector (`12 B`)** | `float stuckAccumSec, stuckAnchorX, stuckAnchorY` | Resets when `hypot(pos - anchor) >= stuckMinDisplacementM` (`0.35 m`) or `wantsMove == 0` |
| **Oscillation Detector (`22 B`)** | `float oscWindowSec, oscAnchorX, oscAnchorY, prevDirX, prevDirY`, `uint16_t oscReversals` | Evaluates every `oscillationWindowSec` (`2.0 s`) for `>= 5` reversals with `< 0.65 m` net progress |
| **Rally Loop Detector (`6 B`)** | `float rallyWindowSec`, `uint16_t rallyFlips` | Counts `routing` transitions inside `retreatRallyWindowSec` (`4.0 s`) |
| **Flags (`4 B`)** | `uint8_t alive, wantsMove, routing, attackedThisTick` | Updated each tick by `stepBuiltinScenario()` or `ArenaCustomStepHook` |

#### Built-In `ArenaScenarioKind` Parameterization & `ArenaBatchReport` Metrics

| `ArenaScenarioKind` | Enum | Initial `pacingIntensity01` | Spawn Radius Ring | Boss / Unit Overrides | Typical Use Case |
|---|---:|---:|---|---|---|
| `SquadSkirmish` | `0` | `0.35` | `8.0 .. 15.0 m` | All enemies `enemyMaxHp` (`45.0`) | Standard flank + attack-token fairness & TTK balance sweeps |
| `StealthPatrol` | `1` | `0.12` | `8.0 .. 15.0 m` | Calm initial pacing state | Base harness for custom stealth-detection `ArenaCustomStepHook` |
| `BossDuel` | `2` | `0.35` | `7.5 .. 10.5 m` | Enemy 0 spawns with `3.0x enemyMaxHp` (`135.0`) | High-HP boss duel pacing, stamina/token stagger & long-fight stall checks |
| `MoraleRoutAndRally` | `3` | `0.35` | `8.0 .. 15.0 m` | Uses full rout (`<= 0.25`) / rally (`>= 0.50`) hysteresis loop | Stress-testing squad casualty morale cascade (`-0.16` per fallen ally) & rally recovery |

#### Complete `ArenaBatchReport` Telemetry Fields

| Category | Exact Fields in `ArenaBatchReport` | CI Gate Assertion Pattern |
|---|---|---|
| **Outcomes** | `totalEncounters`, `playerWins`, `aiWins`, `draws`, `timeouts`, `playerWinRate01`, `aiWinRate01` | Assert target difficulty band (e.g., `playerWinRate01 in [0.45, 0.70]`, `timeouts == 0`) |
| **TTK Distribution** | `meanTtkSec`, `p50TtkSec`, `p90TtkSec`, `minTtkSec`, `maxTtkSec` | Assert monotonic `min <= p50 <= p90 <= max` and target fight length (e.g., `p50 in [6 s, 14 s]`) |
| **Defect Counters** | `stuckCount`, `oscillatingCount`, `dogpileCount`, `pacingStallCount`, `brokenRallyCount`, `nonFiniteCount`, `totalDefectEncounters` | Hard zero-tolerance gate: `totalDefectEncounters == 0u` |
| **Throughput & Determinism** | `totalSimTicks`, `totalSimTimeSec`, `wallTimeSec`, `simulatedTicksPerSec`, `realtimeMultiplier`, `deterministicReplayDigest` | Assert `realtimeMultiplier > 1000.0` and `rep1T.deterministicReplayDigest == rep18T.deterministicReplayDigest` |

### 7.6 Numerical `PacingDirector` Encounter Curve & Genre Tuning Presets

Under the shipped defaults (`intensity_rise_rate = 1.40/s`, `intensity_decay_rate = 0.28/s`, `buildup = 0.22`, `peak = 0.72`, `sustain_enter = 1.2 s`, `sustain_min = 3.0 s`, `sustain_max = 10.0 s`, `relax_min = 5.0 s`, `relax_exit = 0.26`), a representative ambush skirmish traces the following bounded trajectory:

| Encounter Time | Telemetry Condition | `I_target` | Smoothed `intensity01` | Active `PacingPhase` | `patrolBias` | `reinfMult` | `allowFlank` / `allowBark` | Transition Reason |
|---:|---|---:|---:|---|---:|---:|---|---|
| `t = 0.0 s` | Quiet rain (`storm=0.3`, `dark=0.4`), no threats | `0.048` | `0.048` | `Calm` | `0.00` | `1.25x` | `false / false` | Baseline ambient |
| `t = 1.5 s` | 2 guards engage (`inCombat=1`, `exertion=0.45`, `nearMiss=0.8/s`) | `0.669` | `0.42` | `BuildUp` | `+0.35` | `1.00x` | `true / true` | `inCombat` & `I >= 0.22` |
| `t = 3.2 s` | Heavy duel (`hp=0.45`, `posture=0.75`, `exertion=0.85`, 3 threats) | `1.000` | `0.78` | `Peak` | `+0.15` | `0.90x` | `true / true` | `I >= 0.72`; `peakAccum` starts |
| `t = 4.4 s` | Sustained high pressure (`peakAccum = 1.2 s`, `I = 0.92 >= 0.648`) | `1.000` | `0.92` | `SustainPeak` | `+0.05` | `1.15x` | `true / false` | `peakAccum >= 1.2 s` (barks muted to keep audio clean) |
| `t = 7.4 s` | Player fatigued (`playerFatigue01 = 0.88 >= 0.85`) after `3.0 s` | `0.860` | `0.89` | `Relax` | `-0.45` | `2.25x` | `false / false` | `fatiguedOut && phaseTimer >= 3.0 s` |
| `t = 12.4 s` | Post-fight breather (`0` threats, `Relax` decay `0.28 * 1.45 = 0.406/s`) | `0.050` | `0.19` | `Calm` | `0.00` | `1.25x` | `false / false` | `phaseTimer >= 5.0 s && I <= 0.26` |

#### Genre-Specific `pacing_and_response_config.json` Override Profiles

| Profile | `intensity_rise_rate` / `decay_rate` | `buildup` / `peak` | `sustain_min` / `max` | `relax_min` / `max` | `relax_patrol_bias` / `reinf_mult` | Design Feel |
|---|---|---:|---:|---:|---:|---|
| **OrraMetal Default (Balanced Action-Stealth)** | `1.40 / 0.28` | `0.22 / 0.72` | `3.0 s / 10.0 s` | `5.0 s / 16.0 s` | `-0.45 / 2.25x` | Crisp ambush escalation with guaranteed 5 s breathers |
| **Stalker / Horror Tension (Slow Dread)** | `0.85 / 0.14` | `0.16 / 0.68` | `4.5 s / 12.0 s` | `8.0 s / 24.0 s` | `-0.65 / 3.50x` | Long lingering dread and wide stalking retreat windows |
| **High-Tempo Arena / Boss Rush** | `2.20 / 0.45` | `0.25 / 0.78` | `4.0 s / 14.0 s` | `3.0 s / 8.0 s` | `-0.20 / 1.50x` | Fast aggression waves with short tactical resets |

### 7.7 `ContextualResponseDatabase` Bloom Hash & Worked Multi-Query Walkthrough

`factKeyBloomBit(key)` maps any `uint16_t` fact key to one bit of a 64-bit mask via `uint64_t(1u) << ((uint32_t(key) * 37u) & 63u)`. Because `37` is coprime to `64`, consecutive standard fact keys `1..17` distribute cleanly with **zero collisions** across all 64 bits:

| `response_fact` Constant | Key ID | Bloom Bit `(key * 37) & 63` | Example Value Range |
|---|---:|---:|---|
| `kConcept` / `kSurfaceWet` / `kSurfaceKind` / `kLocationTag` | `1 / 2 / 3 / 4` | `37 / 10 / 47 / 20` | Concept / `0..1` / `1..5` / `1..4` |
| `kSpeakerBleeding` / `kSpeakerHealthPct` / `kWeatherRainPct` / `kDarknessPct` | `5 / 6 / 7 / 8` | `57 / 30 / 3 / 40` | `0..1` / `0..100` / `0..100` / `0..100` |
| `kPacingPhase` / `kAlertState` / `kMoraleState` / `kRumorTopic` | `9 / 10 / 11 / 12` | `13 / 50 / 23 / 60` | Enum codes (`0..15`) |
| `kTargetDistCm` / `kNearMissRecent` / `kPlayerExertionPct` / `kAlliesNearby` / `kHazardNearby` | `13 / 14 / 15 / 16 / 17` | `33 / 6 / 43 / 16 / 53` | Distance cm / `0..1` / `0..100` / count / `AffordanceKind` |

#### Worked 5-Step Query Trace (`kConceptSpotted = 10`, Speaker `77`)

Given compiled partition `conceptKey = 10` sorted descending by `specificityScore = criterionCount * 100 + specificityBonus`:
1. **Rule 404** (`wet + stairs + bleeding + archway`, `spec = 400`, `prio = 3`, `dur = 3.0 s`, `cd = 8.0 s`, `oncePerEncounter = true`, `interruptible = true`)
2. **Rule 200** (`wet + stairs`, `spec = 200`, `prio = 2`, `dur = 2.0 s`, `cd = 3.0 s`)
3. **Rule 911** (`nearMissRecent == 1`, `spec = 100`, `prio = 9`, `dur = 1.5 s`, `cd = 2.0 s`, `canInterrupt = true`)
4. **Rule 100** (generic fallback, `spec = 0`, `prio = 1`, `dur = 2.0 s`, `cd = 1.0 s`)

| Step | `simTimeSec` | Context Facts Changed | Winning `lineId` | `rulesScanned` | `SpeakerTrack` State After Query | Why |
|---:|---:|---|---:|---:|---|---|
| **1** | `10.0 s` | `wet=1, stairs, bleeding=1, archway` | **`404`** (`TouchWound`) | `1` (stops before `spec 200`) | `activeLine=404`, `ends=13.0`, `cd=14.5`, `prio=3` | Exact 4-crit match; marks `onceFiredBits_[idx]` |
| **2** | `10.5 s` | *(unchanged)* | *(none)* | all gated | Unchanged (`ends=13.0`) | Speaker busy (`10.5 < 13.0`) & no `canInterrupt` rule matches |
| **3** | `10.6 s` | `nearMissRecent=1` | **`911`** (`PointThreat`) | `3` (404/200 fail interrupt) | `activeLine=911`, `ends=12.1`, `prio=9`, `interrupted=404` | `canInterrupt && activeInterruptible && 9 > 3` succeeds |
| **4** | `20.0 s` | `nearMissRecent=0` | **`200`** (`HandHalt`) | `2` (404 once-suppressed) | `activeLine=200`, `ends=22.0`, `prio=2` | Rule 404 skipped via `isOnceFired()`; falls back cleanly to 200 |
| **5** | `30.0 s` | After `db.resetEncounter()` | **`404`** (`TouchWound`) | `1` | `activeLine=404`, `ends=33.0`, `prio=3` | `resetEncounter()` cleared `onceFiredBits_` and cooldowns |

### 7.8 Fixed-Point Quantization Precision & Bounds Matrix (All 4 Living-World Subsystems)

To keep structs cache-line packed without sacrificing gameplay fidelity, Living-World AI uses explicit fixed-point encodings with well-defined step sizes and ranges:

| Struct & Field | Storage Type | Formula (Encode / Decode) | Representable Range | Step Resolution | Overflow / Clamping Behavior |
|---|---|---|---:|---:|---|
| `InhabitantSummary::{morale,fear,bravery,grief,witnessConf}Q8` | `uint8_t` | `lround(clamp(v,0,1) * 255)` | `[0.0, 1.0]` | `0.00392` (`1/255`) | Clamped to `[0, 1]` before rounding |
| `InhabitantSummary::factionTrustQ7` | `int8_t` | `lround(v * 127)` | `[-1.0, +1.0]` | `0.00787` (`1/127`) | Clamped to `[-127, +127]` (symmetric) |
| `EpisodicEvent::posDm[3]`, `RumorPacket::originPosDm[3]` | `int16_t[3]` | `lround(m * 10)` | `[-3276.7, +3276.7] m` | `0.1 m` (`10 cm`) | Clamped to `[-32767, +32767]` |
| `EpisodicEvent::timestampDs` | `uint16_t` | `lround(fmod(t, 6553.0) * 10)` | `[0.0, 6553.0) s` | `0.1 s` | Wraps every `109.2 minutes` |
| `ResponseRule::{cooldown,groupCooldown,duration}Ds` | `uint16_t` | `lround(sec * 10)` | `[0.0, 6553.5] s` | `0.1 s` | Clamped to `[0, 65535]` |
| `ResponseRule::weightQ8` | `uint16_t` | `lround(weight * 256)` | `[0.0039, 255.996]` | `1/256` | Clamped to `[1, 65535]` (never zero) |
| `AffordanceRecord::dirQ15[3]` | `int16_t[3]` | `lround(unitDir * 32767)` | `[-1.0, +1.0]` | `3.05e-5` | Normalized first; falls back to `(1, 0, 0)` |
| `AffordanceRecord::massKgQ4` | `uint16_t` | `lround(kg * 16)` | `[0.0, 4095.94] kg` | `0.0625 kg` | Clamped to `[0, 65535]` |
| `AffordanceRecord::frictionQ15` | `uint16_t` | `lround(mu * 32767)` | `[0.0, 2.00003]` | `3.05e-5` | Clamped to `[0, 65535]` |
| `AffordanceHtnRelations::worldAffordanceAt` (`encodeCoordCm`) | `uint32_t` | `uint32_t(int32_t(lround(m * 100)))` | `[-2.14e7, +2.14e7] m` | `0.01 m` (`1 cm`) | Two's-complement bit cast to `uint32_t` |

---

## 8. M5 Max 18-Core Benchmarks, Memory Charts & UE 5.9 Comparison

All figures below are verified directly from `OrraMetal/tests/LivingWorldAiTest.cpp` (Suites 1–7) executed on Apple Silicon M5 Max (18 cores) with global `operator new` instrumentation asserting **`0` steady-state heap allocations** across every hot path.

### 8.1 Verified Memory Footprint vs. UE 5.9 (`24.0x` to `37.6x` Smaller)

```mermaid
xychart-beta
    title "Memory Reduction Factor vs UE 5.9 (Higher is Better, Minimum Gate = 20x)"
    x-axis ["Offscreen NPC (32 B)", "Active NPC (512 B)", "Response Rule 3-Crit (76 B)", "Systemic Affordance (68 B)"]
    y-axis "Smaller Than UE 5.9 (x)" 0 --> 42
    bar [32.0, 24.0, 26.9, 37.6]
```

### 8.2 10,000-Inhabitant A-Life World Memory Breakdown (`465.7 KiB` Total vs. `1,024 KiB` Budget)

```mermaid
xychart-beta
    title "10,000-NPC + 256 Active SocialMemoryWorld RAM Breakdown (KiB)"
    x-axis ["InhabitantSummary (20 B x 10K)", "ActiveDetailPool (480 B x 256)", "SoA XYZ Positions (12 B x 10K)", "Hash & Active Lists", "desiredTiers (1 B x 10K)", "Struct + Profiles + FreeStack"]
    y-axis "KiB" 0 --> 210
    bar [195.3, 120.0, 117.2, 18.0, 9.8, 6.5]
```

### 8.3 Complete M5 Max 18-Core Verification Matrix (`LivingWorldAiTest.cpp`)

| Suite | Workload Tested | Measured Result (M5 Max 18C) | Steady-State Allocs | Determinism & Negative Controls |
|---|---|---|---:|---|
| **1. Strict Mirrored Configs** | Load 4/4 JSON configs + 3 malformed payloads | `4/4` load clean; rejects bad `schema_version`, unknown key, non-monotonic LOD radii | Setup only | `SchemaVersionMismatch`, `UnknownKey`, `RangeViolation` verified |
| **2. SocialMemory & 10K A-Life** | 10,000 NPCs on `1 km x 1 km` grid + 256 active rings, 100-tick benchmark | **`0.090 ms/tick`** (`< 0.50 ms` gate), **`465.7 KiB`** RAM (`< 1 MiB`) | **0** (tick, promote, HTN sync) | `1T == 18T` bitwise `memcmp` on all 10,000 summaries; zero-telepathy & cross-faction negative controls pass |
| **3. Pacing & Contextual Barks** | 5-phase pacing cycle + 204-rule / 20-concept DB query (`wet stairs + bleeding + archway`) | Exact 404 match (`<= 3` rules scanned), `40 B/rule` header, interrupt 911 -> fallback 200 -> reset 404 | **0** (`query()`) | Duplicate suppression, priority interrupt, once-per-encounter & `resetEncounter()` verified |
| **4. Environmental Affordances** | Live `MaterialTraits` + `DebrisDetached` + `StructureBreached` + Storm + 128-query parallel batch | **`68 B/affordance`** (`37.6x` < UE 5.9); NEON + spatial hash + HTN export | **0** (batch & HTN export) | `1T == 18T` bitwise batch match; no-shock negative control prevents false hazard flee |
| **5. Headless AiArenaHarness** | 128 seeded `SquadSkirmish` encounters across 18 cores + 5 fault injections + custom hook | **`77.83M ticks/s`** (`> 1,000x` real-time), `64 B/outcome` | **0** (`runBatch()`) | `1T == 18T` bitwise `deterministicReplayDigest`; `5/5` injected defects caught at `100%` rate |
| **6. Opt-In Entity Traits & Effects** | 100 plain props + 4 single-trait entities + chained `fx::Effect` | `0` traits on props; strict isolation across all 4 traits | Setup only | Zero forced coupling proven across `SocialMemory`, `DynamicResponse`, `Affordance`, `Arena` |
| **7. UE 5.9 Memory Proof** | Exact `static_assert` & runtime ratio proof across all 4 subsystems | `32.0x` off-screen, `24.0x` active, `26.9x` rule, `37.6x` affordance | **0** | Every subsystem exceeds the `>= 20.0x` memory reduction gate |

---

## 9. Troubleshooting, Edge Cases & Verified Header-vs-Config Audit

### 9.1 Operational Troubleshooting Guide

| Symptom | Root Cause | Verified Fix |
|---|---|---|
| **Utility goals disappear after calling `social.syncToHtnWorldState(ws)`** | Both `SocialHtnRelations::moraleState` (`30..33`) and `UtilityHtnRelations::activeGoal` (`30..32`) default to relation ID `30u`. `retractMatching(30, 2)` wipes the other system's facts. | Pass explicit disjoint relation IDs: e.g., `SocialHtnRelations{50u, 51u, 52u, 53u}` (keeping `Perception 10..15`, `Squad 20..23`, `Utility 30..32`, `Affordance 40..43`, `Social 50..53`). |
| **Tier-2 / Tier-3 NPC stays stuck in `MoraleState::Rallying` forever** | In `SocialMemoryWorld::tick()` (lines 1380–1384), NPCs without an `ActiveNpcSocialDetail` slot (`detailPoolIdx == kNoDetailSlot`) pass a fresh stack-local `fallbackTimer = 0.0f` every tick, so `rallyTimer` cannot accumulate across ticks unless `rallyHoldSec <= dtSec`. | Either promote rallying squads to Tier-0/1 before expecting multi-second rally hold, set `rally_hold_sec = 0.0` for statistical-only simulations, or track rally completion when players enter Tier-1 (`<= 85 m`). |
| **Rumor propagation stops working in ultra-dense crowds (> 2,048 NPCs within 200 m)** | `SocialMemoryWorld` sizes `activeTierList_` and `hashNext_` to `min(maxInhabitants, max(2048u, maxActiveDetailedNpcs * 4u))` and `carrierList_` to `min(activeListCap, max(512u, maxActiveDetailedNpcs * 2u))`. Inhabitants beyond `hashNext_.size()` are omitted from the Phase-3 spatial hash. | Raise `max_active_detailed_npcs` in `social_memory_config.json` (e.g., `1024` raises `activeListCap` to `4,096` and `carrierList_` to `2,048`) or tighten `tier2_radius_m` so dense districts stay within cap. |
| **Inserting > 32 facts into `ResponseQueryContext` silently returns `false`** | `PacingAndResponseConfig::max_query_facts` is NOT automatically applied by `ContextualResponseDatabase`; `ResponseQueryContext::maxFacts` defaults to `kMaxQueryFacts` (`32`). | Call `ctx.configure(cfg)` or `ctx.reserveFacts(limit)` once during setup before populating `> 32` facts. |
| **`ContextualResponseDatabase::query()` always returns `matched = false`** | `addRule()` clears `compiled_ = false`, and `query()` early-returns empty if `!compiled_`. | Call `db.compile()` once after adding all rules (and after any runtime rule additions). |
| **Raising `storm_shelter_rain_threshold` above `0.45` still triggers `ClaimRainShelter` at `0.45`** | `AffordanceWeatherState::fromWeatherEvent()` hard-codes `stormActive = (ev.stormActive != 0u \|\| ev.rainIntensity >= 0.45f)` (line 390), and `RainShelterOverhang` checks `q.weather.stormActive \|\| rain >= cfg_.stormShelterRainThreshold`. | When using a custom `storm_shelter_rain_threshold > 0.45`, construct `AffordanceWeatherState` directly or override `weather.stormActive = (ev.stormActive != 0u)` instead of relying on the `0.45f` fallback in `fromWeatherEvent()`. |
| **Lifted `max_episodic_events_per_npc > 16` or `max_rumors_per_carrier > 4` appears truncated at 16 / 4** | Caller is inspecting `detailOf(slot)->ring.slots` or `detailOf(slot)->rumors` directly instead of using the sideband-aware accessors. | Always iterate via `episodicEventCount(slot)` / `episodicEventAt(slot, i)` and `carrierRumorCount(slot)` / `carrierRumorAt(slot, i)`. |
| **`ContextualResponseDatabase::query()` latency rises when `max_tracked_speakers` is raised to `65,536`** | `findOrAcquireSpeaker()` performs a linear scan over `speakers_` (`O(maxTrackedSpeakers)`). | Size `max_tracked_speakers` to the realistic active vocal cast (typically `64–512` speakers; idle speakers are automatically evicted by oldest `speechEndsAtSec`). |

### 9.2 Verified Header-vs-Config Audit Discrepancies

The following subtle code-vs-config behaviors were verified directly against the live headers and JSON files on disk:

1. **`SocialMemory.hpp` (lines 932–939) — Fixed `60.0f` Stride Reference:** `tickStatisticalDynamicsRange()` computes LOD modulo strides via `std::lround(60.0f / cfg_.tierXUpdateHz)`. Calling `tick()` at a non-60 Hz simulation rate shifts the actual update frequency proportionally, though `effDt = dtSec * float(stride)` preserves accurate per-second morale/fear/grief/rumor integration.
2. **`SocialMemory.hpp` (lines 327, 411–413) — Reserved Struct Fields:** `SocialPersonalityProfile::abstractWalkSpeedMps` (`1.35f`), `ActiveNpcSocialDetail::lastRumorEmitTimeSec` (`-100.0f`), and `ActiveNpcSocialDetail::rumorEmittedMask` (`0u`) are declared and maintained in POD structs for caller-side off-screen schedule movement and bark emit throttling; `SocialMemoryWorld::tick()` does not itself mutate positions or gate Phase-3 relays on `lastRumorEmitTimeSec`.
3. **`PacingAndResponse.hpp` (line 340 & lines 725/753) — `playerHiding` & Default `groupCooldown`:** `PacingTelemetrySample::playerHiding` is stored for caller telemetry inspection and is not yet weighted inside `computeTargetIntensity()`. Additionally, `ResponseRule::groupCooldownDs` initializes to `20u` (`2.0 s`), whereas `ResponseRuleDesc::groupCooldownSec` defaults to `1.5f` (`15u` ds)—`addRule()` always overwrites the rule from `ResponseRuleDesc`.
4. **`EnvironmentalAffordances.hpp` (lines 300, 390, 842) — Reserved `cooldownDs`, Hard-Coded Storm Fallback & Static Records:** `AffordanceRecord::cooldownDs` (`0u`) is reserved for caller cooldown tracking (`markConsumed()` uses `kFlagConsumed`). `AffordanceWeatherState::fromWeatherEvent()` hard-codes `0.45f` for `stormActive` (matching the default `storm_shelter_rain_threshold`, but overriding custom thresholds `> 0.45`). `consumeDestructionEvents()` scans `records_` linearly on `StructureBreachedEvent`, and consumed records remain in place until registry rebuild.
5. **`AiArenaHarness.hpp` (lines 156, 396–398, 513–518, 966–969) — `defaultArenaRadiusM`, Built-In Morale Constants & `memoryFootprintBytes()`:** `AiArenaHarnessConfig::default_arena_radius_m` (`24.0`) is validated and exposed via `config()` for caller/custom-hook boundaries, while built-in `initEncounterState()` spawns enemies at `7.5..15.0 m` rings directly. Built-in `stepBuiltinScenario()` uses standalone morale hysteresis (`0.25` rout / `0.50` rally) without including `SocialMemory.hpp`, and `memoryFootprintBytes()` omits `workerScratch_` capacity (which is only allocated when `max_agents_per_encounter > 16` or `dogpileWindowTicks > 64`).
