# OrraMetal AI Choreography: Universal Triggers, NPC Paths, Theatrical Blocking & Encounter Auditing

> **Scope:** Authoritative architectural, memory, mathematical, configuration, and C++20/JSON integration reference for `OrraMetal/Engine/AI/Choreography/` (`engine::ai::choreography`).
> **Headers Covered:** [`UniversalTriggerSystem.hpp`](../../../AI/Choreography/UniversalTriggerSystem.hpp) · [`NpcPathAndBlockingSystem.hpp`](../../../AI/Choreography/NpcPathAndBlockingSystem.hpp) · [`EncounterChoreographer.hpp`](../../../AI/Choreography/EncounterChoreographer.hpp) · [`EncounterTemplatesAndAuditor.hpp`](../../../AI/Choreography/EncounterTemplatesAndAuditor.hpp)
> **Configs Covered:** `Engine/Config/AI/Choreography/{universal_trigger_system,npc_path_and_blocking_system,encounter_choreographer,encounter_templates_and_auditor}_config.json`
> **Presets Covered:** `Engine/Presets/Subsystems/Choreography/{StealthPatrol_BranchingSenses,BossArena_MultiPhaseBlocking,EscortCompanion_ElasticFormation,LivingTown_TimedRoutines}`
> **Verification Suite:** [`OrraMetal/tests/NpcChoreographyAndTriggersTest.cpp`](../../../../tests/NpcChoreographyAndTriggersTest.cpp) (8 suites)
> **Target Hardware Baseline:** Apple Silicon M5 Max (18-core deterministic `allCoreTeam()`), macOS, C++20

---

## Table of Contents

1. [Executive Overview, Opt-In Composition & Memory Efficiency vs UE 5.9](#1-executive-overview-opt-in-composition--memory-efficiency-vs-ue-59)
2. [System Architecture & Cross-Engine Dataflow](#2-system-architecture--cross-engine-dataflow)
3. [Data Model, Flat-Pool Topology & Exact Byte-Offset Layouts](#3-data-model-flat-pool-topology--exact-byte-offset-layouts)
4. [Universal Trigger System (`UniversalTriggerSystem.hpp`)](#4-universal-trigger-system-universaltriggersystemhpp)
5. [NPC Pathing, Theatrical Blocking & Group Staging (`NpcPathAndBlockingSystem.hpp`)](#5-npc-pathing-theatrical-blocking--group-staging-npcpathandblockingsystemhpp)
6. [Encounter Choreographer, Graceful Interruption, Paired Beats & JSON Parity (`EncounterChoreographer.hpp`)](#6-encounter-choreographer-graceful-interruption-paired-beats--json-parity-encounterchoreographerhpp)
7. [Codex Blueprint Factories & Cook-Time Static Auditor (`EncounterTemplatesAndAuditor.hpp`)](#7-codex-blueprint-factories--cook-time-static-auditor-encountertemplatesandauditorhpp)
8. [Complete Annotated Configuration Reference & Shipped Presets](#8-complete-annotated-configuration-reference--shipped-presets)
9. [Compilable End-to-End C++20 Production Recipes](#9-compilable-end-to-end-c20-production-recipes)
10. [Determinism (`1T == 18T`), Zero-Alloc Guarantees, API Catalog & Troubleshooting Runbook](#10-determinism-1t--18t-zero-alloc-guarantees-api-catalog--troubleshooting-runbook)

---

## 1. Executive Overview, Opt-In Composition & Memory Efficiency vs UE 5.9

Traditional AAA engines scatter encounter choreography across five incompatible, UObject-heavy runtimes: Blueprint trigger volumes, Sequencer level tracks, Smart Object claim graphs, StateTree / Behavior Tree phase switches, and separate formation or escort scripts. The result is pointer-chasing stalls, nondeterministic tick ordering, silent signal typos that ship deadlocked encounters, and **8–12 KB of heap overhead per choreographed NPC**.

`engine::ai::choreography` replaces that entire patchwork with a **four-header, flat-pool, zero-allocation, bit-exact 18-core choreography engine** that composes cleanly on top of OrraMetal's 5-Sense Perception (`engine::ai::senses`), Tactical AI (`engine::ai`), EventBus (`engine::events`), Navigation, Character Psychology, Crowds, and Audio systems:

| Header | Primary Responsibility | Key Runtime Type(s) | Opt-In Footprint |
| :--- | :--- | :--- | :--- |
| `UniversalTriggerSystem.hpp` | 39 condition kinds (spatial, predictive intercept, 5-sense, camera, psychology/ToM, music beat, combat/world, blackboard, signals), 5 combinators, Schmitt hysteresis, sustained duration, hierarchical phase statecharts, 18 actions, trace ring & Mermaid/DOT export | `TriggerWorld`, `TriggerBuilder`, `FiredActionBuffer`, `ChoreographyTraceRecorder` | `0 B` unattached; `64 B/rule` + `24 B` runtime + `136 B/cond` + `48 B/action` |
| `NpcPathAndBlockingSystem.hpp` | Catmull-Rom spline paths, deterministic weighted branching, `PathRouteCallback` nav hook, dwell & signal-gated holds, 6 dynamic relative blocking marks, synced multi-actor beats, 8 elastic formations with narrow-corridor collapse, doorway yield etiquette, walk-and-talk rubber-band pacing, bounding overwatch, environmental path costs, `LocomotionWarpHint` | `NpcPathAndBlockingSystem`, `NpcPathBuilder`, `ChoreographyActorState`, `LocomotionWarpHint` | `0 B` unattached; **`176 B`** `ChoreographyActorState` + `32 B` `PerActorStepEvent` |
| `EncounterChoreographer.hpp` | Unified runtime facade, bounded trigger-signal cascade loop (`maxCascadeDepth`), 5 graceful interruption policies & dynamic ally role reassignment, 3 multi-actor paired beats, `EventBus` bridge, strict RFC 8259 JSON encounter loader with bit-exact C++ parity | `EncounterChoreographer`, `ChoreographyBundleConfig`, `EncounterStepInput`, `PairedBeatRuntime` | **`269 B/actor`** combined (`176 + 32 + 56 + 1 + 4 B`) |
| `EncounterTemplatesAndAuditor.hpp` | 5 ready-to-drop blueprint factories (Walk-and-Talk, Bounding Overwatch, Changing of the Guard, Predictive Stealth Ambush, Multi-Phase Boss) + cook-time static encounter auditor catching 5 bug classes | `auditEncounterChoreography`, `EncounterAuditReport`, `create*` factories | `0 B` runtime (author/cook-time only) |

### Opt-In Zero-Overhead Composition (`0 B` Unattached)

Choreography is **100% opt-in**. Entities that do not participate in staged encounters, patrols, formations, or theatrical blocking are never registered in `NpcPathAndBlockingSystem` and allocate **`0 B`** across all four headers:

- **Background / crowd entities** (`GpuMassiveCrowdSim`) incur `0 B` of choreography state until promoted to hero-tier actors and spawned via `EncounterChoreographer::spawnActor()`.
- **External entities** (such as the player avatar or destructible props) do not even require a `ChoreographyActorState` slot; they are passed per tick as lightweight read-only `std::span<const SpatialEntitySnapshot>` views (`56 B` stack/scratch structs) in `EncounterStepInput::externalEntities`.
- **EventBus coupling** is optional (`enable_event_bus_bridge = true`, or pass `eventBus = nullptr` to `step()`), and **Trace Recording** defaults to `enable_trace_recording = false` so steady-state encounters pay zero ring-buffer writes unless explicitly enabled for debugging or cook-time inspection.

### Memory & Throughput Scorecard vs Unreal Engine 5.9

Exact per-actor memory measured directly by `EncounterChoreographer::memoryBytesPerActor()` and enforced by `NpcChoreographyAndTriggersTest.cpp` (`sizeof(ChoreographyActorState) <= 192 B` and `memoryBytesPerActor() < 350 B`):

| Metric | OrraMetal `engine::ai::choreography` | Unreal Engine 5.9 Equivalent Stack (Level Sequence + StateTree + SmartObject + EQS + TriggerBox) | Reduction / Speedup |
| :--- | :--- | :--- | :--- |
| **Core Per-Actor State** | **`176 B`** (`ChoreographyActorState`, trivially copyable) | `~4,600 B` (`AAIController` + `UStateTreeComponent` + `USmartObjectUserComponent` + `UPathFollowingComponent`) | **26.1x smaller** |
| **Total Per-Actor Choreography Budget** | **`269 B/actor`** (`176 + 32 + 56 + 1 + 4 B`) | `~9,800 B/actor` (incl. Blackboard UObject, Sequencer binding proxy, EQS query state, collision overlap array) | **36.4x smaller** |
| **1,024 Active Choreographed NPCs** | **`269.0 KB`** (fits inside L2 cache on M5 Max!) | `~9.8 MB` (scattered heap pointers, L2/L3 thrashing) | **36.4x smaller** |
| **Trigger Rule + Runtime Footprint** | **`88 B/rule`** (`64 B` `RuleStorage` + `24 B` `RuleRuntimeState`) | `~2,400 B` (`ATriggerBox` Actor + `UBoxComponent` + Blueprint delegate graph) | **27.3x smaller** |
| **Steady-State Heap Allocations (60 ticks, 1,024 actors, 256 triggers)** | **`0` allocs** (verified via global `operator new` hook on 1T & 18T) | `120–900` allocs/frame (`TArray` resizes, `FOverlapInfo`, `FStateTreeEvent` queues) | **Infinity (0 allocs)** |
| **Parallel Determinism** | **Bit-exact `1T == 18T`** (`std::memcmp == 0` across all 1,024 `ChoreographyActorState`s) | Main-thread GameThread bound for Level Sequence / StateTree / Blueprint triggers | **Bit-exact 18-core** |
| **Cook-Time Deadlock & Cycle Verification** | Built-in `auditEncounterChoreography()` catches all 5 static defect classes | Manual playtesting (no static signal-graph / barrier-deadlock / zero-cooldown cycle checker) | **Compile/cook-time safe** |

```mermaid
xychart-beta
    title "Per-Actor Choreography Memory Footprint (Bytes, Lower is Better)"
    x-axis ["ActorState", "StepEvent", "SpatialSnap", "Policy+Slot", "OrraMetal Total", "UE5.9 Stack (KBx100)"]
    y-axis "Bytes per Actor (capped view; UE5.9 = 9,800 B)" 0 --> 1200
    bar [176, 32, 56, 5, 269, 1200]
```

> **Chart Note:** In the comparison above, Unreal Engine 5.9's full choreography stack (`~9,800 B/actor`) exceeds the `1,200 B` axis ceiling by **8.2x** (`36.4x` larger than OrraMetal's verified `269 B/actor` total). Keeping `1,024` active actors inside `269 KB` guarantees contiguous cache-line streaming across M5 Max's 18 cores.

```mermaid
xychart-beta
    title "1,024 Actors + 256 Triggers Tick Budget on M5 Max (Microseconds/Tick, Lower is Better)"
    x-axis ["OrraMetal 18T", "OrraMetal 1T", "120Hz Budget (8.3ms)", "UE5.9 GameThread Est."]
    y-axis "Microseconds per Tick" 0 --> 4500
    bar [48, 290, 833, 4200]
```

> **Chart Note:** `120 Hz` full-frame budget is `8,333 µs` (shown at `10%` AI slice = `833 µs`). Because `TriggerWorld::step` and `NpcPathAndBlockingSystem::step` dispatch flat POD spans over `allCoreTeam().parallelForDeterministic()` once `nRules >= 64` or `nActors >= 64`, 1,024 simultaneous actors + 256 active triggers consume a tiny fraction of a single millisecond on M5 Max while guaranteeing bit-identical output to 1-thread execution.

---

## 2. System Architecture & Cross-Engine Dataflow

### Pattern & Primitive Selection Decision Tree

```mermaid
flowchart TD
    Start["Encounter Authoring Requirement"] --> Q1{"Event-driven condition or phase transition?"}
    Q1 -- "Yes" --> T1["UniversalTriggerSystem (TriggerBuilder)"]
    Q1 -- "No" --> Q2{"Multi-actor coordinated staging?"}

    T1 --> T2{"Analog noisy signal (suspicion / dB / stress)?"}
    T2 -- "Yes" --> T3["Enable Schmitt Hysteresis + sustainedFor()"]
    T2 -- "No" --> T4{"Ordered temporal chain or beat-locked?"}
    T4 -- "Yes" --> T5["orderedSequence(maxGapSec) or whenOnMusicBeat()"]
    T4 -- "No" --> T6["AllOf / AnyOf / NoneOf / AtLeastKOfN + inPhase()"]

    Q2 -- "Single NPC patrol / route" --> P1["NpcPathBuilder (Loop / PingPong / WeightedBranching + Spline)"]
    Q2 -- "Single NPC exact spot / cover / silhouette" --> P2["BlockingMark (makeStatic or makeRelative)"]
    Q2 -- "2+ NPCs arrive & launch simultaneously" --> P3["SyncedBlockingBeatDesc (+ optional off-screen guard)"]
    Q2 -- "Squad marching through varying widths" --> P4["FormationGroupDesc (Wedge / Echelon / Ring -> auto Column)"]
    Q2 -- "Companion leading player with dialogue" --> P5["WalkAndTalkDesc (rubber-band gait + stop look-back)"]
    Q2 -- "Two fireteams leapfrogging cover" --> P6["BoundingOverwatchDesc (Suppressing <-> Bounding swap)"]
    Q2 -- "Lockstep 2-3 NPC physical ritual" --> P7["PairedBeatDesc (CarryHeavy / GuardHandover / DragAlly)"]

    P1 --> Audit["auditEncounterChoreography() Cook-Time CI Gate"]
    P2 --> Audit
    P3 --> Audit
    P4 --> Audit
    P5 --> Audit
    P6 --> Audit
    P7 --> Audit
    T3 --> Audit
    T5 --> Audit
    T6 --> Audit
```

### Cross-Engine Composition Pipeline

```mermaid
flowchart LR
    subgraph Inputs["Upstream Engine Producers (Read-Only Spans)"]
        Senses["AI/Senses (SensoryObservation, Sound/Scent/Touch/Taste)"]
        CharAI["AI/Character (Emotion, Stress, ToM, Exertion, AlertState)"]
        Combat["Combat / Physics (Health, Damage, BrokenPart, PropDestroyed)"]
        WorldEnv["World / Camera / AudioClock (Weather, ToD, Frustum, MusicBPM)"]
    end

    subgraph Choreo["engine::ai::choreography (EncounterChoreographer)"]
        AutoInt["1. Auto-Interruption & Role Reassignment"]
        Trig["2. TriggerWorld::step (0..maxCascadeDepth-1, 18T parallel)"]
        ActApp["3. applyFiredActions() (Paths, Marks, Phases, Signals, Cues)"]
        PathSys["4. NpcPathAndBlockingSystem::step (Pre -> 18T Kin -> Post)"]
        Paired["5. stepPairedBeats() (Carry / Handover / Drag)"]
        PostTrig["6. Zero-dt Post-Arrival Trigger Pass"]
    end

    subgraph Outputs["Downstream Engine Consumers"]
        Loco["LocomotionWarping (LocomotionWarpHint, Gait, Posture, Gesture)"]
        Nav["NavMeshWorld / VolumetricNav (PathRouteCallback + EnvCost)"]
        EventBus["engine::events::EventBus (Cue / Signal / Alert Rings)"]
        AudioCam["Audio / Camera / Dialogue (Cues, PacingFactor, CameraZones)"]
    end

    Senses --> Trig
    CharAI --> AutoInt
    CharAI --> Trig
    Combat --> Trig
    WorldEnv --> Trig
    WorldEnv --> PathSys

    AutoInt --> Trig
    Trig --> ActApp
    ActApp --> PathSys
    PathSys --> Paired
    Paired --> PostTrig
    PostTrig -. "deferredSignals_ (next tick)" .-> Trig

    PathSys --> Loco
    Nav <--> PathSys
    ActApp --> EventBus
    PostTrig --> EventBus
    EventBus --> AudioCam
    PathSys --> AudioCam
```

### Single-Tick 7-Stage Execution Sequence (`EncounterChoreographer::stepBatchParallel`)

```mermaid
sequenceDiagram
    participant Game as Game / Sim Tick
    participant EC as EncounterChoreographer
    participant TW as TriggerWorld
    participant PB as NpcPathAndBlockingSystem
    participant Pool as allCoreTeam (18T)
    participant Bus as engine::events::EventBus

    Game->>EC: stepBatchParallel(dtSec, EncounterStepInput, threads, bus)
    EC->>EC: Stage 1: Scan actorPerception (fallen || healthRatio <= 0) -> notifyActorInterrupted()
    EC->>EC: Stage 2: Build zero-alloc spatialScratch_ (externalEntities + pathing_.actors())
    EC->>EC: Stage 3: Merge input.signals + deferredSignals_ -> currentSignals_ & pathing_.notifySignal()

    loop Stage 4: Cascade depth = 0 .. maxCascadeDepth - 1
        EC->>TW: step(depth==0 ? dtSec : 0.0f, evalCtx, firedActions_, threads)
        alt nRules >= parallelMinTriggers && threads != 1
            TW->>Pool: parallelForDeterministic(nRules, evaluateRule)
            Pool-->>TW: Disjoint ruleStates_ & condStates_ updated
        else Single-thread fast path
            TW->>TW: Evaluate rules 0..nRules-1 sequentially
        end
        TW->>TW: Deterministic reduction in sortedRuleOrder_ (priority DESC, ruleIdx ASC)
        TW-->>EC: firedActions_ span
        EC->>EC: applyFiredActions() -> mutate pathing_, push nextCascadeSignals_, publish EventBus
        Note over EC: Break immediately if nextCascadeSignals_.empty()
    end

    EC->>PB: Stage 5: pathing_.step(dtSec, input.staging, threads)
    PB->>PB: Pass 5a (Pre): resolve dynamic marks, formations, walk-and-talk, overwatch
    alt nActors >= parallelMinActors && threads != 1
        PB->>Pool: parallelForDeterministic(nActors, stepActorKinematics)
        Pool-->>PB: Disjoint actors_[i] & perActorEvents_[i] updated
    else Single-thread fast path
        PB->>PB: stepActorKinematics(0..nActors-1)
    end
    PB->>PB: Pass 5c (Post): collect arrivals/signals in slot order, doorway etiquette, synced beats, overwatch swap

    EC->>EC: Stage 6: stepPairedBeats(dtSec) (CarryHeavy / GuardHandover / DragAlly)

    opt Stage 7: waypointArrivals || markArrivals || emittedSignals non-empty
        EC->>TW: step(0.0f, postCtx [evaluateSpatialEdges=false], firedActions_, threads)
        EC->>EC: applyFiredActions() -> push remaining cascade signals to deferredSignals_
        EC->>Bus: tryPublish ChoreographyCueEvent / SignalEvent / AlertEvent
    end
```

---

## 3. Data Model, Flat-Pool Topology & Exact Byte-Offset Layouts

### Complete 4-Header Class Diagram

```mermaid
classDiagram
    class EncounterChoreographer {
        -EncounterChoreographerConfig cfg_
        -TriggerWorld triggers_
        -NpcPathAndBlockingSystem pathing_
        -FiredActionBuffer firedActions_
        -vector~SpatialEntitySnapshot~ spatialScratch_
        -vector~ActorResumeSnapshot~ resumeSnapshots_
        -vector~RoleReassignmentRecord~ reassignments_
        -vector~PairedBeatRuntime~ pairedBeats_
        +configure(bundle)
        +spawnActor(desc) uint32_t
        +notifyActorInterrupted(actorId, policy, fallback) bool
        +resumeActorChoreography(actorId) bool
        +prepareForExecution()
        +step(dtSec, input, eventBus)
        +stepBatchParallel(dtSec, input, threads, eventBus)
        +loadEncounterFromJson(jsonText, sourcePath) ConfigResult
        +memoryBytesPerActor() size_t
    }

    class TriggerWorld {
        -UniversalTriggerSystemConfig cfg_
        -vector~RuleStorage~ rules_
        -vector~RuleRuntimeState~ ruleStates_
        -vector~TriggerCondition~ conditions_
        -vector~ConditionRuntimeState~ condStates_
        -vector~TriggerAction~ actions_
        -vector~OccupancyEntry~ occupancyPool_
        -vector~PhaseDefinition~ phases_
        -ChoreographyTraceRecorder trace_
        +addTrigger(desc) uint32_t
        +registerPhase(phaseId, parentId, name) uint32_t
        +setInitialPhase(phase)
        +prepareForExecution()
        +step(dtSec, ctx, outFired, threads)
        +exportMermaidStateDiagram() string
        +exportMermaidFlowchart() string
        +exportDotGraph() string
    }

    class NpcPathAndBlockingSystem {
        -NpcPathAndBlockingConfig cfg_
        -vector~FlatPath~ paths_
        -vector~FlatWaypoint~ waypoints_
        -vector~WaypointBranch~ branches_
        -vector~BlockingMark~ marks_
        -vector~ResolvedMark~ resolvedMarks_
        -vector~SyncedBeatRuntime~ syncedBeats_
        -vector~FormationGroupRuntime~ formations_
        -vector~WalkAndTalkRuntime~ walkAndTalks_
        -vector~BoundingOverwatchRuntime~ overwatchGroups_
        -vector~ChoreographyActorState~ actors_
        +addPath(path) uint32_t
        +addBlockingMark(mark) uint32_t
        +addSyncedBeat(desc) uint32_t
        +addFormation(desc) uint32_t
        +addWalkAndTalk(desc) uint32_t
        +addBoundingOverwatch(desc) uint32_t
        +registerActor(...) uint32_t
        +reassignBeatActor(beatIdx, oldId, newId) bool
        +step(dtSec, staging, threads)
    }

    class TriggerBuilder {
        +inPhase(EncounterPhaseId) TriggerBuilder&
        +allOf() / anyOf() / noneOf() / orderedSequence(gap) / atLeastKOfN(k)
        +whenEnterVolume(...) / whenProjectedEnterVolume(...)
        +whenSightSpotted(...) / whenSoundHeard(...) / whenSuspicionAbove(...)
        +withHysteresis(rise, fall) / sustainedFor(sec)
        +withDebounce(sec) / withCooldown(sec) / oneShot() / latched(bool)
        +thenTransitionPhase(...) / thenStartPath(...) / thenMoveToBlockingMark(...)
        +build() TriggerRuleDesc
    }

    class NpcPathBuilder {
        +loop() / pingPong() / linearOneShot() / weightedBranching(seed)
        +useSpline(bool) / useNavRoute(bool)
        +addWaypoint(posCm, gait, dwellSec, gesture)
        +withArrivalRadius(cm) / withEmitSignal(name) / withWaitForSignal(name)
        +withBranch(targetKnotIdx, weight)
        +build() NpcMovementPath
    }

    class EncounterAuditReport {
        +vector~EncounterAuditIssue~ issues
        +uint32_t errorCount
        +uint32_t warningCount
        +passed() bool
        +hasKind(AuditIssueKind) bool
        +countKind(AuditIssueKind) uint32_t
    }

    EncounterChoreographer *-- TriggerWorld : owns
    EncounterChoreographer *-- NpcPathAndBlockingSystem : owns
    TriggerBuilder ..> TriggerWorld : builds TriggerRuleDesc
    NpcPathBuilder ..> NpcPathAndBlockingSystem : builds NpcMovementPath
    EncounterChoreographer ..> EncounterAuditReport : audited by auditEncounterChoreography()
```

### Flat-Pool Index-Offset Storage Schema

Every dynamic list inside `TriggerWorld` and `NpcPathAndBlockingSystem` is flattened into contiguous POD arrays indexed by `(offset, count)` pairs. Zero `std::vector` nesting occurs on the hot path, ensuring cache-prefetchable scans and zero pointer chasing:

```mermaid
erDiagram
    RULE_STORAGE ||--o{ TRIGGER_CONDITION : "condOffset..condOffset+condCount"
    RULE_STORAGE ||--o{ TRIGGER_ACTION : "actionOffset..actionOffset+actionCount"
    RULE_STORAGE ||--|| RULE_RUNTIME_STATE : "parallel index r"
    TRIGGER_CONDITION ||--|| CONDITION_RUNTIME_STATE : "parallel index c"
    CONDITION_RUNTIME_STATE ||--o{ OCCUPANCY_ENTRY : "occOffset..occOffset+occCap"
    PHASE_DEFINITION ||--o{ TRIGGER_ACTION : "onEnterOffset / onExitOffset"

    FLAT_PATH ||--o{ FLAT_WAYPOINT : "wpOffset..wpOffset+wpCount"
    FLAT_WAYPOINT ||--o{ WAYPOINT_BRANCH : "branchOffset..branchOffset+branchCount"
    SYNCED_BEAT_RUNTIME ||--o{ SYNCED_BEAT_ASSIGNMENT : "assignOffset..assignOffset+assignCount"
    FORMATION_GROUP_RUNTIME ||--o{ FORMATION_MEMBER_RUNTIME : "memberOffset..memberOffset+memberCount"
    BOUNDING_OVERWATCH_RUNTIME ||--o{ OVERWATCH_ACTOR_IDS : "teamAOffset / teamBOffset"
    BOUNDING_OVERWATCH_RUNTIME ||--o{ OVERWATCH_COVER_POS : "coverOffset..coverOffset+coverCount"
    CHOREOGRAPHY_ACTOR_STATE ||--|| PER_ACTOR_STEP_EVENT : "parallel slot index i"
```

### Exact Byte-Offset ASCII Layouts (arm64 / Apple Silicon ABI)

All offsets below are verified directly against struct declarations in `NpcPathAndBlockingSystem.hpp`, `UniversalTriggerSystem.hpp`, and `EncounterChoreographer.hpp`.

#### 1. `ChoreographyActorState` — `176 B` (`0xB0`, `alignof = 8`, `static_assert(sizeof <= 192)`, trivially copyable)

```text
Offset  Size  Field                     Type / Semantics
------  ----  ------------------------  ----------------------------------------------------------
0x00       4  actorId                   uint32_t  External actor identifier (1-based)
0x04       4  groupId                   uint32_t  Formation / overwatch / walk-and-talk group ID
0x08      12  posCm[3]                  float[3]  Current world position (cm)
0x14      12  velCmps[3]                float[3]  Current linear velocity (cm/s)
0x20      12  desiredTargetCm[3]        float[3]  Active kinematic goal point (cm)
0x2C      12  gazeTargetCm[3]           float[3]  Head/eye look-at target (valid if kFlagHasGaze)
0x38       4  yawRad                    float     Current facing yaw (rad)
0x3C       4  desiredYawRad             float     Target facing yaw (rad)
0x40       4  speedCmps                 float     Current scalar ground/3D speed (cm/s)
0x44       4  gaitSpeedScale            float     Path/formation/rubber-band speed multiplier
0x48       8  activePathHash            uint64_t  FNV-1a hash of assigned FlatPath (0 = none)
0x50       8  activeMarkHash            uint64_t  FNV-1a hash of assigned BlockingMark (0 = none)
0x58       8  waitingSignalHash         uint64_t  FNV-1a hash blocking waypoint progress (0 = none)
0x60       4  activePathIdx             uint32_t  Index into paths_ (kInvalidIndex = none)
0x64       4  currentKnotIdx            uint32_t  Current target waypoint knot index
0x68       4  activeBeatIdx             uint32_t  Index into syncedBeats_ (kInvalidIndex = none)
0x6C       4  activeMarkIdx             uint32_t  Index into marks_/resolvedMarks_ (kInvalidIndex)
0x70       4  dwellRemainingSec         float     Countdown timer while kFlagDwelling is set
0x74       4  splineT                   float     Catmull-Rom curve progress parameter
0x78       4  scanPhaseSec              float     Oscillator phase for FacingMode::ScanArc
0x7C       4  gestureTimerSec           float     Remaining timed gesture duration (s)
0x80       4  shoulderTurnRad           float     Doorway etiquette torso turn angle (rad)
0x84       4  yieldTimerSec             float     Remaining doorway yield hold duration (s)
0x88       4  brakingAlpha01            float     [0..1] anticipatory braking blend inside 150 cm
0x8C       4  distToGoalCm              float     Euclidean distance to active waypoint/mark (cm)
0x90       4  dialoguePacingFactor      float     Walk-and-talk pacing scalar (0 = paused, 1 = nom)
0x94       4  corridorWidthCm           float     Local corridor width (<=220 cm enables doorway)
0x98       4  rngStep                   uint32_t  Monotonic counter for SplitMix64 branching
0x9C       2  flags                     uint16_t  11-bit state mask (see bitfield table below)
0x9E       2  squadId                   uint16_t  Squad membership for alerts & role reassignment
0xA0       2  factionId                 uint16_t  Faction index [0..31] (maps to factionBit)
0xA2       1  mode                      uint8_t   ActorChoreoMode (0..7)
0xA3       1  gait                      uint8_t   MovementGait (0..8)
0xA4       1  posture                   uint8_t   BlockingPosture (0..6)
0xA5       1  gesture                   uint8_t   NpcGesture (0..13)
0xA6       1  facingMode                uint8_t   FacingMode (0..3)
0xA7       1  alertState                uint8_t   engine::ai::AlertState
0xA8       1  socialRank                uint8_t   0=Civilian, 1=Guard, 2=Officer, 3=Commander
0xA9       1  roleTag                   uint8_t   Role affinity tag for ReassignVacatedRoleToAlly
0xAA       1  overwatchTeam             uint8_t   0=none, 1=Fireteam A, 2=Fireteam B
0xAB       1  overwatchRole             uint8_t   OverwatchRole (0..3)
0xAC       1  suggestedPlantFoot        uint8_t   PlantFootHint (0=Auto, 1=Left, 2=Right)
0xAD       1  warpWindowActive          uint8_t   1 when distToGoalCm <= brakingDistanceCm
0xAE       2  <tail padding>            uint8_t[2] Struct alignment to 8 B -> Total = 176 B (0xB0)
```

**`ChoreographyActorState::flags` (`uint16_t` @ `0x9C`) Bit Layout:**

| Bit | Constant | Mask | Meaning |
| :-: | :--- | :--- | :--- |
| 0 | `kFlagActive` | `0x0001` | Actor slot active and stepped |
| 1 | `kFlagPingPongRev` | `0x0002` | `PathPlaybackMode::PingPong` currently traversing backward |
| 2 | `kFlagDwelling` | `0x0004` | Holding at waypoint while `dwellRemainingSec > 0` |
| 3 | `kFlagWaitingSignal` | `0x0008` | Held indefinitely at waypoint until `waitingSignalHash` arrives |
| 4 | `kFlagAtMark` | `0x0010` | Inside blocking mark `arrivalToleranceCm` |
| 5 | `kFlagInPosition` | `0x0020` | Within formation slot tolerance |
| 6 | `kFlagHasGaze` | `0x0040` | `gazeTargetCm` is valid for head/eye look-at |
| 7 | `kFlagPathCompleted` | `0x0080` | `LinearOneShot` path reached terminal knot |
| 8 | `kFlagYielding` | `0x0100` | Executing doorway etiquette sidestep + shoulder turn |
| 9 | `kFlagIncapacitated` | `0x0200` | Downed/fallen; excluded from ally reassignment and movement |
| 10 | `kFlagWaitingOffScreen` | `0x0400` | Gated by `requireOffScreenEntry` until outside player frustum |

#### 2. Per-Actor Auxiliary Structs (`PerActorStepEvent` = `32 B`, `SpatialEntitySnapshot` = `56 B`, `LocomotionWarpHint` = `20 B`)

```text
PerActorStepEvent (32 B, alignof = 8, trivially copyable):
0x00: [arrivedWaypoint:1B][arrivedMark:1B][pad:2B] | 0x04: [arrivedKnotIdx:4B]
0x08: [arrivedPathHash:8B]                         | 0x10: [arrivedMarkHash:8B]
0x18: [emittedSignalHash:8B]                       -> Total = 32 B (0x20)

SpatialEntitySnapshot (56 B, alignof = 4, trivially copyable):
0x00: [entityId:4B][factionBit:4B][tagMask:4B][posture:1B][pad:3B]
0x10: [posCm[3]:12B]         | 0x1C: [velCmps[3]:12B]
0x28: [forwardDir[3]:12B]    | 0x34: [speedCmps:4B] -> Total = 56 B (0x38)

LocomotionWarpHint (20 B, alignof = 4, trivially copyable):
0x00: [distToGoalCm:4B][brakingAlpha01:4B][desiredArrivalYawRad:4B][projectedStopTimeSec:4B]
0x10: [suggestedPlantFoot:1B][warpWindowActive:1B][pad:2B] -> Total = 20 B (0x14)

Total EncounterChoreographer::memoryBytesPerActor():
  176 B (ChoreographyActorState) + 32 B (PerActorStepEvent)
+  56 B (SpatialEntitySnapshot)  +  1 B (InterruptionPolicy) + 4 B (actorIdToSlot_) = 269 B/actor
```

#### 3. Trigger Flat-Pool Structs (`RuleStorage` = `64 B`, `RuleRuntimeState` = `24 B`, `ConditionRuntimeState` = `28 B`, `TriggerAction` = `48 B`)

```text
TriggerWorld::RuleStorage (64 B, alignof = 8 — exactly 2 rules per 128 B M5 Max cache line):
0x00: [ruleHash:8B]
0x08: [scopePhaseId:4B][condOffset:4B][condCount:4B][actionOffset:4B]
0x18: [actionCount:4B][rearmCondIdx:4B]
0x20: [combinator:1B][latchState:1B][rearmResetsFireCount:1B][enabled:1B]
0x24: [minK:4B][priority:4B][maxFireCount:4B]
0x30: [maxGapSec:4B][debounceSec:4B][cooldownSec:4B][tail pad:4B] -> Total = 64 B (0x40)

TriggerWorld::RuleRuntimeState (24 B, alignof = 4):
0x00: [debounceAccumSec:4B][cooldownRemainingSec:4B][seqStepElapsedSec:4B]
0x0C: [seqProgress:4B][fireCount:4B]
0x14: [latched:1B][firedThisStep:1B][skippedInactivePhase:1B][pad:1B] -> Total = 24 B (0x18)

TriggerWorld::ConditionRuntimeState (28 B, alignof = 4):
0x00: [timerSec:4B][sustainedSec:4B][lastAnalogValue:4B]
0x0C: [occOffset:4B][occCount:4B][occCap:4B]
0x18: [hysteresisLatched:1B][prevRawTrue:1B][hysteresisChanged:1B][lastEvalTrue:1B] -> Total = 28 B (0x1C)

TriggerCondition (136 B, alignof = 8):
0x00: [kind:1B][compareOp:1B][useHysteresis:1B][flags:1B][pad:4B]
0x08: [targetHash:8B]
0x10: [actorId:4B][targetId:4B][auxUint:4B]
0x1C: [param0:4B][param1:4B][param2:4B][riseThreshold:4B][fallThreshold:4B][sustainedDurationSec:4B]
0x34: [SpatialVolume volume: 56 B (shape+pad[3], center[3], halfExt[3], fwd[3], rad, halfH, halfCone, yaw)]
0x6C: [SpatialEntityFilter filter: 24 B (entityId, factionMask, tagMask, postureMask+pad[3], minSpd, maxSpd)]
0x84: [tail pad:4B] -> Total = 136 B (0x88)

TriggerAction (48 B, alignof = 8):
0x00: [kind:1B][pad:3B][targetActorId:4B][targetHash:8B]
0x10: [paramUint0:4B][paramInt0:4B][paramInt1:4B][paramFloat0:4B][paramFloat1:4B]
0x24: [posCm[3]:12B] -> Total = 48 B (0x30)
```

#### 4. Waypoints, Interruption Snapshots, Paired Beats & Trace Entries

```text
NpcPathAndBlockingSystem::FlatWaypoint (88 B, alignof = 8):
0x00: [posCm[3]:12B][arrivalRadiusCm:4B][fixedYawRad:4B][lookAtPointCm[3]:12B]
0x20: [scanArcDeg:4B][dwellSec:4B][dwellJitterSec:4B][pad:4B]
0x30: [smartObjectId:8B][emitSignalHash:8B][waitForSignalHash:8B]
0x48: [branchOffset:4B][branchCount:4B][gait:1B][facingMode:1B][gesture:1B][pad:1B][tail pad:4B] -> 88 B

ActorResumeSnapshot (32 B, alignof = 8):
0x00: [actorId:4B][pad:4B][savedPathHash:8B][savedMarkHash:8B]
0x18: [savedKnotIdx:4B][savedMode:1B][policy:1B][active:1B][pad:1B] -> Total = 32 B (0x20)

PairedBeatRuntime (72 B, alignof = 8):
0x00: [beatHash:8B][kind:1B][phase:1B][active:1B][completed:1B][actorAId:4B]
0x10: [actorBId:4B][coverAllyActorId:4B][targetMarkHash:8B]
0x20: [offDutyPathHash:8B][emitOnCompleteSignalHash:8B]
0x30: [destinationCm:12B][pairSpacingCm:4B][handoverDurationSec:4B][phaseTimerSec:4B] -> Total = 72 B (0x48)

ChoreographyTraceEntry (32 B, alignof = 8, trivially copyable):
0x00: [simTimeSec:4B][analogValue:4B][ruleOrPhaseHash:8B]
0x10: [phaseId:4B][conditionOrActionIdx:4B][actorId:4B]
0x1C: [eventKind:1B][conditionKind:1B][actionKind:1B][stateBit:1B] -> Total = 32 B (0x20)
```

#### 5. Cross-System EventBus Payloads, Perception/Camera Inputs & Group Runtimes

```text
ChoreographyCueEvent (48 B, alignof = 8, kRingCapacity = 512, trivially copyable):
0x00: [cueHash:8B][ruleHash:8B]
0x10: [actorId:4B][targetId:4B][posCm[3]:12B][param0:4B][param1:4B][flags:4B] -> Total = 48 B (0x30)

ChoreographySignalEvent (24 B, alignof = 8, kRingCapacity = 512, trivially copyable):
0x00: [signalHash:8B][sourceHash:8B][actorId:4B][payloadFloat:4B] -> Total = 24 B (0x18)

ChoreographyAlertEvent (28 B, alignof = 4, kRingCapacity = 256, trivially copyable):
0x00: [squadId:4B][sourceActorId:4B][alertPosCm[3]:12B][suspicionBoost:4B]
0x18: [alertState:1B][pad[3]:3B] -> Total = 28 B (0x1C)

ActorPerceptionSnapshot (44 B, alignof = 4, trivially copyable):
0x00: [actorId:4B][suspicion01:4B][healthRatio:4B][damageTakenFrame:4B]
0x10: [stress01:4B][reserveOrStamina01:4B][emotionIntensity01:4B][offScreenDurationSec:4B]
0x20: [emotionId:4B][alertState:1B][postureBroken:1B][fallen:1B][inPlayerFrustum:1B]
0x28: [unawareOfPlayer:1B][pad[3]:3B] -> Total = 44 B (0x2C)

CameraFrustumSnapshot (68 B, alignof = 4):
0x00: [posCm[3]:12B][forwardDir[3]:12B][rightDir[3]:12B][upDir[3]:12B]
0x30: [horizHalfFovRad:4B][vertHalfFovRad:4B][nearCm:4B][farCm:4B][valid:1B][pad:3B] -> 68 B (0x44)

SyncedBeatRuntime (48 B, alignof = 8):
0x00: [beatHash:8B][releaseSignalHash:8B][emitOnReadySignalHash:8B][nextBeatHash:8B]
0x20: [assignOffset:4B][assignCount:4B][active:1B][completed:1B][releaseSignalReceived:1B][requireOffScreenEntry:1B]
0x2C: [tail pad:4B] -> Total = 48 B (0x30)

FormationGroupRuntime (44 B, alignof = 4):
0x00: [groupId:4B][leaderActorId:4B][leaderSlotIdx:4B]
0x0C: [preset:1B][effectivePreset:1B][allInPosition:1B][active:1B]
0x10: [spacingCm:4B][catchUpSpeedScale:4B][slowDownBandCm:4B][narrowCorridorThresholdCm:4B][corridorWidthCm:4B]
0x24: [memberOffset:4B][memberCount:4B] -> Total = 44 B (0x2C)

WalkAndTalkRuntime (44 B, alignof = 4):
0x00: [pairId:4B][companionActorId:4B][companionSlotIdx:4B][guidePathIdx:4B][guideKnotIdx:4B]
0x14: [desiredLeadCm:4B][maxAheadCm:4B][catchUpBehindCm:4B][playerStopPauseSec:4B][dialoguePacingFactor:4B]
0x28: [active:1B][waitingForPlayer:1B][pad[2]:2B] -> Total = 44 B (0x2C)

BoundingOverwatchRuntime (52 B, alignof = 4):
0x00: [groupId:4B][teamAOffset:4B][teamACount:4B][teamBOffset:4B][teamBCount:4B]
0x14: [coverOffset:4B][coverCount:4B][currentTier:4B][swapCount:4B][objectivePosCm:12B]
0x30: [boundGait:1B][teamASuppressing:1B][active:1B][pad:1B] -> Total = 52 B (0x34)
```

---

## 4. Universal Trigger System (`UniversalTriggerSystem.hpp`)

### Condition Hysteresis, Sustained Accumulator & Rule Latch/Cooldown Statechart

Noisy gameplay quantities (suspicion `0.0..1.0`, acoustic SPL in dB, stress, weather rain intensity) routinely oscillate around a single threshold, causing state thrashing in naive trigger systems. `TriggerWorld` solves this at two orthogonal layers: **per-condition Schmitt-trigger hysteresis + sustained duration**, followed by **per-rule combinator + debounce + latch/rearm + cooldown + `maxFireCount`**.

```mermaid
stateDiagram-v2
    state "Per-Condition Signal Conditioning" as CondLayer {
        [*] --> RawEval
        RawEval --> HystOff : "useHysteresis == 1 (initial)"
        RawEval --> DirectGate : "useHysteresis == 0"

        state HystOff {
            [*] --> BelowRise
            BelowRise --> BelowRise : "analog < riseThreshold"
        }
        HystOff --> HystOn : "analog >= riseThreshold (hysteresisChanged=1)"
        HystOn --> HystOn : "analog > fallThreshold (suppress chatter!)"
        HystOn --> HystOff : "analog <= fallThreshold (hysteresisChanged=2)"

        HystOn --> SustCheck : "gatedTrue = true"
        HystOff --> SustReset : "gatedTrue = false"
        DirectGate --> SustCheck : "rawTrue == true"
        DirectGate --> SustReset : "rawTrue == false"

        SustReset --> CondFalse : "sustainedSec = 0"
        SustCheck --> CondFalse : "sustainedSec += dt < sustainedDurationSec"
        SustCheck --> CondTrue : "sustainedSec >= sustainedDurationSec"
    }

    state "Per-Rule Combinator & Firing Gate" as RuleLayer {
        [*] --> IdleArmed
        IdleArmed --> SequenceStep : "OrderedSequence: cond[seqProgress] true"
        SequenceStep --> IdleArmed : "seqStepElapsedSec > maxGapSec (timeout reset)"
        SequenceStep --> Debouncing : "seqProgress == condCount"

        IdleArmed --> Debouncing : "AllOf / AnyOf / NoneOf / AtLeastKOfN true"
        Debouncing --> IdleArmed : "combinedTrue drops before debounceSec"
        Debouncing --> Fired : "debounceAccumSec >= debounceSec"

        Fired --> Exhausted : "maxFireCount > 0 && fireCount >= maxFireCount"
        Fired --> Latched : "latchState == 1"
        Fired --> Cooldown : "cooldownSec > 0 && latchState == 0"
        Fired --> IdleArmed : "cooldownSec == 0 && latchState == 0"

        Latched --> IdleArmed : "rearmCondition true OR (!hasRearm && !combinedTrue)"
        Exhausted --> IdleArmed : "rearmCondition true && rearmResetsFireCount == 1"
        Cooldown --> IdleArmed : "cooldownRemainingSec <= 0"
    }

    CondLayer --> RuleLayer : "condStates_[c].lastEvalTrue"
```

#### OrderedSequence Semantics (`TriggerCombinator::OrderedSequence`)
- Advances **at most one step per tick** (`seqProgress++`) when `cond[seqProgress]` evaluates true.
- Prevents out-of-order firing (`B` before `A` is rejected, as verified in `NpcChoreographyAndTriggersTest.cpp` Suite 2).
- Tracks `seqStepElapsedSec` between steps; if `seqStepElapsedSec > maxGapSec` (default `5.0 s`), `seqProgress` resets to `0`.
- Upon completing `seqProgress == condCount`, emits `combinedTrue = true` and resets `seqProgress = 0` for the next cycle (subject to latch/cooldown/oneShot).

#### Worked Numerical Walkthrough: Schmitt Hysteresis Chatter Suppression
Consider a `SuspicionAbove` rule configured with `.withHysteresis(0.65f, 0.30f).latched(true)` fed a noisy suspicion signal across 7 consecutive steps (exact sequence verified in Test Suite 2):

| Step | `suspicion01` | Prev `hysteresisLatched` | Threshold Comparison | New `hysteresisLatched` | `hysteresisChanged` | Rule Fires? |
| :-: | :-: | :-: | :--- | :-: | :-: | :-: |
| 0 | `0.70` | `0` | `0.70 >= 0.65` (`riseThreshold`) | `1` | `1` (`HysteresisRise`) | **Yes (1st fire)** |
| 1 | `0.45` | `1` | `0.45 > 0.30` (inside deadband) | `1` | `0` | No (latched) |
| 2 | `0.72` | `1` | `0.72 > 0.30` (remains latched) | `1` | `0` | No (chatter blocked!) |
| 3 | `0.35` | `1` | `0.35 > 0.30` (still above fall) | `1` | `0` | No (chatter blocked!) |
| 4 | `0.78` | `1` | `0.78 > 0.30` (still latched) | `1` | `0` | No (chatter blocked!) |
| 5 | `0.20` | `1` | `0.20 <= 0.30` (`fallThreshold`) | `0` | `2` (`HysteresisFall`) | No (auto-unlatches rule) |
| 6 | `0.70` | `0` | `0.70 >= 0.65` (`riseThreshold`) | `1` | `1` (`HysteresisRise`) | **Yes (clean re-fire)** |

Across 4 noisy crossings of `0.50`, the trigger fires **exactly once** until suspicion genuinely drops to `<= 0.30`.

#### Worked Numerical Walkthrough: Predictive Swept Intercept (`ProjectedEnterVolumeWithinSec`)
Given `courtyard = SpatialVolume::makeBox({500, 0, 0}, {100, 100, 100})` (spanning `x ∈ [400, 600]`) and a player at `p = (250, 0, 0)` moving `v = (+300, 0, 0) cm/s` with `horizonSec = 1.0 s`:
- `containsPoint(p)` returns `false` (`|250 - 500| = 250 > 100`), so `EnterVolume` does **not** fire.
- Local slab along X: `ox = -250`, `vx = 300` → `t1 = (-100 - (-250)) / 300 = 0.50 s`, `t2 = (100 - (-250)) / 300 = 1.167 s`.
- Intersecting `[t1, t2]` with `[0.0, 1.0]` gives `[0.50, 1.00]` (`tMin <= tMax`) → `sweptIntercept()` returns **`true` with `outTtiSec = 0.50 s`**, launching the ambush windup half a second **before** the player touches the courtyard boundary.

### Complete Reference: All 39 `TriggerConditionKind` Values

| Category | ID | `TriggerConditionKind` | Primary Fields & Thresholds | `TriggerBuilder` Fluent Helper |
| :--- | :-: | :--- | :--- | :--- |
| **Spatial & Predictive** | `0` | `EnterVolume` | `volume`, `filter`; edge-triggered via `occupancyPool_` | `.whenEnterVolume(vol, filter)` |
| | `1` | `ExitVolume` | `volume`, `filter`; fires when previously tracked entity leaves | `.whenExitVolume(vol, filter)` |
| | `2` | `StayInVolume` | `volume`, `filter`, `param1 = minStaySec`; fires once `staySec >= minStaySec` | `.whenStayInVolume(vol, minStaySec, filter)` |
| | `3` | `ProjectedEnterVolumeWithinSec` | `volume`, `filter`, `param0 = horizonSec`; calls `volume.sweptIntercept()` (fires BEFORE crossing!) | `.whenProjectedEnterVolume(vol, horizonSec, filter)` |
| | `4` | `VelocityAbove` | `filter`, `param0 = minSpeedCmps`; analog = max matching `speedCmps` | `.whenVelocityAbove(speedCmps, filter)` |
| | `5` | `VelocityBelow` | `filter`, `param0 = maxSpeedCmps`; analog = matching `speedCmps` | `.whenVelocityBelow(speedCmps, filter)` |
| **5-Sense & Perception** | `10` | `SightSpotted` | `actorId` (0=any), `param0 = minConfidence` (default `0.45`), reads `sensoryObservations` (`SenseModality::Sight`) | `.whenSightSpotted(minConf, actorId)` |
| | `11` | `SoundHeard` | `actorId`, `param0 = minDb` (default `42.0`), `auxUint = SensoryTag` (0=any), reads `soundStimuli` | `.whenSoundHeard(minDb, tag, actorId)` |
| | `12` | `ScentDetected` | `actorId`, `param0 = minConc` (default `0.15`), `auxUint = SensoryTag`, reads `scentStimuli` | `.whenScentDetected(tag, minConc, actorId)` |
| | `13` | `TouchContact` | `actorId`, `param0 = minForceN` (default `15.0`), `auxUint = touchTag`, reads `touchStimuli` | `.whenTouchContact(minForceN, actorId, tag)` |
| | `14` | `TasteDetected` | `actorId`, `param0 = minConc`, `auxUint = chemTag`, reads `tasteStimuli` | `.whenTasteDetected(tag, minConc, actorId)` |
| | `15` | `SuspicionAbove` | `actorId`, `param0 = threshold01` (default `0.50`), reads `actorPerception.suspicion01` | `.whenSuspicionAbove(thresh01, actorId)` |
| | `16` | `AlertStateEquals` | `actorId`, `auxUint = AlertState`, `flags bit 0 = atLeast` (`>=` vs `==`) | `.whenAlertStateEquals(state, actorId, atLeast)` |
| **Camera & Visibility** | `20` | `InPlayerFrustum` | `actorId`, `param1 = maxDistCm`, `flags bit 1 = requireLOS`; checks `actorPerception.inPlayerFrustum` or `camera.containsPoint()` | `.whenInPlayerFrustum(actorId, maxDistCm)` |
| | `21` | `OffScreenForSec` | `actorId`, `param0 = minOffScreenSec`; reads `actorPerception.offScreenDurationSec` | `.whenOffScreenFor(actorId, minSec)` |
| | `22` | `CameraDistanceRange` | `actorId`, `param0 = minDistCm`, `param1 = maxDistCm`; computes `camera.distanceTo(entity.posCm)` | `.whenCameraDistanceRange(actorId, minCm, maxCm)` |
| **Psychology, Exertion & ToM** | `25` | `EmotionEquals` | `actorId`, `auxUint = emotionId`, `param0 = minIntensity01` | `.whenEmotionEquals(emotionId, minInt, actorId)` |
| | `26` | `StressAbove` | `actorId`, `param0 = minStress01` | `.whenStressAbove(minStress, actorId)` |
| | `27` | `TargetExhausted` | `actorId`, `param0 = maxReserve01`; true when `reserveOrStamina01 <= param0` | `.whenTargetExhausted(maxReserve, actorId)` |
| | `28` | `TargetLookingAway` | `actorId` (observer), `targetId` (subject), `param0 = minAngleDeg`; compares `subject.forwardDir` vs vector to observer | `.whenTargetLookingAway(observerId, targetId, angleDeg)` |
| | `29` | `TargetUnawareOfActor` | `actorId`, `targetId`; true when `actorPerception.unawareOfPlayer != 0` | `.whenTargetUnawareOfActor(actorId, targetId)` |
| **Timed & Musical Beat Grid** | `30` | `AfterDelaySec` | `param0 = delaySec`; accumulates `condState.timerSec += dt` | `.whenAfterDelay(delaySec)` |
| | `31` | `PeriodicIntervalSec` | `param0 = intervalSec`; wraps `timerSec -= intervalSec` on fire | `.whenPeriodicInterval(intervalSec)` |
| | `32` | `WorldTimeOfDayWindow` | `param0 = startHour`, `param1 = endHour`; handles midnight wrap (`start > end`, e.g., `22.0..5.0`) | `.whenWorldTimeOfDay(startH, endH)` |
| | `33` | `CountdownElapsed` | `targetHash = hashId(name)`; fires on `CountdownSlot::elapsedPulse` started via `startCountdown()` | `.whenCountdownElapsed(name)` |
| | `34` | `OnMusicBeatQuantized` | `param0 = beatSubdivision` (e.g., `1.0` quarter, `4.0` bar), `param1 = toleranceSec` (default `0.06`); aligns `musicClockSec` to `60 / musicBpm * subdivision` | `.whenOnMusicBeat(subdivision, tolSec)` |
| **EventBus, Combat, World & Blackboard** | `40` | `EventBusTypeFired` | `targetHash = eventTypeHash`; matches `ctx.firedEventTypeIds` | `.whenEventBusTypeFired(typeHash)` |
| | `41` | `HealthBelowRatio` | `actorId`, `param0 = ratio01`; true when `healthRatio <= param0` | `.whenHealthBelow(ratio01, actorId)` |
| | `42` | `DamageTakenAbove` | `actorId`, `param0 = minDmg`; true when `damageTakenFrame >= param0` | `.whenDamageTakenAbove(minDmg, actorId)` |
| | `43` | `PartBroken` | `actorId`, `targetId = partId` (0=any); matches `ctx.brokenParts` | `.whenPartBroken(partId, actorId)` |
| | `44` | `PostureBroken` | `actorId`; true when `actorPerception.postureBroken != 0` | `.whenPostureBroken(actorId)` |
| | `45` | `EntityFallen` | `actorId`; true when `actorPerception.fallen != 0` | `.whenEntityFallen(actorId)` |
| | `46` | `PropDestroyed` | `targetHash = propHash`; matches `ctx.destroyedProps` | `.whenPropDestroyed(propHash)` |
| | `47` | `WeatherCondition` | `param0 = minRain01`, `param1 = maxTempK` (0=ignore), `param2 = minWindMps` | `.whenWeather(minRain, maxTempK, minWind)` |
| | `48` | `BlackboardCompare` | `targetHash = hashId(key)`, `compareOp` (`Lt/Le/Eq/Ne/Ge/Gt`), `param0 = rhs` | `.whenBlackboard(key, op, rhs)` |
| **Scripted, Choreography & Graph** | `50` | `ScriptedSignal` | `targetHash = hashId(sig)`; matches `ctx.activeSignals` or `pendingSignals_` | `.whenSignal(signalName)` |
| | `51` | `WaypointReached` | `targetHash = pathHash`, `targetId = knotIdx`, `actorId`; matches `ctx.waypointArrivals` | `.whenWaypointReached(pathName, knotIdx, actorId)` |
| | `52` | `BlockingMarkReached` | `targetHash = markHash`, `actorId`; matches `ctx.blockingMarkArrivals` | `.whenBlockingMarkReached(markName, actorId)` |
| | `53` | `FormationInPosition` | `targetId = groupId`; matches `ctx.formationsInPosition` | `.whenFormationInPosition(groupId)` |
| | `54` | `NodeGraphBooleanOutput` | `targetId = outputSlotIdx`, `auxUint = expectedBool` (`0` or `1`); reads `ctx.nodeGraphBooleans` | `.whenNodeGraphBool(slotIdx, expected)` |

### Spatial Volumes (`VolumeShape`) & Predictive Velocity-Extrapolated Intercept

`SpatialVolume` (`56 B`) supports 5 primitives with both instantaneous containment (`containsPoint`) and continuous swept velocity-extrapolated intercept (`sweptIntercept(p, v, horizonSec, outTtiSec)`):

| `VolumeShape` | Factory | `containsPoint(p)` | `sweptIntercept(p, v, horizonSec)` Method |
| :--- | :--- | :--- | :--- |
| `Box` (`0`) | `makeBox(center, halfExtents, yaw)` | Rotates `p - center` by `-yaw`, tests AABB `halfExtentsCm` | Exact 3-axis slab intersection in local rotated box space (`[tMin, tMax] ∩ [0, horizonSec]`) |
| `Sphere` (`1`) | `makeSphere(center, radius)` | `\|p - center\|^2 <= r^2` | Analytic quadratic root `t0 = (-b - sqrt(disc)) / (2a)` clamped to `(0, horizonSec]` |
| `Cylinder` (`3`) | `makeCylinder(center, radius, halfHeight)` | `\|dz\| <= halfHeight && dx^2 + dy^2 <= r^2` | Analytic Z-slab clipped against 2D XY quadratic disc |
| `Capsule` (`2`) | `makeCapsule(center, radius, halfHeight)` | Distance to vertical Z-segment `[-halfH, +halfH]` `<= r` | 16-step uniform sweep + 5-iteration binary refinement (`dt / 32` precision) |
| `SightCone` (`4`) | `makeSightCone(apex, forward, rangeCm, halfAngleDeg)` | `d <= rangeCm && dot(dir, forward) >= cos(halfAngle)` | 16-step uniform sweep + 5-iteration binary refinement |

> **Why Predictive Intercept Matters:** In stealth ambushes or boss counter-rushes, waiting for `EnterVolume` forces NPCs to react *after* a sprinting target crosses a choke point (`560 cm/s * 0.4 s` windup = `224 cm` late). `ProjectedEnterVolumeWithinSec` evaluates `p + v * t` over `horizonSec` (default `1.5 s`), firing the windup while the target is still approaching (`x = 250 cm`, `vx = +300 cm/s` predicts entry into `[400..600]` at `tti = 0.5 s`!).

### Complete Reference: All 18 `TriggerActionKind` Values

| ID | `TriggerActionKind` | Applied By | Exact Field Mapping |
| :-: | :--- | :--- | :--- |
| `0` | `StartPath` | `EncounterChoreographer` | `targetActorId`, `targetHash = pathHash`, `paramInt0 = startKnotIdx`, `paramFloat0 = speedScale` |
| `1` | `JumpToWaypoint` | `EncounterChoreographer` | `targetActorId`, `targetHash = pathHash`, `paramInt0 = knotIdx` |
| `2` | `MoveToBlockingMark` | `EncounterChoreographer` | `targetActorId`, `targetHash = markHash`, `paramInt0 = gaitOverride (-1=keep)` |
| `3` | `AssignFormation` | `EncounterChoreographer` | `paramInt0 = groupId`, `paramInt1 = FormationPreset`, `paramUint0 = leaderActorId` |
| `4` | `SetGait` | `EncounterChoreographer` | `targetActorId`, `paramInt0 = MovementGait` |
| `5` | `PlayGesture` | `EncounterChoreographer` | `targetActorId`, `paramInt0 = NpcGesture`, `paramFloat0 = durationSec` |
| `6` | `SwitchStance` | `EncounterChoreographer` | `targetActorId`, `paramInt0 = BlockingPosture` |
| `7` | `AlertSquad` | `EncounterChoreographer` + `EventBus` | `paramUint0 = squadId`, `paramInt0 = AlertState`, `posCm`, `paramFloat0 = suspicionBoost` → publishes `ChoreographyAlertEvent` |
| `8` | `FireScriptedSignal` | `EncounterChoreographer` + `EventBus` | `targetHash = signalHash`, `paramFloat0 = payload` → queues cascade signal + `pathing_.notifySignal()` + `ChoreographySignalEvent` |
| `9` | `SetBlackboardFloat` | **`TriggerWorld::step` (immediate)** | `targetHash = keyHash`, `paramFloat0 = value`, `paramInt0 != 0` adds delta vs overwrites |
| `10` | `EmitEventBusCue` | `EncounterChoreographer` + `EventBus` | `targetHash = cueHash`, `targetActorId`, `posCm`, `paramFloat0/1` → publishes `ChoreographyCueEvent` (`flags = 10`) |
| `11` | `TriggerCameraZone` | `EncounterChoreographer` + `EventBus` | `targetHash = zoneHash`, `paramFloat0 = blendSec`, `paramInt0 = priority` → publishes `ChoreographyCueEvent` (`flags = 11`) |
| `12` | `PlayAudioCue` | `EncounterChoreographer` + `EventBus` | `targetHash = audioCueHash`, `posCm`, `paramFloat0 = gain` → publishes `ChoreographyCueEvent` (`flags = 12`) |
| `13` | `EnableOrDisableTrigger` | **`TriggerWorld::step` (immediate)** | `targetHash = ruleHash`, `paramInt0 != 0` enables / `0` disables target rule |
| `14` | `TransitionPhase` | **`TriggerWorld::step` (immediate)** | `paramUint0 = targetPhaseId`; runs old phase `onExit`, switches `currentPhaseId_`, runs new phase `onEnter` (priority `100000`) |
| `15` | `StartSyncedBeat` | `EncounterChoreographer` | `targetHash = beatHash` → `pathing_.startSyncedBeat()` |
| `16` | `SwitchOverwatchMode` | `EncounterChoreographer` | `paramUint0 = groupId`, `paramInt0 = mode` → `pathing_.switchOverwatchMode()` |
| `17` | `StartPairedBeat` | `EncounterChoreographer` | `targetHash = beatHash` → `startPairedBeat()` |

### Hierarchical Statechart Phases, Zero-Alloc Trace & Graph Export

`TriggerWorld` pre-registers 10 built-in phases inside `ensureBuiltinPhases()`:
- Top-level phases (parent `Any = 0`): `Ambient (1)`, `Suspicious (2)`, `Escalation (3)`, `Ambush (4)`, `Combat (5)`, `Rout (9)`, `Aftermath (10)`.
- Nested sub-phases under parent `Combat (5)`: `CombatPhase1 (6)`, `CombatPhase2 (7)`, `CombatPhase3 (8)`.
- Custom phases: `customPhaseId("SiegeGateBreach")` hashes into `[100 .. 16,777,315]` and supports arbitrary hierarchy up to **8 parent hops** via `registerPhase(id, parentId, name)`.
- **Zero wasted evaluations:** Rules scoped to inactive phases are short-circuited before any condition runs and tallied in `skippedInactivePhaseEvals()`. Rules scoped to `Combat` automatically run during `CombatPhase1`, `CombatPhase2`, and `CombatPhase3`, while `CombatPhase3`-scoped rules are skipped during `CombatPhase1`.
- **Observability:** When `enableTraceRecording = true`, `ChoreographyTraceRecorder` writes `32 B` `ChoreographyTraceEntry` records (`ConditionEvaluated`, `HysteresisRise`, `HysteresisFall`, `RuleFired`, `ActionExecuted`, `PhaseTransition`) into a fixed ring buffer with zero heap allocations. Cold-path diagnostics export live graphs via `exportMermaidStateDiagram()`, `exportMermaidFlowchart()`, and `exportDotGraph()`.

---

## 5. NPC Pathing, Theatrical Blocking & Group Staging (`NpcPathAndBlockingSystem.hpp`)

### Actor Mode & Synced Blocking Beat Statechart

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> FollowingPath : "assignPath() / StartPath"
    Idle --> MovingToMark : "moveToBlockingMark() / MoveToBlockingMark"
    Idle --> InFormation : "addFormation() member"
    Idle --> WalkAndTalk : "addWalkAndTalk() companion"
    Idle --> Overwatch : "addBoundingOverwatch() fireteam"
    Idle --> PairedBeat : "startPairedBeat()"

    state FollowingPath {
        [*] --> AdvancingKnot
        AdvancingKnot --> BrakingWarpWindow : "distToGoalCm <= brakingDistanceCm (150 cm)"
        BrakingWarpWindow --> Dwelling : "arrived && dwellSec > 0"
        BrakingWarpWindow --> SignalHold : "arrived && waitForSignalHash != 0"
        BrakingWarpWindow --> AdvancingKnot : "advance (Loop / PingPong / WeightedBranching)"
        Dwelling --> SignalHold : "dwellRemainingSec <= 0 && waitForSignalHash != 0"
        Dwelling --> AdvancingKnot : "dwellRemainingSec <= 0"
        SignalHold --> AdvancingKnot : "notifySignal(waitingSignalHash)"
        AdvancingKnot --> YieldingDoorway : "corridor <= 220 cm && opposing higher rank <= 160 cm"
        YieldingDoorway --> AdvancingKnot : "yieldTimerSec <= 0"
    }

    state MovingToMark {
        [*] --> ApproachMark
        ApproachMark --> OffScreenGate : "requireOffScreenEntry && inPlayerFrustum"
        OffScreenGate --> ApproachMark : "exits player frustum"
        ApproachMark --> BrakingToMark : "distToGoalCm <= brakingDistanceCm"
    }
    MovingToMark --> HoldingMark : "dist <= arrivalToleranceCm (kFlagAtMark=1)"

    state HoldingMark {
        [*] --> SoloHold
        [*] --> SyncedBeatWait : "activeBeatIdx != kInvalidIndex"
        SyncedBeatWait --> BeatSimultaneousRelease : "ALL actors arrived && (releaseSignal == 0 || received)"
    }
    BeatSimultaneousRelease --> FollowingPath : "nextPathHash != 0"
    BeatSimultaneousRelease --> MovingToMark : "nextMarkHash != 0"
    BeatSimultaneousRelease --> HoldingMark : "nextBeatHash != 0"

    FollowingPath --> Idle : "LinearOneShot completed OR notifyActorInterrupted"
    HoldingMark --> Idle : "notifyActorInterrupted (Abort / Pause / Incapacitated)"
```

### Movement Gaits, Playback Modes & Spline Interpolation

| `MovementGait` | ID | Default Speed (`cm/s`) | Config Key | Special Kinematics |
| :--- | :-: | :-: | :--- | :--- |
| `Sneak` | `0` | `110.0` | `gait_speed_sneak_cmps` | Quiet stealth stride; also used by `CarryHeavyLockstep` (`0.85x = 93.5 cm/s`) and Walk-and-Talk slowdown (`0.35x`) |
| `Walk` | `1` | `155.0` | `gait_speed_walk_cmps` | Baseline patrol & guard handover approach |
| `BriskWalk` | `2` | `210.0` | `gait_speed_brisk_walk_cmps` | Purposeful escort / alert transition |
| `Jog` | `3` | `340.0` | `gait_speed_jog_cmps` | Standard tactical repositioning & rescuer approach in `DragWoundedAllyToCover` |
| `Sprint` | `4` | `560.0` | `gait_speed_sprint_cmps` | Ambush deployment, bounding overwatch, dynamic role-reassignment replacement |
| `CrouchWalk` | `5` | `125.0` | `gait_speed_crouch_walk_cmps` | Low-profile cover traversal |
| `StrafeReady` | `6` | `200.0` | `gait_speed_strafe_ready_cmps` | Combat-locked facing while moving laterally |
| `WoundedLimp` | `7` | `85.0` | `gait_speed_wounded_limp_cmps` | Injured retreat & `DragWoundedAllyToCover` drag phase |
| `Fly3D` | `8` | `480.0` | `gait_speed_fly3d_cmps` | Enables full 3D Z-axis displacement (all other gaits project planar XY motion unless on sloped waypoints) |

- **4 `PathPlaybackMode`s:** `LinearOneShot (0)` sets `kFlagPathCompleted` on final knot; `Loop (1)` wraps `(knot + 1) % wpCount`; `PingPong (2)` toggles `kFlagPingPongRev` at endpoints; `WeightedBranching (3)` selects the next knot from the current waypoint's `WaypointBranch` list (`targetKnotIdx`, `weight`) using **deterministic SplitMix64** `deterministicUnitFloat(path.rngSeed, actorId, pathHash, currentKnotIdx, rngStep++)` — guaranteeing bit-identical organic patrol variance across machines and thread counts.
- **Catmull-Rom C1 Splines:** When `FlatPath::useSpline == 1` and `wpCount >= 3`, `sampleCatmullRom(p0, p1, p2, p3, t, tension = 0.5f)` evaluates smooth Hermite lookahead tangents so NPCs carve natural arcs instead of robotic point-to-point doglegs.
- **Zero-Alloc NavMesh / VolumetricNav Bridge:** Register `setNavRouteCallback(PathRouteCallback{ fn, ctx })` to redirect waypoint segments through `NavMeshWorld` or `VolumetricNav` without any `std::function` heap allocations.
- **Anticipatory Braking & `LocomotionWarpHint`:** Inside `brakingDistanceCm` (`150.0 cm`), the actor populates `brakingAlpha01 = clamp01(1.0f - distToGoalCm / brakingDistanceCm)`, activates `warpWindowActive = 1`, projects `projectedStopTimeSec = distToGoalCm / speedCmps`, and provides `desiredArrivalYawRad` + `suggestedPlantFoot` (`Auto`, `Left`, `Right`) for clean zero-slide foot planting in the animation/locomotion-warping layer.

### Dynamic Relative Blocking Marks (`RelativeAnchorKind`) & Camera Cheating

Static world coordinates break the moment cover explodes, wind shifts, or the player rotates the camera behind a conversing NPC. `BlockingMark::makeRelative()` re-solves mark coordinates (`ResolvedMark`) every tick during Pass 5a using `DynamicStagingContext`:

| `RelativeAnchorKind` | ID | Dynamic Resolution Algorithm | Failure / Fallback Behavior |
| :--- | :-: | :--- | :--- |
| `WorldStatic` | `0` | Uses authored `posCm`, `facingYawRad`, optional `gazeTargetCm` verbatim | N/A |
| `BehindCoverFromTarget` | `1` | Scans `staging.coverSegments` where `intact != 0`; selects nearest intact cover segment and places actor `standoffCm` behind the threat-opposite side of the cover facing `primaryTargetPosCm` | If primary cover breaks (`intact = 0`), immediately relocates behind next intact segment; if none remain, falls back to `anchorOffsetDistCm` standoff away from threat |
| `TargetBlindSpotArc` | `2` | Places actor behind `primaryTargetPosCm` along `-primaryTargetForward` rotated by `anchorAngleOffsetRad` at `anchorOffsetDistCm` | Always resolves analytically |
| `UpwindOfTarget` | `3` | Places actor along `-normalize(staging.windVelocityMps)` from `primaryTargetPosCm` at `anchorOffsetDistCm` (so scent plume blows *away* from or *toward* target per offset sign) | Falls back to `WorldStatic` offset if wind speed `<= 0.2 m/s` |
| `SilhouettedAgainstLight` | `4` | Finds brightest `LightSourceRef` in `staging.lightSources`; positions actor on the viewer-to-light axis for dramatic backlit entrance | Falls back to `anchorOffsetDistCm` along camera forward if no lights supplied |
| `ConversationalSemiCircleCheatedToCamera` | `5` | Distributes `conversationSlotCount` speakers along a semi-circle centered at `mark.posCm` with an open wedge of `cameraCheatOpenAngleDeg` (`110°`) aimed directly at `staging.camera.posCm`, and **cheats each speaker's torso yaw 35% toward the camera** while preserving natural conversational gaze | Dynamically flips the entire semi-circle when the camera orbits 180° (verified in Test Suite 4!) |

### Environmental Path-Cost Modulator (`evaluateEnvironmentalSegmentCost`)

Evaluates a scalar traversal multiplier `>= 0.05` combining four sensory/weather dimensions for stealth, cautious guards, or storm-sheltering civilians:

$$\text{cost} = \max\Bigl(0.05,\; 1.0 + C_{\text{light}} + C_{\text{acoustic}} + C_{\text{scent}} + C_{\text{shelter}}\Bigr)$$

1. **Lighting (`C_light`):** `lightNorm = clamp01(log10(max(1.0, luminanceLux)) * 0.25)`. If `shadowAffinity > 0`, adds `envCostLightWeight * shadowAffinity * lightNorm * 2.5` (stealth hugs darkness); if `shadowAffinity < 0`, penalizes `(1 - lightNorm)` (wary guards hug lit lanes).
2. **Surface Acoustics (`C_acoustic`):** `acousticNorm = clamp01((surfaceAcousticDb - 20.0) / 60.0)`. Adds `envCostAcousticWeight * max(0, quietSurfaceAffinity) * acousticNorm * 3.0` (avoids gravel/broken glass).
3. **Upwind Scent Exposure (`C_scent`):** When `|windVelocityMps| > 0.2` and `downwindStealthAffinity > 0`, computes alignment `align = dot(dir(sample -> target), dir(wind))`. If `align > 0` (wind carries actor's scent directly into target's nose), adds `envCostScentWeight * downwindStealthAffinity * align * 3.5`.
4. **Storm Shelter (`C_shelter`):** When `rainIntensity01 > 0.1` and `rainShelterAffinity > 0`, adds `envCostShelterWeight * rainShelterAffinity * rainIntensity01 * (1 - shelter01) * 2.5`.

#### Worked Numerical Comparison: Stealth vs Exposed Segment Cost
With target at `(500, 0, 0)`, wind `(+5, 0, 0) m/s`, `rainIntensity01 = 0.85`, all weights `= 1.0`, and stealth preferences `{1.0, 1.0, 1.0, 1.0}` (exact inputs from Test Suite 3):

| Term | Exposed Sample `(100,0,0)`, `2000 lux`, `75 dB`, `shelter=0` | Stealth Sample `(900,0,0)`, `2 lux`, `22 dB`, `shelter=1` |
| :--- | :--- | :--- |
| Base | `1.000` | `1.000` |
| `C_light` | `log10(2000)*0.25*2.5 = 0.825 * 2.5 = 2.063` | `log10(2)*0.25*2.5 = 0.075 * 2.5 = 0.188` |
| `C_acoustic` | `((75 - 20)/60) * 3.0 = 2.750` | `((22 - 20)/60) * 3.0 = 0.100` |
| `C_scent` | `dir=(+1,0) · wind=(+1,0) = +1.0 -> 3.500` (upwind!) | `dir=(-1,0) · wind=(+1,0) = -1.0 -> 0.000` (downwind!) |
| `C_shelter` | `0.85 * (1 - 0) * 2.5 = 2.125` | `0.85 * (1 - 1) * 2.5 = 0.000` |
| **Total Multiplier** | **`11.438`** | **`1.288`** (**`8.88x` cheaper!**) |

### Elastic Formations, Doorway Yield Etiquette, Walk-and-Talk & Bounding Overwatch

1. **8 `FormationPreset`s + Narrow-Corridor Collapse:** Local frame is `+X = leader forward`, `+Y = leader right`, `row = floor(slotIdx / 2) + 1`, `side = (slotIdx % 2 == 0) ? -1 : +1`, spacing `s = spacingCm` (`140 cm`):

| `FormationPreset` | ID | Exact Local Slot Offset `(local.x, local.y)` | Tactical Use Case |
| :--- | :-: | :--- | :--- |
| `Column` | `0` | `(-s * (slotIdx + 1), 0)` | Single-file march; automatic fallback when `corridorWidthCm < 220 cm` |
| `Wedge` | `1` | `(-s * row, side * s * row * 0.85)` | V-chevron patrol / assault advance with clear front fire lanes |
| `EchelonLeft` | `2` | `(-0.75 * s * (slotIdx + 1), -0.75 * s * (slotIdx + 1))` | Diagonal flank screen guarding left avenue |
| `EchelonRight` | `3` | `(-0.75 * s * (slotIdx + 1), +0.75 * s * (slotIdx + 1))` | Diagonal flank screen guarding right avenue |
| `SkirmishLine` | `4` | `(-0.35 * s, side * row * s)` | Broad firing line maximizing simultaneous sightlines |
| `ProtectiveRing` | `5` | `(cos(2π*slotIdx/6)*s, sin(2π*slotIdx/6)*s)` | 360° VIP / boss bodyguard ring (60° spacing) |
| `CompanionSideFollow` | `6` | `(-0.55 * s, side * 0.85 * s)` | Shoulder-offset escort keeping companion inside player peripheral vision |
| `Custom` | `7` | `FormationMemberDesc::customLocalOffsetCm` | Author-supplied arbitrary slot geometry |

   Each tick checks `corridorWidthCm < narrowCorridorThresholdCm` (`220.0 cm`): when entering a narrow alley, `effectivePreset` automatically collapses to single-file `Column`, then smoothly fans back to the authored preset once the corridor widens. Trailing members scale speed up to `formationCatchUpSpeedScale` (`1.35x`) and linearly damp across `formationSlowDownBandCm` (`120 cm`) down to `leaderSpeed` inside `formationInPositionToleranceCm` (`45 cm`).
2. **Doorway Yield Etiquette (`stepDoorwayEtiquettePostPass`):** When two active actors share a narrow corridor (`corridorWidthCm <= 220 cm`), approach head-on (`dot(fwdA, fwdB) < -0.35`), and close within `doorwayEtiquetteRadiusCm` (`160 cm`), the actor with lower `socialRank` (`0=Civilian < 1=Guard < 2=Officer < 3=Commander`; ties broken deterministically by higher `actorId`) steps right by `doorwayYieldLateralCm` (`65 cm`), rotates torso by `doorwayShoulderTurnDeg` (`45°`), switches to `NpcGesture::YieldStep` + `BlockingPosture::Leaning`, and holds for `doorwayYieldHoldSec` (`0.85 s`) so the senior actor passes cleanly with zero deadlock.
3. **Rubber-Band Walk-and-Talk Pacer (`updateWalkAndTalkPrePass`):**
   - Projects companion displacement along `staging.playerForward`.
   - **Player Stopped (`playerStoppedSec >= 0.45 s`):** Companion halts, rotates toward player, plays `NpcGesture::PauseLookBack`, and sets `dialoguePacingFactor = 0.0f` (telling Dialogue/Audio to pause narrative lines cleanly).
   - **Too Far Ahead (`alongFwd > maxAheadCm = 280 cm`):** Drops to `MovementGait::Sneak` (`0.35x` speed), looks back, reduces `dialoguePacingFactor`.
   - **Player Sprinting / Behind (`alongFwd < -catchUpBehindCm`):** Elastically scales gait across `Walk -> BriskWalk -> Jog -> Sprint` to match `staging.playerSpeedCmps` and maintain `desiredLeadCm` (`130 cm`).
4. **Cover-to-Cover Bounding Overwatch (`updateOverwatchPrePass` / `stepOverwatchPostPass`):**
   - Splits squad into `fireteamA` and `fireteamB`.
   - Suppressing team locks into `BlockingPosture::WallCover` + `NpcGesture::SuppressiveFire` (`OverwatchRole::Suppressing`).
   - Bounding team advances laterally spread (`95 cm` spacing) at `boundGait` (`Sprint`) toward `coverPositionsCm[currentTier]` (`OverwatchRole::Bounding`).
   - As soon as every live bounding member reaches cover (`OverwatchRole::HoldingCover`), `teamASuppressing` flips (`1 <-> 0`), `swapCount++`, and `currentTier` advances to the next tier toward `objectivePosCm`.

---

## 6. Encounter Choreographer, Graceful Interruption, Paired Beats & JSON Parity (`EncounterChoreographer.hpp`)

### Hierarchical Phase, Interruption Snapshot & Dynamic Role Reassignment Statechart

```mermaid
stateDiagram-v2
    [*] --> Ambient : "setInitialPhase(Ambient)"
    Ambient --> Suspicious : "SuspicionAbove / SoundHeard"
    Suspicious --> Escalation : "SightSpotted / OrderedSequence"
    Suspicious --> Ambient : "Hysteresis fall + calm timeout"
    Ambient --> Ambush : "ProjectedEnterVolume / PropDestroyed"
    Escalation --> Combat : "AlertSquad / SightSpotted"
    Ambush --> Combat : "AmbushPositionsReady (SyncedBeat)"

    state Combat {
        [*] --> CombatPhase1
        CombatPhase1 --> CombatPhase2 : "HealthBelow(0.65) || PartBroken"
        CombatPhase2 --> CombatPhase3 : "HealthBelow(0.30) || PostureBroken"
    }

    Combat --> Rout : "Squad losses / StressAbove"
    Combat --> Aftermath : "Encounter resolved"
    Rout --> Aftermath : "Flee complete"

    state "Runtime Actor Interruption Handling" as IntState {
        [*] --> ExecutingChoreo
        ExecutingChoreo --> Aborted : "AbortCleanly -> Idle + emit ActorChoreographyAborted"
        ExecutingChoreo --> PausedSnapshot : "PauseAndResumeAtMark / ResumeNearestUncompleted -> save ActorResumeSnapshot (32 B)"
        PausedSnapshot --> ExecutingChoreo : "resumeActorChoreography(actorId)"
        ExecutingChoreo --> AllySearch : "ReassignVacatedRoleToAlly (mark incapacitated)"
        AllySearch --> RoleTransferred : "Best ally found within reassignmentSearchRadiusCm (emit RoleReassigned)"
        AllySearch --> UnfilledSlot : "No eligible healthy ally in squad/radius"
        ExecutingChoreo --> FallbackRoute : "ImproviseFallback -> fallbackMarkOrPathHash"
    }
```

### Graceful Interruption Policies (`InterruptionPolicy`) & Ally Reassignment Scoring

During Stage 1 of every `stepBatchParallel()`, `EncounterChoreographer` inspects `input.actorPerception`: any actor with `fallen != 0` or `healthRatio <= 0.0f` who is not yet marked `kFlagIncapacitated` and owns an active mark, path, or synced beat automatically triggers `notifyActorInterrupted(actorId, policyForActor(actorId))`:

| `InterruptionPolicy` | ID | Exact Runtime Behavior |
| :--- | :-: | :--- |
| `AbortCleanly` | `0` | Resets `mode = Idle`, clears `kFlagAtMark \| kFlagDwelling \| kFlagWaitingSignal`, emits `ActorChoreographyAborted` |
| `PauseAndResumeAtMark` | `1` | Stores `ActorResumeSnapshot` (`32 B`, zero-alloc pre-reserved slot) and sets `mode = Idle`; `resumeActorChoreography()` routes back to `savedMarkHash` |
| `ResumeNearestUncompleted` | `2` | Stores `ActorResumeSnapshot` (`savedPathHash`, `savedKnotIdx`, `savedMarkHash`); `resumeActorChoreography()` resumes at `savedKnotIdx` along `savedPathHash` |
| `ReassignVacatedRoleToAlly` | `3` | Sets `kFlagIncapacitated` + `Idle`, searches healthy same-squad allies within `reassignmentSearchRadiusCm` (`4000 cm`) not already assigned to the same beat, minimizing `score = dist2D - (sameRoleTag ? 10000 : 0) - (isIdle ? 2000 : 0)`. Calls `reassignBeatActor()` (for synced beats), `moveToBlockingMark(..., Sprint)` (for solo marks), or `assignPath(..., currentKnotIdx)` (for paths). Logs `RoleReassignmentRecord` and emits `RoleReassigned` |
| `ImproviseFallback` | `4` | Immediately redirects actor to `fallbackMarkOrPathHash` (tries blocking mark first, falls back to path) |

> **Why `score = dist - 10000*roleMatch - 2000*isIdle` Works So Cleanly:** In the Predictive Stealth Ambush (Test Suite 6B), when Primary Archer (`actorId=41`, `roleTag=1`) is downed mid-sprint, Backup Archer (`actorId=42`, `roleTag=1`, `Idle`) beats closer Flanker (`actorId=43`, `roleTag=2`, already in the same beat), receives the vacated `BalconyLookout` assignment via `reassignBeatActor()`, sprints into position, and fires `AmbushPositionsReady` without deadlocking the encounter!

### Multi-Actor Paired Beats (`PairedBeatKind`)

| `PairedBeatKind` | ID | Actors | Phase 0 (Approach) | Phase 1 (Lockstep / Ritual) | Phase 2 (Complete) |
| :--- | :-: | :--- | :--- | :--- | :--- |
| `CarryHeavyLockstep` | `0` | `actorAId` (front), `actorBId` (rear) | Immediate lockstep advance toward `destinationCm` at `0.85 * gaitSpeedSneakCmps` (`93.5 cm/s`) | Rear carrier `B` locked exactly `pairSpacingCm` (`130 cm`) behind front carrier `A` with matching `yawRad` & `speedCmps` | Within `defaultArrivalRadiusCm` (`35 cm`), sets `completed = 1`, emits `emitOnCompleteSignalHash` |
| `ChangingOfTheGuardHandover` | `1` | `actorAId` (incoming), `actorBId` (outgoing) | Outgoing guard `B` holds `GuardPost`; incoming guard `A` walks (`155 cm/s`) to `targetMarkHash` until `dist <= pairSpacingCm` | Both switch to `NpcGesture::SaluteHandover` and face each other (`atan2`) for `handoverDurationSec` (`2.5 s`) | Incoming `A` snaps to post (`HoldingMark` + `GuardPost`); outgoing `B` assigned `offDutyPathHash`; emits `emitOnCompleteSignalHash` |
| `DragWoundedAllyToCover` | `2` | `actorAId` (rescuer), `actorBId` (wounded), optional `coverAllyActorId` | Optional 3rd ally holds `WallCover` + `SuppressiveFire`; rescuer `A` jogs (`340 cm/s`) to wounded `B` until `dist <= 80 cm` | `A` plays `NpcGesture::DragAlly`, `B` enters `Prone`, `A` drags `B` (`65 cm` trailing lockstep) to `targetMarkHash` at `gaitSpeedWoundedLimpCmps` (`85 cm/s`) | Within `defaultMarkToleranceCm` (`25 cm`), `A` takes `WallCover`, `B` placed at `coverPos`, emits `emitOnCompleteSignalHash` |

### Strict RFC 8259 JSON Encounter Loader (`loadEncounterFromJson`) & C++ Parity

`EncounterChoreographer::loadEncounterFromJson(jsonText, sourcePath)` parses full encounters through `engine::core::ConfigReader` with `finishStrict()` (zero unknown keys, mandatory `"schema_version": 1`, strict enum validation) and produces **bit-exact parity (`std::memcmp == 0`)** against equivalent fluent C++ `TriggerBuilder`/`NpcPathBuilder` construction (proven in Test Suite 6A's "Lantern Ambush"):

| Top-Level Section | Required Keys per Element | Supported Enum / Kind Strings |
| :--- | :--- | :--- |
| Root | `schema_version` (`1`), optional `initial_phase`, `paths`, `blocking_marks`, `actors`, `triggers` | Phases: `Any`, `Ambient`, `Suspicious`, `Escalation`, `Ambush`, `Combat`, `CombatPhase1`, `CombatPhase2`, `CombatPhase3`, `Rout`, `Aftermath` |
| `paths[]` | `name`, `mode`, `waypoints[]` (`pos_cm`, `gait`, `arrival_radius_cm`, `dwell_sec`, `gesture`, `emit_signal`, `wait_for_signal`) | Modes: `LinearOneShot`, `Loop`, `PingPong`, `WeightedBranching` · Gaits: all 9 · Gestures: all 14 |
| `blocking_marks[]` | `name`, `pos_cm`, `facing_yaw_rad`, `posture`, `gesture`, `arrival_tolerance_cm` | Postures: all 7 (`Standing`, `Crouched`, `Leaning`, `Seated`, `Prone`, `WallCover`, `LedgeReady`) |
| `actors[]` | `actor_id`, `pos_cm`, `yaw_rad`, `squad_id`, `faction_id` (`0..31`), `gait`, `initial_path`, `initial_mark` | All 9 gaits |
| `triggers[]` | `name`, `combinator`, `min_k`, `max_gap_sec`, `phase`, `debounce_sec`, `cooldown_sec`, `max_fire_count`, `priority`, `enabled`, `conditions[]`, `actions[]` | Conditions: `PropDestroyed`, `SoundHeard`, `SightSpotted`, `SuspicionAbove`, `ScriptedSignal`, `AfterDelaySec`, `BlockingMarkReached` · Actions: `MoveToBlockingMark`, `StartPath`, `AlertSquad`, `FireScriptedSignal`, `TransitionPhase`, `EmitEventBusCue` · Tags: `None`, `Footstep`, `Voice`, `WeaponImpact`, `Smoke`, `Blood`, `FireNearby`, `Rustle` · Alerts: `Unaware`, `Curious`, `Investigating`, `Alert`, `Combat`, `Search`, `Return` |

#### Production-Ready Strict RFC 8259 JSON Encounter Template (Bit-Exact Parity Verified)

```json
{
  "schema_version": 1,
  "initial_phase": "Ambient",
  "paths": [
    {
      "name": "AlleyFlankPath",
      "mode": "LinearOneShot",
      "waypoints": [
        { "pos_cm": [400.0, -200.0, 0.0], "gait": "Sprint", "arrival_radius_cm": 35.0,
          "dwell_sec": 0.0, "gesture": "None", "emit_signal": "", "wait_for_signal": "" },
        { "pos_cm": [200.0, 0.0, 0.0], "gait": "Sprint", "arrival_radius_cm": 35.0,
          "dwell_sec": 0.0, "gesture": "None", "emit_signal": "", "wait_for_signal": "" }
      ]
    }
  ],
  "blocking_marks": [
    { "name": "BalconyLookout", "pos_cm": [800.0, 300.0, 300.0], "facing_yaw_rad": -1.57,
      "posture": "Crouched", "gesture": "CrouchCover", "arrival_tolerance_cm": 25.0 }
  ],
  "actors": [
    { "actor_id": 1, "pos_cm": [700.0, 100.0, 300.0], "yaw_rad": 0.0, "squad_id": 5,
      "faction_id": 1, "gait": "Walk", "initial_path": "", "initial_mark": "" },
    { "actor_id": 2, "pos_cm": [500.0, -300.0, 0.0], "yaw_rad": 0.0, "squad_id": 5,
      "faction_id": 1, "gait": "Walk", "initial_path": "", "initial_mark": "" }
  ],
  "triggers": [
    {
      "name": "LanternAmbush", "combinator": "AnyOf", "min_k": 1, "max_gap_sec": 5.0,
      "phase": "Ambient", "debounce_sec": 0.0, "cooldown_sec": 0.0,
      "max_fire_count": 1, "priority": 100, "enabled": true,
      "conditions": [
        { "kind": "PropDestroyed", "target_name": "CourtyardLantern", "actor_id": 0, "param0": 0.0, "tag": "" },
        { "kind": "SoundHeard", "target_name": "", "actor_id": 0, "param0": 55.0, "tag": "Footstep" }
      ],
      "actions": [
        { "kind": "TransitionPhase", "actor_id": 0, "target_name": "Ambush", "param_uint": 0, "param_float": 0.0, "pos_cm": [0.0, 0.0, 0.0] },
        { "kind": "MoveToBlockingMark", "actor_id": 1, "target_name": "BalconyLookout", "param_uint": 0, "param_float": 0.0, "pos_cm": [0.0, 0.0, 0.0] },
        { "kind": "StartPath", "actor_id": 2, "target_name": "AlleyFlankPath", "param_uint": 0, "param_float": 1.0, "pos_cm": [0.0, 0.0, 0.0] },
        { "kind": "AlertSquad", "actor_id": 0, "target_name": "Combat", "param_uint": 5, "param_float": 1.0, "pos_cm": [200.0, 0.0, 0.0] },
        { "kind": "FireScriptedSignal", "actor_id": 0, "target_name": "AmbushStarted", "param_uint": 0, "param_float": 1.0, "pos_cm": [0.0, 0.0, 0.0] }
      ]
    },
    {
      "name": "CascadeAmbushCue", "combinator": "AllOf", "min_k": 1, "max_gap_sec": 5.0,
      "phase": "Ambush", "debounce_sec": 0.0, "cooldown_sec": 0.0,
      "max_fire_count": 1, "priority": 0, "enabled": true,
      "conditions": [
        { "kind": "ScriptedSignal", "target_name": "AmbushStarted", "actor_id": 0, "param0": 0.0, "tag": "" }
      ],
      "actions": [
        { "kind": "EmitEventBusCue", "actor_id": 1, "target_name": "AmbushMusicStinger", "param_uint": 0, "param_float": 1.0, "pos_cm": [200.0, 0.0, 0.0] }
      ]
    }
  ]
}
```

---

## 7. Codex Blueprint Factories & Cook-Time Static Auditor (`EncounterTemplatesAndAuditor.hpp`)

### Five Ready-to-Drop Blueprint Factories

All 5 factories construct complete, audit-clean encounters (verified to pass `auditEncounterChoreography()` with `0` errors in Test Suite 7):

| Factory Function | Descriptor Struct | Built Assets & Mechanics | Key Default Parameters |
| :--- | :--- | :--- | :--- |
| `createWalkAndTalkScene` | `WalkAndTalkSceneDesc` | 3-knot spline `WalkAndTalkGuidePath`, camera-cheated `WalkAndTalkConversationMark` (`ConversationalSemiCircleCheatedToCamera`, 2 slots), companion actor, `WalkAndTalkDesc` rubber-band pacer | `companionActorId=10`, `leadCm=135`, `maxAheadCm=280`, `playerStopPauseSec=0.45` |
| `createBoundingOverwatchSquad` | `BoundingOverwatchSquadDesc` | Spawns Fireteam A (left flank, rank 2 lead) & Fireteam B (right flank), computes `coverTiers` positions along `startOrigin -> objectivePos`, registers `BoundingOverwatchDesc` | `fireteamA={21,22}`, `fireteamB={23,24}`, `boundStepCm=450`, `coverTiers=3` |
| `createChangingOfTheGuard` | `ChangingOfTheGuardDesc` | `GuardPostMark`, `OffDutyBarracksPath`, incoming/outgoing guards, `GuardShiftHandover` paired beat, `TriggerGuardShift` (`WorldTimeOfDayWindow`), `AcknowledgeShiftComplete` (`GuardShiftCompleted` → EventBus cue) | `incoming=31`, `outgoing=32`, `shift=18..19h`, `handoverDurationSec=2.5` |
| `createPredictiveStealthAmbush` | `PredictiveStealthAmbushDesc` | `BalconyLookout`, `DoorwayAmbush`, `AlleyFlankPath`, Archer (`41`, `roleTag=1`), Backup Archer (`42`, `roleTag=1`), Flanker (`43`, `roleTag=2`), `AmbushSetupBeat` synced beat, `PredictiveAmbushWindup` (`ProjectedEnterVolumeWithinSec` OR `PropDestroyed("CourtyardLantern")`), `LaunchAmbushStrike` (`Ambush -> CombatPhase1`) | `killZoneRadius=220 cm`, `predictiveHorizonSec=1.2 s`, `ReassignVacatedRoleToAlly` |
| `createMultiPhaseBossChoreography` | `MultiPhaseBossDesc` | Starts in `CombatPhase1`, registers `BossPhase2Perch` (`LedgeReady`) & `BossPhase3Altar`, `BossEnterPhase2` (`HP<=0.65 || PartBroken(1)`), `BossEnterPhase3` (`HP<=0.30 || PostureBroken` + camera zone), `BossFinaleBeatStrike` (4-beat music-quantized strike in `CombatPhase3`) | `bossActorId=51`, `phase2Hp=0.65`, `phase3Hp=0.30` |

### Cook-Time Static Encounter Auditor (`auditEncounterChoreography`)

```mermaid
flowchart LR
    EC["Authored EncounterChoreographer"] --> P1["Pass 1: Index Assets, Signals & Dangling Refs"]
    P1 --> P2["Pass 2: Deadlocked Barriers (Beats & Waypoints)"]
    P2 --> P3["Pass 3: Orphaned Signal Set Diff (Emitted XOR Consumed)"]
    P3 --> P4["Pass 4: Fixed-Point Phase Reachability BFS (8-hop parents)"]
    P4 --> P5["Pass 5: 3-Color DFS Zero-Cooldown Feedback Cycle Detector"]
    P5 --> Rep{"EncounterAuditReport.errorCount == 0?"}
    Rep -- "Yes" --> Pass["CI / Cook PASS (ready for prepareForExecution)"]
    Rep -- "No" --> Fail["CI / Cook FAIL (emit exact subjectHash, name & message)"]
```

Run `auditEncounterChoreography(choreo, cfg)` in unit tests, CI, and asset cooking to catch broken encounter wiring before a designer ever launches the engine:

| `AuditIssueKind` | ID | Severity | Exact Static Graph Analysis |
| :--- | :-: | :--- | :--- |
| `DeadlockedBlockingBarrier` | `0` | `Error` (if `errorOnDeadlockedBarriers`, else `Warning`) | Checks every `SyncedBeatRuntime::releaseSignalHash` and every `FlatWaypoint::waitForSignalHash` against the union of all signals emitted by triggers (`FireScriptedSignal`), waypoints (`emitSignalHash`), synced beats (`emitOnReadySignalHash`), and paired beats (`emitOnCompleteSignalHash`). Also flags synced beats referencing unregistered `actorId`s. |
| `OrphanedSignalHash` | `1` | `Warning` (if `warnOnOrphanSignals`) | Flags every signal hash in `emittedSignals \ consumedSignals` (dead broadcast) or `consumedSignals \ emittedSignals` (untriggered listener, including rule `rearmCondIdx`). |
| `UnreachablePhaseOrTrigger` | `2` | `Warning` (if `warnOnUnreachablePhases`) | Performs fixed-point BFS from `initialPhaseId()` (including 8-hop ancestor parents) across all reachable `TransitionPhase` actions; flags triggers scoped to unreachable phases OR starting `enabled == 0` with zero `EnableOrDisableTrigger(enable)` actions targeting their `ruleHash`. |
| `InfiniteZeroCooldownFeedbackLoop` | `3` | `Error` (if `errorOnZeroCooldownFeedbackLoops`, else `Warning`) | Builds directed signal-dependency graph over unbounded loop candidates (`enabled != 0 && cooldownSec <= 0 && maxFireCount == 0 && latchState == 0`) and executes 3-color DFS (`0=unvisited, 1=on-stack, 2=done`, bounded by `maxFeedbackCycleDepth = 16`) to detect cycles like `LoopPing -> SigPing -> LoopPong -> SigPong -> LoopPing`. |
| `DanglingReference` | `4` | `Error` (always) | Flags `StartPath`/`JumpToWaypoint` referencing unknown `pathHash`, `MoveToBlockingMark` or synced beat assignments referencing unknown `markHash`, and `StartSyncedBeat` referencing unknown `beatHash`. |

#### Worked 4-Bug Static Audit Verification Matrix (Test Suite 7)

| Injected Defect | Triggering Authoring Mistake | Detected `AuditIssueKind` | Severity | Remediation |
| :--- | :--- | :--- | :--- | :--- |
| `DeadlockedDoorBeat` | `releaseSignalHash = hashId("NeverEmittedGateKey")` with zero emitters | `DeadlockedBlockingBarrier` + `OrphanedSignalHash` | **Error** | Add a trigger/waypoint/beat emitting `"NeverEmittedGateKey"`, or set `releaseSignalHash = 0` for arrival-only release |
| `OrphanEmitter` | `thenFireSignal("OrphanBroadcast")` with zero listeners | `OrphanedSignalHash` | Warning | Wire a consumer (`whenSignal("OrphanBroadcast")`) or remove dead broadcast |
| `UnreachableRoutRule` | Scoped to `EncounterPhaseId::Rout` with zero `TransitionPhase(Rout)` edges from `Ambient` | `UnreachablePhaseOrTrigger` | Warning | Add a phase transition into `Rout` or re-scope rule to `Combat` / `Any` |
| `LoopPing` <-> `LoopPong` | `SigPong -> SigPing -> SigPong` with `cooldown=0`, `maxFireCount=0`, `latchState=0` | `InfiniteZeroCooldownFeedbackLoop` | **Error** | Add `withCooldown(>0)`, `.oneShot()`, or `.latched(true)` to at least one rule in the cycle |

---

## 8. Complete Annotated Configuration Reference & Shipped Presets

Every choreography config file lives under `OrraMetal/Engine/Config/AI/Choreography/` and uses strict RFC 8259 parsing (`schema_version == 1`, zero unknown keys, exact range validators). **Zero hard-coded capacity caps exist:** raise `max_triggers` to `4096`, `max_waypoints_per_path` to `512`, or `max_blocking_marks` to `1024` via config override and the pools scale cleanly (verified in Test Suite 1 even with `auto_grow_capacity = false`).

### 8.1 `universal_trigger_system_config.json` (`AI/Choreography/UniversalTriggerSystem`)

| JSON Key | C++ Field (`UniversalTriggerSystemConfig`) | Default | Validator | Effect & Tuning Guidance |
| :--- | :--- | :-: | :--- | :--- |
| `schema_version` | *(checked)* | `1` | `== 1` | Strict schema version gate |
| `max_triggers` | `maxTriggers` | `512` | `>= 1` | Pre-reserved `RuleStorage` / `RuleRuntimeState` capacity |
| `max_conditions` | `maxConditions` | `2048` | `>= 1` | Pre-reserved flat `TriggerCondition` / `ConditionRuntimeState` pool |
| `max_actions` | `maxActions` | `2048` | `>= 1` | Pre-reserved flat `TriggerAction` pool |
| `max_fired_actions_per_step` | `maxFiredActionsPerStep` | `1024` | `>= 1` | Capacity of `FiredActionBuffer` per evaluation step |
| `max_active_signals` | `maxActiveSignals` | `256` | `>= 1` | Pre-reserved internal `pendingSignals_` capacity |
| `max_blackboard_entries` | `maxBlackboardEntries` | `512` | `>= 1` | Flat `BlackboardSlot` pool size |
| `max_spatial_entities` | `maxSpatialEntities` | `1024` | `>= 1` | Scratch snapshot capacity for spatial entity evaluation |
| `max_volume_occupancy_pairs` | `maxVolumeOccupancyPairs` | `4096` | `>= 1` | Pre-sliced `occupancyPool_` for `Enter`/`Exit`/`StayInVolume` |
| `max_phases` | `maxPhases` | `32` | `>= 1` | Pre-reserved hierarchical statechart phase table |
| `max_trace_events` | `maxTraceEvents` | `1024` | `>= 1` | `ChoreographyTraceRecorder` ring buffer slot count (`32 B` each) |
| `default_debounce_sec` | `defaultDebounceSec` | `0.0` | `>= 0.0` | Default continuous-true duration before a rule fires |
| `default_cooldown_sec` | `defaultCooldownSec` | `0.0` | `>= 0.0` | Default post-fire lockout duration |
| `default_sequence_max_gap_sec` | `defaultSequenceMaxGapSec` | `5.0` | `>= 0.01` | Default timeout between consecutive `OrderedSequence` steps |
| `default_hysteresis_band` | `defaultHysteresisBand` | `0.15` | `[0.0, 1.0]` | Default deadband between Schmitt rise and fall thresholds |
| `default_predictive_horizon_sec` | `defaultPredictiveHorizonSec` | `1.5` | `>= 0.05` | Default lookahead for `ProjectedEnterVolumeWithinSec` |
| `default_music_bpm` | `defaultMusicBpm` | `120.0` | `>= 20.0` | Fallback BPM when `ctx.musicBpm <= 0` |
| `default_music_beat_tolerance_sec` | `defaultMusicBeatToleranceSec` | `0.06` | `>= 0.001` | Half-window around quantized beat boundary (`±60 ms`) |
| `default_sight_min_confidence` | `defaultSightMinConfidence` | `0.45` | `[0.0, 1.0]` | Default `SightSpotted` confidence floor |
| `default_sound_min_db` | `defaultSoundMinDb` | `42.0` | `>= 0.0` | Default `SoundHeard` SPL floor (dB) |
| `default_scent_min_concentration` | `defaultScentMinConcentration` | `0.15` | `[0.0, 1.0]` | Default `ScentDetected` floor |
| `default_touch_min_force_n` | `defaultTouchMinForceN` | `15.0` | `>= 0.0` | Default `TouchContact` force floor (Newtons) |
| `default_suspicion_threshold` | `defaultSuspicionThreshold` | `0.5` | `[0.0, 1.0]` | Default `SuspicionAbove` threshold |
| `parallel_min_triggers` | `parallelMinTriggers` | `64` | `>= 1` | Minimum rule count to engage 18-core `allCoreTeam()` dispatch |
| `enable_trace_recording` | `enableTraceRecording` | `false` | `bool` | Enables zero-alloc `ChoreographyTraceRecorder` writes |
| `auto_grow_capacity` | `autoGrowCapacity` | `true` | `bool` | Allows registration-time vector growth if authored counts exceed initial capacities |

### 8.2 `npc_path_and_blocking_system_config.json` (`AI/Choreography/NpcPathAndBlockingSystem`)

| JSON Key | C++ Field (`NpcPathAndBlockingConfig`) | Default | Validator | Effect & Tuning Guidance |
| :--- | :--- | :-: | :--- | :--- |
| `schema_version` | *(checked)* | `1` | `== 1` | Strict schema version gate |
| `max_paths` | `maxPaths` | `256` | `>= 1` | Pre-reserved `FlatPath` pool |
| `max_waypoints_per_path` | `maxWaypointsPerPath` | `64` | `>= 1` | Soft per-path budget (scales upward freely when overridden) |
| `max_branches_per_waypoint` | `maxBranchesPerWaypoint` | `8` | `>= 1` | Max weighted outgoing branch slots per waypoint |
| `max_blocking_marks` | `maxBlockingMarks` | `256` | `>= 1` | Pre-reserved `BlockingMark` / `ResolvedMark` pool |
| `max_synced_beats` | `maxSyncedBeats` | `128` | `>= 1` | Pre-reserved `SyncedBeatRuntime` pool |
| `max_formations` | `maxFormations` | `64` | `>= 1` | Pre-reserved `FormationGroupRuntime` pool |
| `max_actors` | `maxActors` | `1024` | `>= 1` | Pre-reserved `ChoreographyActorState` / `PerActorStepEvent` pool |
| `max_overwatch_groups` | `maxOverwatchGroups` | `32` | `>= 1` | Pre-reserved `BoundingOverwatchRuntime` pool |
| `max_walk_and_talk_pairs` | `maxWalkAndTalkPairs` | `32` | `>= 1` | Pre-reserved `WalkAndTalkRuntime` pool |
| `default_arrival_radius_cm` | `defaultArrivalRadiusCm` | `35.0` | `>= 1.0` | Waypoint arrival sphere radius |
| `default_mark_tolerance_cm` | `defaultMarkToleranceCm` | `25.0` | `>= 1.0` | Blocking mark arrival snap radius |
| `catmull_rom_tension` | `catmullRomTension` | `0.5` | `[0.0, 1.0]` | Catmull-Rom Hermite tangent tension (`0.5` = standard centripetal-like) |
| `gait_speed_sneak_cmps` | `gaitSpeedSneakCmps` | `110.0` | `>= 1.0` | `MovementGait::Sneak` speed |
| `gait_speed_walk_cmps` | `gaitSpeedWalkCmps` | `155.0` | `>= 1.0` | `MovementGait::Walk` speed |
| `gait_speed_brisk_walk_cmps` | `gaitSpeedBriskWalkCmps` | `210.0` | `>= 1.0` | `MovementGait::BriskWalk` speed |
| `gait_speed_jog_cmps` | `gaitSpeedJogCmps` | `340.0` | `>= 1.0` | `MovementGait::Jog` speed |
| `gait_speed_sprint_cmps` | `gaitSpeedSprintCmps` | `560.0` | `>= 1.0` | `MovementGait::Sprint` speed |
| `gait_speed_crouch_walk_cmps` | `gaitSpeedCrouchWalkCmps` | `125.0` | `>= 1.0` | `MovementGait::CrouchWalk` speed |
| `gait_speed_strafe_ready_cmps` | `gaitSpeedStrafeReadyCmps` | `200.0` | `>= 1.0` | `MovementGait::StrafeReady` speed |
| `gait_speed_wounded_limp_cmps` | `gaitSpeedWoundedLimpCmps` | `85.0` | `>= 1.0` | `MovementGait::WoundedLimp` & ally drag speed |
| `gait_speed_fly3d_cmps` | `gaitSpeedFly3dCmps` | `480.0` | `>= 1.0` | `MovementGait::Fly3D` 3D flight speed |
| `turn_rate_rad_per_sec` | `turnRateRadPerSec` | `6.0` | `>= 0.1` | Max yaw angular velocity (`~344 deg/s`) |
| `formation_catch_up_speed_scale` | `formationCatchUpSpeedScale` | `1.35` | `>= 1.0` | Max speed multiplier when catching up to formation slot |
| `formation_slow_down_band_cm` | `formationSlowDownBandCm` | `120.0` | `>= 1.0` | Elastic damping band around formation slot |
| `formation_narrow_corridor_threshold_cm` | `formationNarrowCorridorThresholdCm` | `220.0` | `>= 10.0` | Width below which formations auto-collapse to `Column` & doorway etiquette engages |
| `formation_in_position_tolerance_cm` | `formationInPositionToleranceCm` | `45.0` | `>= 1.0` | Distance threshold for `FormationInPosition` condition |
| `formation_slot_spacing_cm` | `formationSlotSpacingCm` | `140.0` | `>= 10.0` | Default inter-member formation spacing |
| `doorway_etiquette_radius_cm` | `doorwayEtiquetteRadiusCm` | `160.0` | `>= 10.0` | Trigger distance for opposing-actor doorway yield |
| `doorway_yield_lateral_cm` | `doorwayYieldLateralCm` | `65.0` | `>= 5.0` | Rightward sidestep offset for yielding actor |
| `doorway_shoulder_turn_deg` | `doorwayShoulderTurnDeg` | `45.0` | `[0.0, 90.0]` | Torso shoulder turn angle while yielding |
| `doorway_yield_hold_sec` | `doorwayYieldHoldSec` | `0.85` | `>= 0.05` | Hold time before yielding actor resumes path |
| `walk_and_talk_lead_cm` | `walkAndTalkLeadCm` | `130.0` | `>= 10.0` | Ideal companion lead distance ahead of player |
| `walk_and_talk_max_ahead_cm` | `walkAndTalkMaxAheadCm` | `280.0` | `>= 20.0` | Distance beyond which companion slows & looks back |
| `walk_and_talk_player_stop_pause_sec` | `walkAndTalkPlayerStopPauseSec` | `0.45` | `>= 0.05` | Player standstill time before companion pauses dialogue & looks back |
| `braking_distance_cm` | `brakingDistanceCm` | `150.0` | `>= 5.0` | Distance inside which `LocomotionWarpHint::warpWindowActive = 1` |
| `camera_cheat_open_angle_deg` | `cameraCheatOpenAngleDeg` | `110.0` | `[10.0, 175.0]` | Open wedge facing camera in `ConversationalSemiCircleCheatedToCamera` |
| `env_cost_light_weight` | `envCostLightWeight` | `1.0` | `>= 0.0` | Weight on luminance term in `evaluateEnvironmentalSegmentCost` |
| `env_cost_acoustic_weight` | `envCostAcousticWeight` | `1.0` | `>= 0.0` | Weight on surface acoustic dB term |
| `env_cost_scent_weight` | `envCostScentWeight` | `1.0` | `>= 0.0` | Weight on upwind scent exposure term |
| `env_cost_shelter_weight` | `envCostShelterWeight` | `1.0` | `>= 0.0` | Weight on rain shelter overhang term |
| `parallel_min_actors` | `parallelMinActors` | `64` | `>= 1` | Minimum actor count to engage 18-core kinematics dispatch |
| `auto_grow_capacity` | `autoGrowCapacity` | `true` | `bool` | Allows registration-time pool growth |

### 8.3 `encounter_choreographer_config.json` (`AI/Choreography/EncounterChoreographer`)

| JSON Key | C++ Field (`EncounterChoreographerConfig`) | Default | Validator | Effect & Tuning Guidance |
| :--- | :--- | :-: | :--- | :--- |
| `schema_version` | *(checked)* | `1` | `== 1` | Strict schema version gate |
| `max_cascade_depth` | `maxCascadeDepth` | `4` | `>= 1` | Max same-tick trigger-to-signal cascade passes |
| `max_actors` | `maxActors` | `1024` | `>= 1` | Pre-reserved spatial scratch & policy array capacity |
| `max_emitted_signals_per_step` | `maxEmittedSignalsPerStep` | `512` | `>= 1` | Zero-alloc signal scratch vector capacity |
| `max_emitted_cues_per_step` | `maxEmittedCuesPerStep` | `512` | `>= 1` | Zero-alloc cue scratch vector capacity |
| `max_paired_beats` | `maxPairedBeats` | `64` | `>= 1` | Pre-reserved `PairedBeatRuntime` pool |
| `max_interruption_snapshots` | `maxInterruptionSnapshots` | `256` | `>= 1` | Pre-reserved `ActorResumeSnapshot` slots (`32 B` each) |
| `reassignment_search_radius_cm` | `reassignmentSearchRadiusCm` | `4000.0` | `>= 50.0` | Max search distance (`40 m`) for `ReassignVacatedRoleToAlly` |
| `parallel_min_actors` | `parallelMinActors` | `64` | `>= 1` | Minimum actor count for parallel batch execution |
| `worker_threads` | `workerThreads` | `0` | `>= 0` | `0` = single-thread in `step()` / auto all-cores in `stepBatchParallel()` |
| `enable_event_bus_bridge` | `enableEventBusBridge` | `true` | `bool` | Publishes `Choreography{Cue,Signal,Alert}Event` when `eventBus != nullptr` |
| `strict_json_encounter_validation` | `strictJsonEncounterValidation` | `true` | `bool` | Enforces strict RFC 8259 validation on `loadEncounterFromJson()` |

### 8.4 `encounter_templates_and_auditor_config.json` (`AI/Choreography/EncounterTemplatesAndAuditor`)

| JSON Key | C++ Field (`EncounterTemplatesAndAuditorConfig`) | Default | Validator | Effect & Tuning Guidance |
| :--- | :--- | :-: | :--- | :--- |
| `schema_version` | *(checked)* | `1` | `== 1` | Strict schema version gate |
| `max_audit_issues` | `maxAuditIssues` | `512` | `>= 1` | Cap on collected `EncounterAuditIssue` diagnostics |
| `max_feedback_cycle_depth` | `maxFeedbackCycleDepth` | `16` | `>= 2` | Max DFS traversal depth for zero-cooldown cycle detector |
| `warn_on_orphan_signals` | `warnOnOrphanSignals` | `true` | `bool` | Report emitted-unused and consumed-unemitted signals |
| `warn_on_unreachable_phases` | `warnOnUnreachablePhases` | `true` | `bool` | Report unreachable phase rules and permanently disabled rules |
| `error_on_deadlocked_barriers` | `errorOnDeadlockedBarriers` | `true` | `bool` | Treat deadlocked beats/waypoints as `Error` (failing `passed()`) |
| `error_on_zero_cooldown_feedback_loops` | `errorOnZeroCooldownFeedbackLoops` | `true` | `bool` | Treat unbounded trigger signal cycles as `Error` |
| `default_walk_and_talk_lead_cm` | `defaultWalkAndTalkLeadCm` | `135.0` | `>= 10.0` | Fallback lead distance for `createWalkAndTalkScene` |
| `default_overwatch_bound_dist_cm` | `defaultOverwatchBoundDistCm` | `450.0` | `>= 50.0` | Fallback tier spacing for `createBoundingOverwatchSquad` |
| `default_guard_handover_duration_sec` | `defaultGuardHandoverDurationSec` | `2.5` | `>= 0.1` | Fallback salute duration for `createChangingOfTheGuard` |
| `default_ambush_predictive_horizon_sec` | `defaultAmbushPredictiveHorizonSec` | `1.2` | `>= 0.05` | Fallback lookahead for `createPredictiveStealthAmbush` |
| `default_boss_phase_count` | `defaultBossPhaseCount` | `3` | `>= 1` | Default phase count metadata for boss blueprints |

### 8.5 Shipped Curated Subsystem Presets (`Engine/Presets/Subsystems/Choreography/`)

Apply any preset with `ConfigRegistry::addOverrideSearchRoot(presetDir)` before calling `ChoreographyBundleConfig::loadAllFromRegistry(reg)`:

| Preset Pack | Key Overrides Applied | Intended Gameplay Scenario |
| :--- | :--- | :--- |
| **`StealthPatrol_BranchingSenses`** | `default_sound_min_db=34.0`, `default_sight_min_confidence=0.3`, `default_scent_min_concentration=0.08`, `default_suspicion_threshold=0.35`, `default_hysteresis_band=0.18`, `default_predictive_horizon_sec=1.8`, `max_branches_per_waypoint=12`, `gait_speed_sneak=100`, `gait_speed_walk=140`, `env_cost_{light=1.8, acoustic=2.0, scent=1.6}`, `max_cascade_depth=6`, `reassignment_search_radius_cm=5000.0` | Sensitive stealth patrols with organic weighted branching, deep sensory triggers, and shadow/quiet/downwind routing |
| **`BossArena_MultiPhaseBlocking`** | `max_phases=64`, `default_music_bpm=132.0`, `default_music_beat_tolerance_sec=0.05`, `enable_trace_recording=true`, `max_blocking_marks=512`, `max_synced_beats=256`, `default_mark_tolerance_cm=15.0`, `gait_speed_sprint=680`, `gait_speed_strafe_ready=260`, `turn_rate_rad_per_sec=9.5`, `braking_distance_cm=190`, `max_cascade_depth=8`, `max_emitted_cues_per_step=1024`, `default_boss_phase_count=4`, `max_feedback_cycle_depth=24` | Tight-tolerance multi-phase boss arenas with beat-quantized signature attacks, deep trigger cascades, and live trace capture |
| **`EscortCompanion_ElasticFormation`** | `max_actors=256`, `max_paired_beats=96`, `max_walk_and_talk_pairs=64`, `formation_catch_up_speed_scale=1.55`, `formation_slow_down_band_cm=160`, `formation_narrow_corridor_threshold_cm=240`, `formation_in_position_tolerance_cm=35`, `formation_slot_spacing_cm=115`, `doorway_etiquette_radius_cm=185`, `doorway_yield_lateral_cm=75`, `walk_and_talk_lead_cm=140`, `walk_and_talk_max_ahead_cm=260`, `walk_and_talk_player_stop_pause_sec=0.35`, `camera_cheat_open_angle_deg=120.0`, `default_debounce_sec=0.08`, `default_hysteresis_band=0.12` | Responsive companion walk-and-talk, tight protective escort formations, generous doorway courtesy, and wide camera-cheated conversational staging |
| **`LivingTown_TimedRoutines`** | `max_triggers=2048`, `max_conditions=8192`, `max_actions=8192`, `max_spatial_entities=2048`, `max_paths=512`, `max_blocking_marks=512`, `max_actors=2048`, `max_emitted_signals_per_step=1024`, `parallel_min_triggers=32`, `parallel_min_actors=32`, `default_debounce_sec=0.25`, `default_arrival_radius_cm=45`, `gait_speed_walk=135`, `env_cost_shelter_weight=2.4`, `default_guard_handover_duration_sec=3.0` | 2,048-citizen living towns with schedule/time-of-day handovers, storm-shelter routing, and aggressive 18-core parallel dispatch |

---

## 9. Compilable End-to-End C++20 Production Recipes

### Recipe A: Opt-In Registry Bootstrap, EventBus Bridge & Zero-Alloc 18-Core Loop

```cpp
#include "Engine/AI/Choreography/EncounterChoreographer.hpp"
#include "Engine/AI/Choreography/EncounterTemplatesAndAuditor.hpp"

#include <cstdio>
#include <filesystem>

using namespace engine::ai::choreography;

int runChoreographySession(const std::filesystem::path& engineRoot) {
    // 1. Load mirrored configs with optional subsystem preset overlay
    engine::core::ConfigRegistry reg(engineRoot);
    reg.addOverrideSearchRoot(
        engineRoot / "Engine/Presets/Subsystems/Choreography/StealthPatrol_BranchingSenses");

    auto bundleRes = ChoreographyBundleConfig::loadAllFromRegistry(reg);
    auto auditorCfgRes = EncounterTemplatesAndAuditorConfig::loadDefaultConfig(reg);
    if (!bundleRes || !auditorCfgRes) {
        return 1;
    }

    // 2. Construct opt-in choreographer and wire typed EventBus channels
    EncounterChoreographer choreo(bundleRes.value());
    engine::events::EventBus bus;
    bus.registerEvent<ChoreographyCueEvent>();
    bus.registerEvent<ChoreographySignalEvent>();
    bus.registerEvent<ChoreographyAlertEvent>();

    // 3. Populate a predictive stealth ambush blueprint (3 actors, synced beat, phase rules)
    PredictiveStealthAmbushDesc ambush{};
    ambush.killZoneCenterCm = V3{600.0f, 0.0f, 0.0f};
    ambush.predictiveHorizonSec = 1.8f;
    createPredictiveStealthAmbush(choreo, ambush, *auditorCfgRes.value());

    // 4. Cook-time / pre-flight static audit gate (0 deadlocks, 0 cycles, 0 dangling refs)
    const EncounterAuditReport audit = auditEncounterChoreography(choreo, *auditorCfgRes.value());
    if (!audit.passed()) {
        for (const auto& issue : audit.issues) {
            std::fprintf(stderr, "[Audit] %s: %s\n",
                         issue.subjectName.c_str(), issue.message.c_str());
        }
        return 2;
    }

    // 5. Finalize flat-pool rule sort & scratch reservations -> guarantees 0 steady-state allocs!
    choreo.prepareForExecution();

    // 6. Steady-state deterministic tick (1T == 18T bit-exact)
    SpatialEntitySnapshot player{};
    player.entityId = 1u;
    player.posCm[0] = 240.0f;
    player.velCmps[0] = 320.0f; // Approaches killZone [380..820] within 0.44 s (< 1.8 s horizon!)
    player.speedCmps = 320.0f;

    EncounterStepInput stepIn{};
    stepIn.externalEntities = std::span(&player, 1u);
    stepIn.worldTimeOfDayHours = 22.5f;
    stepIn.musicBpm = 120.0f;

    const uint32_t cores = allCoreTeam().maxThreads();
    for (int tick = 0; tick < 120; ++tick) {
        stepIn.musicClockSec = static_cast<float>(tick) * (1.0f / 60.0f);
        choreo.stepBatchParallel(1.0f / 60.0f, stepIn, cores, &bus);
        (void)bus.flush([](engine::events::DomainId, engine::events::SimTimeNs) {});

        // Feed anticipatory LocomotionWarpHint into animation / motion-warping layer
        if (const auto* flanker = choreo.pathing().findActor(ambush.flankerActorId)) {
            const LocomotionWarpHint warp = flanker->locomotionWarpHint();
            (void)warp;
        }
        player.posCm[0] += player.velCmps[0] * (1.0f / 60.0f);
    }
    return 0;
}
```

### Recipe B: Multi-NPC Theatrical Composition (Walk-and-Talk + Dynamic Cover + Overwatch + Mid-Fight Role Reassignment)

```cpp
#include "Engine/AI/Choreography/EncounterChoreographer.hpp"
#include "Engine/AI/Choreography/EncounterTemplatesAndAuditor.hpp"

#include <array>

using namespace engine::ai::choreography;

void buildCombinedTheatricalEncounter(EncounterChoreographer& choreo) {
    choreo.triggers().setInitialPhase(EncounterPhaseId::Ambient);

    // 1. Companion Walk-and-Talk leading into a camera-cheated conversational semi-circle
    WalkAndTalkSceneDesc wt{};
    wt.pairId = 1u;
    wt.companionActorId = 10u;
    wt.startPosCm = V3{120.0f, 0.0f, 0.0f};
    wt.endPosCm = V3{1400.0f, 0.0f, 0.0f};
    wt.conversationEndCenterCm = V3{1460.0f, 0.0f, 0.0f};
    createWalkAndTalkScene(choreo, wt);

    // 2. Dynamic relative cover mark that auto-relocates if destructible cover shatters
    choreo.addBlockingMark(BlockingMark::makeRelative(
        "DynamicFlankCover", RelativeAnchorKind::BehindCoverFromTarget,
        220.0f, 0.0f, BlockingPosture::WallCover, NpcGesture::CrouchCover));

    // 3. Two-fireteam cover-to-cover Bounding Overwatch squad (auto-swaps suppressing/bounding)
    BoundingOverwatchSquadDesc ow{};
    ow.groupId = 2u;
    ow.squadId = 7u;
    ow.fireteamAIds = {21u, 22u};
    ow.fireteamBIds = {23u, 24u};
    ow.startOriginCm = V3{1600.0f, 400.0f, 0.0f};
    ow.objectivePosCm = V3{3200.0f, 400.0f, 0.0f};
    ow.boundStepCm = 400.0f;
    ow.coverTiers = 4u;
    createBoundingOverwatchSquad(choreo, ow);

    // 4. Schmitt-hysteresis suspicion escalation (rises >= 0.65, never chatters until <= 0.30)
    choreo.addTrigger(
        TriggerBuilder("SquadEscalation")
            .inPhase(EncounterPhaseId::Ambient)
            .allOf()
            .whenSuspicionAbove(0.50f, 21u)
            .withHysteresis(0.65f, 0.30f)
            .sustainedFor(0.35f)
            .latched(true)
            .withPriority(150)
            .thenTransitionPhase(EncounterPhaseId::CombatPhase1)
            .thenAlertSquad(7u, engine::ai::AlertState::Combat, V3{1400.0f, 0.0f, 0.0f}, 0.8f)
            .thenMoveToBlockingMark(10u, "DynamicFlankCover",
                                    static_cast<int32_t>(MovementGait::Sprint))
            .build());

    choreo.prepareForExecution();
}
```

### Recipe C: Zero-Alloc NavMesh Callback + Environmental Path-Cost Modulator + Strict JSON Loader

```cpp
#include "Engine/AI/Choreography/EncounterChoreographer.hpp"

using namespace engine::ai::choreography;

struct NavBridgeContext {
    const DynamicStagingContext* staging = nullptr;
    const NpcPathAndBlockingConfig* cfg = nullptr;
};

// Zero-alloc PathRouteCallback: redirects waypoint segment toward lower-cost dark/quiet/downwind waypoint
static bool routeThroughStealthNav(void* userCtx, uint32_t /*actorId*/,
                                   V3 currentPosCm, V3 goalPosCm, V3& outNextSteerCm) noexcept {
    const auto* nav = static_cast<const NavBridgeContext*>(userCtx);
    const V3 directMid{0.5f * (currentPosCm.x + goalPosCm.x),
                       0.5f * (currentPosCm.y + goalPosCm.y), goalPosCm.z};
    const V3 shadowDetour{directMid.x, directMid.y + 180.0f, directMid.z};

    const EnvironmentalPathPreferences stealthPrefs{1.0f, 1.0f, 1.0f, 0.8f};
    const EnvironmentalPathSample directSample{directMid, 1200.0f, 68.0f, 0.0f};
    const EnvironmentalPathSample detourSample{shadowDetour, 4.0f, 24.0f, 1.0f};

    const float cDirect = evaluateEnvironmentalSegmentCost(
        directSample, stealthPrefs, *nav->staging, *nav->cfg);
    const float cDetour = evaluateEnvironmentalSegmentCost(
        detourSample, stealthPrefs, *nav->staging, *nav->cfg);

    outNextSteerCm = (cDetour < cDirect) ? shadowDetour : goalPosCm;
    return true;
}

engine::core::ConfigResult<engine::fx::Unit> loadAndWireJsonEncounter(
    EncounterChoreographer& choreo, std::string_view jsonText, NavBridgeContext& navCtx) {
    auto res = choreo.loadEncounterFromJson(jsonText, "courtyard_ambush.json");
    if (!res) return res;
    choreo.pathing().setNavRouteCallback(PathRouteCallback{&routeThroughStealthNav, &navCtx});
    choreo.prepareForExecution();
    return res;
}
```

---

## 10. Determinism (`1T == 18T`), Zero-Alloc Guarantees, API Catalog & Troubleshooting Runbook

### Bit-Exact `1T == 18T` Parallelism & Zero-Alloc Invariants

1. **Disjoint Worker Writes in `TriggerWorld::step`:** When `requestedThreads != 1 && nRules >= parallelMinTriggers`, `allCoreTeam().parallelForDeterministic(nRules, evaluateRule)` assigns each rule index `r` exclusive writes to `ruleStates_[r]`, its slice `condStates_[condOffset .. condOffset+condCount)`, and its pre-sliced `occupancyPool_[occOffset .. occOffset+occCap)`. Neither global signals, nor the blackboard, nor phase state, nor `FiredActionBuffer` are mutated inside parallel workers.
2. **Deterministic Serial Reduction:** Immediately after the parallel barrier, `TriggerWorld::step` iterates `sortedRuleOrder_` (`priority DESC`, ties `ruleIndex ASC`) on a single thread to collect `FiredActionRecord`s, apply immediate blackboard/enable/phase mutations, and append `ChoreographyTraceEntry` records. Thus two rules with identical priority always fire in exact registration order regardless of core count.
3. **Disjoint Worker Writes in `NpcPathAndBlockingSystem::step`:**
   - **Pass 1 (Pre-pass, serial):** Resolves dynamic relative marks, formation slots, walk-and-talk pacing, and overwatch targets.
   - **Pass 2 (Kinematics, 18T `parallelForDeterministic` when `nActors >= parallelMinActors`):** Each worker owns exclusively `actors_[i]` and `perActorEvents_[i]`, using deterministic SplitMix64 `deterministicUnitFloat(...)` for `WeightedBranching` — zero shared RNG state!
   - **Pass 3 (Post-pass, serial in slot order `0..nActors-1`):** Drains `perActorEvents_[i]` into `waypointArrivals_`, `markArrivals_`, and `emittedSignals_`, then runs doorway yield etiquette, synced beat barrier checks, and overwatch team swaps.
4. **Zero-Alloc Steady-State Contract:** Always call `choreo.prepareForExecution()` after registration and before steady-state stepping. All runtime scratch buffers (`firedActions_`, `spatialScratch_`, `currentSignals_`, `nextCascadeSignals_`, `deferredSignals_`, `stepEmittedSignals_`, `stepEmittedCues_`, `stepEmittedAlerts_`, `resumeSnapshots_`, `reassignments_`) check `size() < capacity()` before `push_back` so steady-state ticks never allocate (verified to **`0` allocations over 60 ticks × 1,024 actors × 256 triggers** on both `1T` and `18T` in Test Suite 8).

### Complete API Quick-Reference Catalog

| Header | Public Functions, Classes & Structs |
| :--- | :--- |
| `UniversalTriggerSystem.hpp` | `hashId`, `clamp01`, `wrapAngleRad`, `toPhaseU32`, `customPhaseId`, `phaseDefaultName`, `ChoreographyCueEvent`, `ChoreographySignalEvent`, `ChoreographyAlertEvent`, `UniversalTriggerSystemConfig`, `EncounterPhaseId`, `VolumeShape`, `SpatialVolume` (`makeBox`, `makeSphere`, `makeCapsule`, `makeCylinder`, `makeSightCone`, `containsPoint`, `sweptIntercept`), `SpatialEntityFilter`, `TriggerConditionKind` (39 values), `CompareOp`, `TriggerCombinator` (5 values), `TriggerActionKind` (18 values), `TriggerCondition`, `TriggerAction`, `SpatialEntitySnapshot`, `ActorPerceptionSnapshot`, `Sound/Scent/Touch/TasteStimulusInput`, `BrokenPartEventInput`, `WaypointArrivalEvent`, `BlockingMarkArrivalEvent`, `WeatherSnapshot`, `CameraFrustumSnapshot`, `TriggerEvalContext`, `FiredActionRecord`, `FiredActionBuffer`, `TraceEventKind`, `ChoreographyTraceEntry`, `ChoreographyTraceRecorder`, `TriggerRuleDesc`, `TriggerBuilder`, `PhaseDefinition`, `TriggerWorld` (`configure`, `registerPhase`, `setInitialPhase`, `addTrigger`, `setRuleEnabled`, `setBlackboardFloat`, `blackboardFloat`, `startCountdown`, `prepareForExecution`, `step`, `exportMermaidStateDiagram`, `exportMermaidFlowchart`, `exportDotGraph`) |
| `NpcPathAndBlockingSystem.hpp` | `NpcPathAndBlockingConfig`, `PathPlaybackMode`, `MovementGait`, `FacingMode`, `NpcGesture`, `BlockingPosture`, `FormationPreset`, `RelativeAnchorKind`, `OverwatchRole`, `PlantFootHint`, `ActorChoreoMode`, `PathRouteCallback`, `WaypointBranch`, `WaypointDesc`, `NpcMovementPath`, `NpcPathBuilder`, `CoverSegmentRef`, `LightSourceRef`, `DynamicStagingContext`, `BlockingMark` (`makeStatic`, `makeRelative`), `SyncedBeatAssignment`, `SyncedBlockingBeatDesc`, `FormationMemberDesc`, `FormationGroupDesc`, `WalkAndTalkDesc`, `BoundingOverwatchDesc`, `EnvironmentalPathPreferences`, `EnvironmentalPathSample`, `LocomotionWarpHint`, `ChoreographyActorState`, `sampleCatmullRom`, `deterministicUnitFloat`, `evaluateEnvironmentalSegmentCost`, `NpcPathAndBlockingSystem` (`configure`, `setNavRouteCallback`, `addPath`, `addBlockingMark`, `addSyncedBeat`, `addFormation`, `addWalkAndTalk`, `addBoundingOverwatch`, `registerActor`, `assignPath`, `jumpToWaypoint`, `moveToBlockingMark`, `startSyncedBeat`, `reassignBeatActor`, `assignFormationPreset`, `setFormationCorridorWidth`, `setActorCorridorWidth`, `setActorGait`, `setActorGesture`, `setActorPosture`, `setSquadAlertState`, `switchOverwatchMode`, `notifySignal`, `step`, `resolvedMark`) |
| `EncounterChoreographer.hpp` | `EncounterChoreographerConfig`, `ChoreographyBundleConfig` (`loadAllFromRegistry`), `InterruptionPolicy`, `ActorResumeSnapshot`, `RoleReassignmentRecord`, `PairedBeatKind`, `PairedBeatDesc`, `PairedBeatRuntime`, `ChoreographyActorDesc`, `EncounterStepInput`, `EncounterChoreographer` (`configure`, `addPath`, `addBlockingMark`, `addSyncedBeat`, `addFormation`, `addWalkAndTalk`, `addBoundingOverwatch`, `addTrigger`, `addPairedBeat`, `startPairedBeat`, `spawnActor`, `notifyActorInterrupted`, `resumeActorChoreography`, `emitSignal`, `emitSignalHash`, `prepareForExecution`, `step`, `stepBatchParallel`, `loadEncounterFromJson`, `memoryBytesPerActor`) |
| `EncounterTemplatesAndAuditor.hpp` | `EncounterTemplatesAndAuditorConfig`, `WalkAndTalkSceneDesc`, `createWalkAndTalkScene`, `BoundingOverwatchSquadDesc`, `createBoundingOverwatchSquad`, `ChangingOfTheGuardDesc`, `createChangingOfTheGuard`, `PredictiveStealthAmbushDesc`, `createPredictiveStealthAmbush`, `MultiPhaseBossDesc`, `createMultiPhaseBossChoreography`, `AuditIssueSeverity`, `AuditIssueKind`, `EncounterAuditIssue`, `EncounterAuditReport`, `auditEncounterChoreography` |

### Verification Matrix (`OrraMetal/tests/NpcChoreographyAndTriggersTest.cpp`)

| Suite | Coverage Verified | Hard Assertions Enforced |
| :-: | :--- | :--- |
| **1** | Mirrored configs, upward overrides, 4 presets, negative schema controls | `max_triggers=4096`, `max_waypoints_per_path=512`, `max_blocking_marks=1024` (`autoGrowCapacity=false`); all 4 preset overrides; `SchemaVersionMismatch` & `UnknownKey` fail loudly |
| **2** | Full trigger gamut, combinators, hysteresis, sustained, predictive, statecharts, trace/Mermaid | All condition families; `ProjectedEnterVolumeWithinSec` fires BEFORE `EnterVolume`; Schmitt suppresses chatter until `<= 0.30`; `OrderedSequence` rejects `B->A` & expired gap; `Combat` parent active in `CombatPhase1` while `CombatPhase3` skipped; valid `stateDiagram-v2` / `flowchart TD` / `digraph` export |
| **3** | Paths, dwell, signal hold, weighted branching, environmental cost, warp hints | `LocomotionWarpHint` activates inside `150 cm`; dwell + `InspectClue`; infinite hold until `GateOpened`; 2-world identical SplitMix64 branching; stealth env cost `3x` cheaper than exposed path |
| **4** | Synced beats, dynamic relative marks, camera-cheated semi-circle | Fast sprinter holds `WallCover` >= 1.25 s until slow sneaker arrives, then BOTH advance on exact `BeatReady` tick; broken cover relocates `BehindCoverFromTarget`; 180° camera flip rotates cheated semi-circle |
| **5** | Elastic formations, doorway etiquette, walk-and-talk, bounding overwatch | 5-unit `Wedge` collapses to `Column` in `160 cm` alley (`maxLat < 25 cm`) & re-fans in `900 cm` courtyard; rank 1 yields (`shoulderTurnRad > 0.3`) while rank 2 passes; companion sprints & pauses (`dialoguePacingFactor == 0`); fireteams A/B auto-swap cover |
| **6** | Lantern Ambush C++ == JSON parity, dynamic role reassignment, paired beats | Bit-exact `std::memcmp == 0` between C++ and JSON encounters + EventBus `>= 3` committed events; downed archer (`41`) auto-replaced by backup (`42`) completing beat; `ChangingOfTheGuard` handover + departure |
| **7** | 5 blueprint factories & static auditor | All 5 factories pass `auditEncounterChoreography()` with 0 errors; all 4 injected bugs (deadlock, orphan signal, unreachable phase, zero-cooldown feedback loop) caught |
| **8** | 1,024 actors × 256 triggers 18-core determinism, zero allocs, memory audit | `sizeof(ChoreographyActorState) <= 192 B` (`176 B`), `memoryBytesPerActor() < 350 B` (`269 B`), `allocs1T == 0`, `allocsNT == 0`, bit-exact `std::memcmp == 0` across all 1,024 actors |

### Studio Troubleshooting Runbook

| Symptom | Root Cause | Diagnostic Check | Fix |
| :--- | :--- | :--- | :--- |
| **Trigger fires repeatedly on noisy suspicion / sound SPL** | Missing Schmitt deadband or `latched(true)` on analog condition | Enable `enable_trace_recording=true`, inspect `HysteresisRise`/`HysteresisFall` entries | Add `.withHysteresis(rise, fall)` with `rise - fall >= 0.15` (and/or `.sustainedFor(sec)` + `.latched(true)`) |
| **`OrderedSequence` (`A -> B`) never fires** | `B` arrived before `A`, both fired on same tick without advancing, or gap exceeded `maxGapSec` | Check `RuleRuntimeState::seqProgress` and `seqStepElapsedSec` | Raise `orderedSequence(maxGapSec)` or ensure `A` and `B` occur on distinct ticks (`>= 1` step apart) |
| **Synced blocking beat stalls forever** | One actor missing, incapacitated without reassignment, `releaseSignalHash` unemitted, or `requireOffScreenEntry` permanently in frustum | Run `auditEncounterChoreography()`; inspect `kFlagAtMark` & `kFlagWaitingOffScreen` | Fix `DeadlockedBlockingBarrier` reported by auditor; set `InterruptionPolicy::ReassignVacatedRoleToAlly` on beat actors |
| **Same-tick signal cascade drops downstream trigger** | Cascade depth exceeded `max_cascade_depth` (`4`) or zero-cooldown loop saturated passes | Check `stepEmittedSignals()` vs `cfg_.maxCascadeDepth` and run `auditEncounterChoreography()` | Fix `InfiniteZeroCooldownFeedbackLoop` (add `cooldownSec > 0`, `oneShot()`, or `latched(true)`) or raise `max_cascade_depth` (e.g., `8` in Boss preset) |
| **Heap allocations appear during steady-state `step()`** | Forgot `prepareForExecution()`, or `rules_`/`actors_` exceeded configured capacity with `auto_grow_capacity=true` | Run `measureAllocs` hook around 60 ticks | Call `choreo.prepareForExecution()` before the loop and size `max_triggers`, `max_actors`, `max_spatial_entities` in JSON config |
| **Two NPCs deadlock in a narrow hallway** | `corridorWidthCm` left at default `1000 cm` so doorway etiquette never triggers | Check `actor->corridorWidthCm <= formationNarrowCorridorThresholdCm` (`220 cm`) | Call `pathing().setActorCorridorWidth(id, widthCm)` from navmesh clearance queries |
| **Walk-and-talk companion ignores player stops** | `staging.playerStoppedSec` or `staging.playerSpeedCmps` not updated in `EncounterStepInput::staging` | Inspect `actor->dialoguePacingFactor` and `WalkAndTalkRuntime::waitingForPlayer` | Populate `playerPosCm`, `playerForward`, `playerSpeedCmps`, and accumulated `playerStoppedSec` every tick |
| **Dynamic `BehindCoverFromTarget` mark does not move when cover breaks** | `CoverSegmentRef::intact` still `1` in `staging.coverSegments` | Inspect `pathing().resolvedMark(hash)->posCm` | Set `intact = 0` on destroyed cover segments before `step()` |
| **`loadEncounterFromJson()` fails with `UnknownKey` or `RangeViolation`** | Strict RFC 8259 schema rejects typos, unsupported JSON condition/action kinds, or `faction_id > 31` | Print `res.error().format()` (reports exact line/column/field) | Match exact enum spellings in Section 6; author exotic conditions (e.g., `OnMusicBeatQuantized`) via C++ `TriggerBuilder` |
| **18-core run diverges from 1-core baseline** | External `PathRouteCallback` mutates shared state or reads non-deterministic global RNG | Compare `actors()` via `std::memcmp` between `requestedThreads=1` and `allCoreTeam().maxThreads()` | Make `PathRouteCallback` pure read-only on `userCtx` and derive all randomness from `deterministicUnitFloat()` |
