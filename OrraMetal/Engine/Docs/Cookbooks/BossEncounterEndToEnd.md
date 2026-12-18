# Cookbook 1: Building a Multi-Part Boss Encounter End-to-End (Decima / Sekiro Caliber)

> **Scope:** Complete cross-subsystem engineering blueprint for building a multi-phase, destructible-armor, adaptive-AI boss encounter in OrraMetal. Wires together **Entity Composition** (`CoreFile` Resources vs. 8-byte `ecs::Entity` Instances), **Multi-Rate `SystemScheduler` Domains** with typed `fx::Effect` contracts, **HTN + 4-Ply MCTS `TacticalLookaheadPlanner` + `OpponentHabitModel` + 5-Sense `SensoryCortex` + `PacingDirector`**, **`ActionTimeline` + `PostureAndClash` + `PartBreakSystem` + Biomechanical `DamageModel` + `AbilitySystem`**, **Featherstone/Euphoria Ragdoll Detachment & Additive Recoil**, **`ProceduralFoley` + `AcousticPropagation` + `DynamicMixAndMusic`**, **`CameraDirector` Lock-On / Trauma / Rack-Focus**, and **`AtomicSaveJournal` + `LongReplayDesyncBisector`** deterministic checkpointing.
>
> **Companion Reference Manuals:** [EntityAndComponentModel.md](../Core/EntityAndComponentModel.md) · [EffectsEventBusAndScheduling.md](../Core/EffectsEventBusAndScheduling.md) · [HtnPlannerAndCoreTactics.md](../AI/HtnPlannerAndCoreTactics.md) · [LivingWorldALifeAndArena.md](../AI/LivingWorldALifeAndArena.md) · [ComposableFiveSensesAndCortex.md](../AI/Senses/ComposableFiveSensesAndCortex.md) · [CombatTimelinePostureAndPartBreak.md](../Combat/CombatTimelinePostureAndPartBreak.md) · [AbilitySystemManual.md](../Gameplay/AbilitySystemManual.md) · [RigidSolverJointsAndArticulations.md](../Physics/Rigid/RigidSolverJointsAndArticulations.md) · [ArticulatedAndEuphoriaRagdolls.md](../Physics/Ragdoll/ArticulatedAndEuphoriaRagdolls.md) · [SpatialAudioAndAcousticPropagation.md](../Audio/SpatialAudioAndAcousticPropagation.md) · [CinemaCameraOpticsAndFilm.md](../Camera/CinemaCameraOpticsAndFilm.md) · [PersistenceReplayAndNetSync.md](../Persistence/PersistenceReplayAndNetSync.md)

---

## Table of Contents

1. [Master Architecture, Frame Event Flow & Boss State Machine](#1-master-architecture-frame-event-flow--boss-state-machine)
2. [Entity Composition: Immutable Resources vs. Mutable Runtime Instances](#2-entity-composition-immutable-resources-vs-mutable-runtime-instances)
3. [Independent Multi-Rate `SystemScheduler` Domains & Typed `fx::Effect` Contracts](#3-independent-multi-rate-systemscheduler-domains--typed-fxeffect-contracts)
4. [Boss Brain: 5-Sense `SensoryCortex`, HTN `WorldState`, 4-Ply MCTS, `OpponentHabitModel` & `PacingDirector`](#4-boss-brain-5-sense-sensorycortex-htn-worldstate-4-ply-mcts-opponenthabitmodel--pacingdirector)
5. [Precision Melee Combat: `ActionTimeline`, `PostureAndClash`, `PartBreakSystem`, `DamageModel` & `AbilitySystem`](#5-precision-melee-combat-actiontimeline-postureandclash-partbreaksystem-damagemodel--abilitysystem)
6. [Featherstone Articulations, Armor Detachment, Euphoria Balance & Synced Riposte Warping](#6-featherstone-articulations-armor-detachment-euphoria-balance--synced-riposte-warping)
7. [Boss Audio: `ProceduralFoley`, Dynamic `AcousticPropagation`, `SpatialAudioEngine` & `DynamicMixAndMusic`](#7-boss-audio-proceduralfoley-dynamic-acousticpropagation-spatialaudioengine--dynamicmixandmusic)
8. [Combat Cinematography: `CameraDirector` Lock-On, `TraumaShake` & Rack-Focus](#8-combat-cinematography-cameradirector-lock-on-traumashake--rack-focus)
9. [Crash-Safe Checkpointing (`AtomicSaveJournal`) & 18-Probe Replay Desync Bisection](#9-crash-safe-checkpointing-atomicsavejournal--18-probe-replay-desync-bisection)
10. [Complete Boss Encounter `ORRA_CONFIG_OVERRIDES` Profile](#10-complete-boss-encounter-orra_config_overrides-profile)
11. [Apple M5 Max Frame-Time & Memory Budget Scorecard](#11-apple-m5-max-frame-time--memory-budget-scorecard)
12. [Boss Encounter QA & Balance Audit Checklist](#12-boss-encounter-qa--balance-audit-checklist)

---

## 1. Master Architecture, Frame Event Flow & Boss State Machine

A Sekiro/Decima-caliber boss fight fails immediately if every subsystem runs in a monolithic 60 Hz `Tick()` loop: 55 ms perfect deflect windows jitter at 60 Hz, 4-ply MCTS stalls combat inputs, arena pillar breaches fail to change room acoustics, and detached armor plates silently desync replays. OrraMetal solves this by giving every domain its own exact rational clock (`engine::tick::TickRate`) and connecting domains **strictly through zero-allocation typed `engine::events::EventBus` channels and `engine::fx::Effect` contracts**.

### 1.1 Cross-Subsystem Boss Encounter Architecture (`flowchart LR`)

```mermaid
flowchart LR
    subgraph RES["Immutable Authored Resources (OCF1 / Zero-Malloc Mount)"]
        R_MOV["ActionMoveResource (Boss & Hero MoveSets)"]
        R_PB["PartBreakArchetype (16 Armor Plates & Weakpoints)"]
        R_RAG["RagdollArchetype + StructuralTopologyResource"]
        R_AUD["AcousticSurfaceMaterial + Music Stems"]
    end

    subgraph SCHED["SystemScheduler Multi-Rate Domains (EventBus + fx::Effect)"]
        D_AI["AiHtnPlanning (20 Hz): SensoryCortex -> HTN WorldState -> OpponentHabitModel -> UtilityScorer -> 4-Ply MCTS -> PacingDirector"]
        D_CMB["InputCombat (120 Hz): ActionTimeline -> Swept Hitboxes -> PostureAndClash -> PartBreakWorld -> DamageModel -> AbilityComponent"]
        D_PHY["RigidPhysics (120 Hz, 2x Substep): ParallelPhysicsWorld + FeatherstoneArticulation + ArticulatedRig + EuphoriaBalance"]
        D_ANM["AnimationIK (60/120 Hz): SyncedInteractionSolver + Additive Recoil + ExertionPostureModifier + AnimNotifyEvaluator"]
        D_FRC["FractureDeformation (0 Hz EventDriven): DestructionWorld Pillar Breach"]
        D_AUD["AudioHaptics (60 Hz): ProceduralFoley + AcousticPropagation + SpatialAudioEngine + DynamicMixGraph + AdaptiveMusicDirector"]
        D_CAM["PresentationRender (Display Hz): CameraDirector (CombatLockOn + TraumaShake + RackFocus)"]
        D_CHK["CheckpointIO (0 Hz EventDriven): AtomicSaveJournal (ORSJ) + LongReplayArchive (ORLR)"]
    end

    R_MOV --> D_CMB
    R_PB --> D_CMB
    R_RAG --> D_PHY
    R_AUD --> D_AUD

    D_AI -- "TacticalPlanCommittedEvent / UtilityGoalChangedEvent" --> D_CMB
    D_CMB -- "CombatImpactEvent / PerfectDeflectEvent / PostureBreakEvent" --> D_PHY
    D_CMB -- "PartDetachedEvent / RiposteExecutedEvent" --> D_CAM
    D_CMB -- "CombatImpactEvent / ElementalSynergyEvent" --> D_AUD
    D_CMB -- "CombatImpactEvent" --> D_FRC
    D_FRC -- "StructureBreachedEvent" --> D_AUD
    D_FRC -- "HtnAlertEvent" --> D_AI
    D_PHY -- "RigidContactEvent / MemberDetachedEvent" --> D_AUD
    D_PHY -- "Pose + Euphoria State" --> D_ANM
    D_ANM -- "FootstepNotifyEvent / AnimCueNotifyEvent" --> D_AUD
    D_AI -- "PacingPhaseChangedEvent / ContextualResponseEvent" --> D_AUD
    D_CMB -- "CheckpointDirtyEvent (Phase Transition)" --> D_CHK
```

### 1.2 Single Boss Strike → Perfect Deflect → Armor Detach → Pillar Breach Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant AI as AiHtnPlanning (20 Hz)
    participant CMB as InputCombat (120 Hz)
    participant PHY as RigidPhysics (120 Hz)
    participant FRC as FractureDeformation (0 Hz)
    participant AUD as AudioHaptics (60 Hz)
    participant CAM as CameraDirector (Display Hz)
    participant CHK as CheckpointIO (0 Hz)

    AI->>AI: SensoryCortex fuses Sight+Hearing+Seismic -> syncToHtnWorldState
    AI->>AI: OpponentHabitModel sees 4x ParryEarly -> raises feintRate (0.45 cap)
    AI->>CMB: Publish TacticalPlanCommittedEvent (FeintHeavy -> Delayed Overhead)
    CMB->>CMB: ActionTimeline steps Windup -> ActiveHitbox (8-substep swept capsule)
    CMB->>CMB: PostureAndClash::resolveExchange -> PerfectDeflect (<= 55 ms) + LocalTimeDilation
    CMB->>PHY: Emit RagdollRecoilImpulse + PartBreakWorld::applySweptHit -> Pauldron Breaks!
    CMB-->>AUD: Publish PerfectDeflectEvent + PartDetachedEvent + CombatImpactEvent
    CMB-->>CAM: Publish CombatImpactEvent + PartDetachedEvent (TraumaShake + RackFocus)
    PHY->>PHY: ArticulatedRig::detachPart -> Pauldron spawns rigid body + Euphoria StumbleStepping
    PHY->>FRC: Heavy slam hits arena pillar -> Wake 0 Hz FractureDeformation domain
    FRC-->>AUD: Publish StructureBreachedEvent -> AcousticPropagation updates portal & RT60
    AUD->>AUD: AeroacousticWhoosh + Modal Steel Clash + AdaptiveMusicDirector Boss Stinger
    CAM->>CAM: TraumaShake::consumeEvents (trauma^2) + beginRackFocus(bossWeakpoint, 0.28s)
    CMB-->>CHK: Boss HP <= 50% -> Phase 2 Transition -> Publish CheckpointDirtyEvent
    CHK->>CHK: AtomicSaveJournal::commitSlot (F_FULLFSYNC + HW SHA-256/HMAC + .bak0 rotate)
```

### 1.3 Multi-Phase Boss Encounter State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> IdleWatchful : Boss Arena Entered
    IdleWatchful --> Phase1_ArmoredDuel : SensoryCortex Sight/Hearing Cue (CortexFusedCueEvent)

    state Phase1_ArmoredDuel {
        [*] --> NeutralSpacing
        NeutralSpacing --> AdaptiveFeint : OpponentHabitModel Detects Early Parry Spam
        NeutralSpacing --> HeavyCombo : 4-Ply MCTS Selects HeavyStrike / FlankManeuver
        AdaptiveFeint --> ActiveExchange
        HeavyCombo --> ActiveExchange
        ActiveExchange --> ClashDeadlock : Simultaneous Attack <= 65 ms (resolveMutualClash)
        ActiveExchange --> Staggered : Poise Depleted
        ActiveExchange --> GuardBroken : Posture Depleted (1.65s Window)
        ClashDeadlock --> NeutralSpacing : MutualRepel Recoil
        Staggered --> NeutralSpacing : Euphoria StumbleStepping Recovery
        GuardBroken --> RiposteVulnerable : 1.40s Riposte Window Opens
        RiposteVulnerable --> RiposteExecuted : Player Riposte (2.4x Damage + SyncedInteractionWarp)
        RiposteExecuted --> NeutralSpacing : Posture Reset
    }

    Phase1_ArmoredDuel --> PhaseTransition_Checkpoint : Armor Broken (PartDetachedEvent) or HP <= 50%
    PhaseTransition_Checkpoint --> Phase2_EnragedBreach : AtomicSaveJournal Commit + MusicSection::Boss + Pillar Fracture

    state Phase2_EnragedBreach {
        [*] --> AggressivePressure
        AggressivePressure --> ElementalCombo : AbilityComponent (Oil + Fire 2.4x / Wet + Shock 1.85x)
        ElementalCombo --> GuardBrokenP2 : Perfect Deflect Chain
        GuardBrokenP2 --> DeathblowRiposte : Final Posture Break
        AggressivePressure --> EuphoriaRecovery : Heavy Counter Impulse
        EuphoriaRecovery --> AggressivePressure
    }

    Phase2_EnragedBreach --> Defeated_RagdollSettle : Lethal Damage -> Trigger Knockdown + MusicSection::Victory
    Defeated_RagdollSettle --> [*] : AtomicSaveJournal Victory Commit + LongReplayArchive Seal
```

---

## 2. Entity Composition: Immutable Resources vs. Mutable Runtime Instances

OrraMetal enforces a strict Decima separation between **immutable shared authored data** (`CoreFile` `"OCF1"` blobs, `ActionMoveResource`, `PartBreakArchetype`, `RagdollArchetype`, `StructuralTopologyResource`) and **mutable per-actor runtime state** attached to an **8-byte generational `engine::ecs::Entity` handle** (`uint32_t index`, `uint32_t generation`).

- **Zero `AActor`/`UObject` inheritance:** Bosses, players, detached armor plates, and destructible arena pillars are plain `ecs::Entity` IDs composed of POD components in paged sparse sets (`Registry::attach`, never `emplace`).
- **Open message routing (`Entity::dispatch`):** Combat strikes route through prioritized component handlers (`GuardComponent` priority `10` → `EnvironmentalHazardComponent` `15` → `ArmorStackComponent` `20` → `CombatantComponent` `30`) so adding a boss shield phase or elemental oil coat never requires modifying a central `BossCharacter::TakeDamage()` switch statement.

### 2.1 Critical Config Loading Idiom (Watch the 3 `loadEngine<T>` Exceptions!)

Almost every subsystem config exposes `T::loadDefaultConfig(ConfigRegistry&)`. **Three combat/AI/ragdoll configs expose `fromConfig()` ONLY** and must be loaded via `registry.loadEngine<T>(moduleRelPath)`:

| Config Struct | Namespace | Exact Load Call |
| --- | --- | --- |
| `WorldStateConfig` | `engine::ai::htn` | `registry.loadEngine<WorldStateConfig>("AI/HTN/WorldState")` |
| `DamageModelConfig` | `engine::combat` | `registry.loadEngine<DamageModelConfig>("Combat/DamageModel")` |
| `ArticulatedRagdollConfig` | `engine::physics::ragdoll` | `registry.loadEngine<ArticulatedRagdollConfig>("Physics/Ragdoll/ArticulatedRagdoll")` |
| All other Boss configs (`EngineConfig`, `SystemSchedulerConfig`, `ActionTimelineConfig`, `PostureAndClashConfig`, `PartBreakSystemConfig`, `AbilitySystemConfig`, `TacticalLookaheadConfig`, `UtilityAdaptiveAiConfig`, `SensoryCortexConfig`, `CameraDirectorConfig`, `AtomicSaveJournalConfig`, etc.) | Respective namespaces | `T::loadDefaultConfig(registry)` |

### 2.2 Spawning the Multi-Part Boss Entity via Composition & Prefabs

```cpp
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"

using namespace engine;
using namespace engine::gameplay::literals;

struct BossActorComponents {
    ecs::Entity                      entity{};
    combat::ActionTimelineInstance   timeline{};
    combat::PostureState             posture{};
    combat::LocalTimeDilationState   hitstop{};
    uint32_t                         partAssemblyId = 0u;
    gameplay::GameplayTagContainer   tags{};
    gameplay::AttributeSet           attributes{};
    gameplay::AbilityComponent       abilities{};
    uint8_t                          phase = 1u;
};

BossActorComponents spawnMultiPartBoss(
    core::DecimaEngineHost&       host,
    core::ConfigRegistry&         configs,
    combat::PartBreakWorld&       partWorld,
    uint32_t                      bossArmorArchId,
    gameplay::GameplayTagRegistry& tagReg) {

    auto& world = host.entities();

    // 1. Register open-message combat, AI, and ragdoll component handlers once:
    combat::registerCombatComponents(world);
    ai::registerTacticalLookaheadComponents(world);
    ai::registerUtilityAdaptiveComponents(world);

    // 2. Load strict mirrored configs (using loadEngine<T> for DamageModelConfig!):
    const auto timelineCfg = *core::requireConfigOrThrow(combat::ActionTimelineConfig::loadDefaultConfig(configs));
    const auto postureCfg  = *core::requireConfigOrThrow(combat::PostureAndClashConfig::loadDefaultConfig(configs));
    const auto gameplayCfg = *core::requireConfigOrThrow(gameplay::GameplayFrameworkConfig::loadDefaultConfig(configs));
    const auto abilityCfg  = *core::requireConfigOrThrow(gameplay::AbilitySystemConfig::loadDefaultConfig(configs));
    const auto dmgCfg      = *core::requireConfigOrThrow(configs.loadEngine<combat::DamageModelConfig>("Combat/DamageModel"));
    (void)dmgCfg;

    // 3. Create 8-byte generational entity & attach modular POD components (NO inheritance!):
    BossActorComponents boss{};
    boss.entity = world.create();

    world.attach(boss.entity, combat::GuardComponent{});
    world.attach(boss.entity, combat::EnvironmentalHazardComponent{});
    world.attach(boss.entity, combat::ArmorStackComponent{});
    world.attach(boss.entity, combat::CombatantComponent{});
    world.attach(boss.entity, ai::TacticalLookaheadComponent{});
    world.attach(boss.entity, ai::UtilityBrainComponent{});
    world.attach(boss.entity, ai::OpponentModelComponent{});
    world.attach(boss.entity, ai::senses::SensoryPoseComponent::make(
        /*posCm=*/{ 800.f, 0.f, 0.f }, /*fwd=*/{ -1.f, 0.f, 0.f }, /*vel=*/{ 0.f, 0.f, 0.f }, /*team=*/2u));
    world.attach(boss.entity, ai::senses::SightSenseComponent{});
    world.attach(boss.entity, ai::senses::HearingSenseComponent{});
    world.attach(boss.entity, ai::senses::SensoryCortexComponent{});

    // 4. Bind mutable runtime state instances to immutable authored archetypes:
    boss.timeline.configure(timelineCfg);
    boss.posture.maxPosture = postureCfg.defaultMaxPosture * 2.5f; // Boss posture bar: 250
    boss.posture.posture    = boss.posture.maxPosture;
    boss.posture.maxPoise   = postureCfg.defaultMaxPoise * 2.0f;   // Boss hyper-armor poise: 120
    boss.posture.poise      = boss.posture.maxPoise;

    boss.partAssemblyId = partWorld.createAssembly(boss.entity, bossArmorArchId);

    // 5. Hierarchical GameplayTags, Attributes, and Elemental AbilityComponent:
    const auto tagBoss     = tagReg.registerTag("Enemy.Boss.ArmoredVanguard");
    const auto tagArmored  = tagReg.registerTag("State.Armored.PauldronIntact");
    boss.tags.add(tagBoss, tagReg);
    boss.tags.add(tagArmored, tagReg);

    boss.attributes = gameplay::AttributeSet(gameplayCfg);
    boss.attributes.defineAttribute(/*kAttrHealth=*/0u, 2400.0f);
    boss.attributes.defineAttribute(/*kAttrPostureRegen=*/1u, postureCfg.basePostureRegenPerSec);
    boss.abilities.reserveForConfig(abilityCfg);
    return boss;
}
```

---

## 3. Independent Multi-Rate `SystemScheduler` Domains & Typed `fx::Effect` Contracts

Every subsystem in the boss fight declares explicit resource read/write bitmasks (`tick::Resource`) and typed `tick::DomainContract<tick::Emits<...>, tick::Consumes<...>>`. The `SystemScheduler` automatically schedules non-conflicting domains in parallel DAG waves (`0.17 µs/frame` serial, `1.04 µs/frame` parallel across 11 domains, **0 heap allocations**), while `0 Hz EventDriven` domains (`FractureDeformation` and `CheckpointIO`) burn **0.00 µs idle CPU** until woken by an event!

> **Config Cadence Note:** `Engine/Config/Core/system_scheduler_config.json` defaults `animation_ik_hz: 120`, whereas `Engine/Config/Core/engine_config.json` defaults `animation_ik_hz: 60`. In a boss encounter, choose one explicitly in your override profile (`60 Hz` for 60 fps display lock or `120 Hz` for sub-frame blade socket sweeps) so both configs agree.

### 3.1 Boss Domain Cadence & Resource Contract Table

| `tick::Domain` | Cadence (`TickRate`) | Mode | Reads | Writes | Emits / Consumes Events |
| --- | --- | --- | --- | --- | --- |
| `InputCombat` (`0`) | **120 Hz** | `FixedRate` | `PlayerState`, `AnimationPose` | `CombatState` | Consumes `TacticalPlanCommittedEvent`; Emits `CombatImpactEvent`, `PerfectDeflectEvent`, `PostureBreakEvent`, `BladeClashEvent`, `RiposteExecutedEvent`, `PartDetachedEvent`, `CheckpointDirtyEvent` |
| `RigidPhysics` (`1`) | **120 Hz** (2 substeps) | `Substepped` | `CombatState`, `DeformationField` | `RigidBodies` | Consumes `CombatImpactEvent`, `PartDetachedEvent`; Emits `RigidContactEvent`, `MemberDetachedEvent` |
| `AnimationIK` (`2`) | **60 Hz** (or 120 Hz) | `FixedRate` | `RigidBodies`, `CombatState` | `AnimationPose` | Emits `FootstepNotifyEvent`, `AnimCueNotifyEvent` |
| `AudioHaptics` (`4`) | **60 Hz** | `FixedRate` | `CombatState`, `RigidBodies` | `AudioState` | Consumes `CombatImpactEvent`, `PerfectDeflectEvent`, `PartDetachedEvent`, `StructureBreachedEvent`, `FootstepNotifyEvent`, `PacingPhaseChangedEvent`, `MusicIntensityEvent`, `MusicStingerEvent` |
| `AiHtnPlanning` (`6`) | **20 Hz** | `FixedRate` | `CombatState`, `RigidBodies`, `AudioState` | `AiWorldState` | Consumes `SensoryStimulusEvent`, `HtnAlertEvent`; Emits `CortexFusedCueEvent`, `UtilityGoalChangedEvent`, `TacticalPlanCommittedEvent`, `PacingPhaseChangedEvent`, `ContextualResponseEvent` |
| `FractureDeformation` (`10`) | **0 Hz** | **`EventDriven`** | `CombatState`, `RigidBodies` | `DeformationField` | Woken strictly by `CombatImpactEvent` / `RigidContactEvent`; Emits `StructureBreachedEvent`, `DebrisDetachedEvent`, `DestructionDustEvent`, `HtnAlertEvent` |
| `CheckpointIO` (`11`) | **0 Hz** | **`EventDriven`** | `CombatState`, `AiWorldState` | `CheckpointState` | Woken strictly by `CheckpointDirtyEvent` (phase transition / boss death) |
| `PresentationRender` (`12`) | **Display Hz** | `VariableFrame` | `AnimationPose`, `CombatState`, `RigidBodies` | `RenderState` | Reads `scheduler.alpha(Domain)` for exact sub-step interpolation; drives `CameraDirector` + Metal frame |

### 3.2 Wiring Boss Domains & Event Wakeups on `DecimaEngineHost`

```cpp
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"
#include "Engine/AI/PacingAndResponse.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/Audio/AcousticPropagation.hpp"
#include "Engine/Audio/DynamicMixAndMusic.hpp"

using namespace engine;

void registerAllBossEncounterChannelsAndWiring(
    core::DecimaEngineHost& host,
    const tick::SystemSchedulerConfig& schedCfg) {

    auto& bus   = host.events();
    auto& sched = host.scheduler();

    // 1. Pre-register all typed EventBus ring channels (zero allocs during fight):
    combat::preRegisterCombatEvents(bus);
    combat::preRegisterPostureEvents(bus);
    combat::preRegisterPartBreakEvents(bus);
    gameplay::preRegisterAbilityEvents(bus);
    world::destruction::preRegisterDestructionEvents(bus);
    ai::TacticalLookaheadPlanner::registerEvents(bus);
    ai::UtilityScorer::registerEvents(bus);
    ai::PacingDirector::registerEvents(bus);
    ai::ContextualResponseDatabase::registerEvents(bus);
    ai::senses::SensoryCortexSystem::registerEvents(bus);
    bus.registerEvent<events::FootstepContactEvent>();
    bus.registerEvent<events::CheckpointDirtyEvent>();
    bus.registerEvent<audio::AcousticPropagationEvent>();
    bus.registerEvent<audio::MusicIntensityEvent>();
    bus.registerEvent<audio::MusicStingerEvent>();

    // 2. Wire causal cross-domain event edges & 0 Hz EventDriven wakeups:
    sched.wireEvent<ai::TacticalPlanCommittedEvent>(
        tick::Domain::AiHtnPlanning, tick::Domain::InputCombat, "ai_plan_to_combat", /*wake=*/false);
    sched.wireEvent<events::CombatImpactEvent>(
        tick::Domain::InputCombat, tick::Domain::FractureDeformation, "combat_to_pillar_fracture", /*wake=*/true);
    sched.wireEvent<events::CombatImpactEvent>(
        tick::Domain::InputCombat, tick::Domain::AudioHaptics, "combat_to_audio", /*wake=*/false);
    sched.wireEvent<world::destruction::StructureBreachedEvent>(
        tick::Domain::FractureDeformation, tick::Domain::AudioHaptics, "breach_to_acoustics", /*wake=*/false);
    sched.wireEvent<events::CheckpointDirtyEvent>(
        tick::Domain::InputCombat, tick::Domain::CheckpointIO, "phase_to_checkpoint", /*wake=*/true);

    // 3. Configure domain rates from strict SystemSchedulerConfig presets:
    auto combatDom   = sched.preset(tick::Domain::InputCombat, schedCfg);
    auto physDom     = sched.preset(tick::Domain::RigidPhysics, schedCfg);
    auto aiDom       = sched.preset(tick::Domain::AiHtnPlanning, schedCfg);
    auto fractureDom = sched.preset(tick::Domain::FractureDeformation, schedCfg);
    auto checkDom    = sched.preset(tick::Domain::CheckpointIO, schedCfg);
    (void)combatDom; (void)physDom; (void)aiDom; (void)fractureDom; (void)checkDom;
    // Register each domain via sched.registerContractDomain<Contract>(domain, cfg, tickEffect).
}
```

---

## 4. Boss Brain: 5-Sense `SensoryCortex`, HTN `WorldState`, 4-Ply MCTS, `OpponentHabitModel` & `PacingDirector`

A memorable boss never reads the player's controller inputs ("input reading") and never loops predictable scripted combos. OrraMetal's 20 Hz `AiHtnPlanning` domain pipelines five modular, zero-allocation systems:

1. **Composable 5-Sense Perception (`engine::ai::senses`):**
   - `SightSenseSystem` (human/predator cone + flash blinding)
   - `HearingSenseSystem` (`makeFootstep`, `makeRustle`, `makeThunderclap`, `makePortalDiffracted`)
   - `OlfactoryPlumeField` (blood/oil/smoke plumes with advection)
   - `SomatosensorySystem` (cutaneous contact, ground seismic shockwaves from heavy slams, air wake from dodges, thermal fire sources, pain impulses)
   - `GustatorySystem` (optional toxic/alchemical surface contact)
   - All five fuse inside **`SensoryCortexSystem`** (212 B `SensoryCortexComponent`, 40 B `FusedBelief`), which syncs fused beliefs directly into the HTN **`WorldState`** (`syncToHtnWorldState`).
   > **Namespace Collision Guard:** Both `engine::ai::senses` (`TouchSense.hpp`) and `engine::physics::ragdoll::frontier` (`AnatomicalRagdollConstraints.hpp`) define `enum class AnatomicalZone`. Always qualify `ai::senses::AnatomicalZone` vs. `physics::ragdoll::frontier::AnatomicalZone`!

2. **Fair Anti-Exploit Adaptation (`OpponentHabitModel` — 64 bytes exact):**
   - Observes **real executed player actions** (`ObservedPlayerAction`: `DodgeLeft`, `DodgeRight`, `DodgeBack`, `ParryEarly`, `ParryReactive`, `HealUse`, `RangedAttack`, `HighGroundHold`, `GuardHold`, `MeleeRush`) — never raw controller buttons!
   - Smooths habits with `habit_ema_alpha: 0.22`, requires `min_observations_for_adaptation: 3` before adapting, reaches full confidence at `10`, decays at `0.03/s`, and enforces hard fairness caps (`max_global_adaptation_cap: 0.65`, `max_feint_rate: 0.45`, `max_delayed_swing_prob: 0.40`, `max_guard_break_bonus: 0.45`, `max_heal_punish_bonus: 0.40`) so the boss stays learnable and never feels unfair.

3. **Utility Scoring + Stack-Only HTN WorldState (`UtilityScorer` + `engine::ai::htn::WorldState`):**
   - Evaluates `UtilityActionSet` using 52 B `ResponseCurve`s (`Linear`, `Quadratic`, `Logistic`, `Logit`, `Inverse`, `Piecewise`) modulated by `TacticalCounterModifiers`, with built-in hysteresis (`0.08`), momentum (`0.12`, decay `1.5 s`), and minimum hold time (`0.45 s`) to eliminate goal thrashing.
   - Publishes winning goal into stack-only `htn::WorldState` (`syncGoalToHtnWorldState`, `28.2 ns/plan`, **0 heap allocations**).

4. **4-Ply Parallel MCTS Tactical Lookahead (`TacticalLookaheadPlanner`):**
   - Runs `16` root-parallel MCTS trees × `40` iterations (`max_ply_depth: 4`, 32 B `MctsNode`, 8 KiB stack pool per root — **0 heap allocations**) across 8 `TacticalAction`s (`DirectStrike`, `HeavyStrike`, `BreachCover`, `FlankManeuver`, `FeintHeavy`, `TakeCover`, `FlushAdvance`, `RecoverStamina`) against 4 `OpponentReplyAction`s (`HoldCover`, `ParryAttempt`, `CounterAttack`, `Reposition`).

5. **Encounter Pacing & Non-Verbal Telegraphing (`PacingDirector` + `ContextualResponseDatabase`):**
   - Tracks intensity (`Calm → BuildUp → Peak → SustainPeak → Relax`) from player HP loss, exertion, damage rate, close threats, and parry stress; triggers `ContextualResponseEvent` dialogue barks and `NonVerbalSignal`s (`ShieldBrace`, `PointThreat`, `TouchWound`, `GazeCheckFlank`) that feed `AdaptiveMusicDirector` and animation cues.

### 4.1 Complete 20 Hz Boss AI Tick (`AiHtnPlanning` Domain)

```cpp
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"
#include "Engine/AI/Senses/TouchSense.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"
#include "Engine/AI/TacticalLookahead.hpp"
#include "Engine/AI/PacingAndResponse.hpp"

using namespace engine;

struct BossAiBrain {
    ai::senses::SightSenseSystem     sight;
    ai::senses::HearingSenseSystem   hearing;
    ai::senses::SomatosensorySystem  touch;
    ai::senses::SensoryCortexSystem  cortex;
    ai::htn::WorldState              htnState;
    ai::UtilityAdaptiveAiConfig      utilCfg;
    ai::UtilityActionSet             bossGoals;
    ai::UtilitySelectorState         goalState{};
    ai::OpponentHabitModel           habitModel{};
    ai::TacticalLookaheadPlanner     mcts;
    ai::PacingDirector               pacing;
    ai::ContextualResponseDatabase   barks;

    void init(core::ConfigRegistry& configs, events::EventBus& bus) {
        // WorldStateConfig has NO loadDefaultConfig — load via loadEngine<T>:
        const auto wsCfg   = *core::requireConfigOrThrow(configs.loadEngine<ai::htn::WorldStateConfig>("AI/HTN/WorldState"));
        utilCfg            = *core::requireConfigOrThrow(ai::UtilityAdaptiveAiConfig::loadDefaultConfig(configs));
        const auto mctsCfg = *core::requireConfigOrThrow(ai::TacticalLookaheadConfig::loadDefaultConfig(configs));
        const auto paceCfg = *core::requireConfigOrThrow(ai::PacingAndResponseConfig::loadDefaultConfig(configs));
        (void)wsCfg;

        mcts   = ai::TacticalLookaheadPlanner(mctsCfg);
        pacing = ai::PacingDirector(paceCfg);
        bossGoals.configureLimits(utilCfg);
        // Add boss utility actions (e.g., PressureMelee, FeintBreakGuard, PunishHeal, Reposition)...

        ai::PacingDirector::registerEvents(bus);
        ai::ContextualResponseDatabase::registerEvents(bus);
    }

    // Called at 20 Hz (dtSec = 0.05f) — 0 steady-state heap allocations:
    ai::TacticalPlanResult tickBossBrain(
        ecs::Registry& world,
        ecs::Entity bossEntity,
        const ai::senses::SensoryEnvironment& senseEnv,
        const ai::AbstractEncounterState& encState,
        const ai::PacingTelemetrySample& telemetry,
        events::EventBus& bus,
        events::SimTimeNs simTimeNs,
        float dtSec) {

        // 1. Fuse multi-modal observations (Sight + Hearing + Seismic Touch) into HTN WorldState:
        cortex.drainFromEventBus(bus);
        cortex.tick(world, senseEnv, dtSec, &bus, simTimeNs, tick::domainId(tick::Domain::AiHtnPlanning));
        cortex.syncToHtnWorldState(world, htnState);

        // 2. Decay & compute fair player-habit counters (feint rate, delayed mixup, heal punish):
        habitModel.tickDecay(dtSec, utilCfg);
        const ai::TacticalCounterModifiers counters = habitModel.computeCounterModifiers(utilCfg);

        // 3. Select high-level tactical goal with hysteresis & sync into HTN WorldState:
        ai::UtilityAxisContext axes{};
        axes.set(/*kAxisDistM=*/0u, encState.unitCount >= 2 ? 0.35f : 1.0f);
        axes.set(/*kAxisBossPosture01=*/1u, 0.72f);
        const ai::UtilityDecision goalDec = ai::UtilityScorer::selectAction(
            bossGoals, axes, goalState, dtSec, &counters,
            &bus, bossEntity.index, simTimeNs, tick::domainId(tick::Domain::AiHtnPlanning));
        ai::UtilityScorer::syncGoalToHtnWorldState(htnState, bossEntity.index, goalDec);

        // 4. Advance encounter pacing (Calm -> BuildUp -> Peak -> SustainPeak -> Relax) & query barks:
        const ai::PacingDirective paceDir = pacing.tick(
            dtSec, telemetry, &bus, simTimeNs, tick::domainId(tick::Domain::AiHtnPlanning));
        (void)paceDir;

        ai::ResponseQueryContext barkCtx{};
        barkCtx.populateFromHtnWorldState(htnState, bossEntity.index);
        barkCtx.set(/*kFactPhase=*/10u, /*phase=*/2);
        // Note: ResponseQueryContext uses set(key, int32_t val, flags=0) — NOT setNumber().

        // 5. Run 4-ply root-parallel MCTS (16 roots x 40 iters) & publish TacticalPlanCommittedEvent:
        const uint64_t deterministicSeed = simTimeNs ^ (uint64_t(bossEntity.index) << 32u);
        return mcts.planMcts(
            encState, deterministicSeed, /*maxThreads=*/0u, /*plyDepthOverride=*/4u,
            &bus, bossEntity.index, simTimeNs, tick::domainId(tick::Domain::AiHtnPlanning));
    }
};
```

---

## 5. Precision Melee Combat: `ActionTimeline`, `PostureAndClash`, `PartBreakSystem`, `DamageModel` & `AbilitySystem`

All combat evaluation runs on the **120 Hz `InputCombat` domain** (`8.333 ms` step) so a `55 ms` perfect deflect window spans 6–7 exact deterministic ticks and high-speed greatsword swings never tunnel through hurtboxes.

### 5.1 Authoring Frame-Exact Boss Moves (`ActionMoveBuilder`)

```cpp
#include "Engine/Combat/ActionTimeline.hpp"

using namespace engine::combat;

ActionMoveSet buildBossVanguardMoveSet(const ActionTimelineConfig& cfg) {
    ActionMoveSet set(cfg);

    // Move 1: Delayed Overhead Cleave with HyperArmor + MotionWarp + 8-substep swept hitbox
    // (Authored at nominal 60 fps; stepped deterministically at 120 Hz!)
    ActionMoveData overhead = ActionMoveBuilder(/*moveId=*/101u, "Vanguard_DelayedOverhead", /*totalFrames=*/74, 60.0f)
        .windup(0, 28)
        .motionWarp(10, 28, /*maxDistCm=*/220.0f, /*minGapCm=*/65.0f)
        .hyperArmor(22, 44)
        .activeHitbox(29, 39)
        .cancelBranch(40, 56) // Can chain into Feint Sweep if player dodged early!
        .recovery(40, 74)
        .buildData();

    // Move 2: Fast Riposte-Punish Horizontal Sweep (usable when OpponentHabitModel flags DodgeLeft)
    ActionMoveData sweep = ActionMoveBuilder(/*moveId=*/102u, "Vanguard_AntiDodgeSweep", /*totalFrames=*/52, 60.0f)
        .windup(0, 14)
        .activeHitbox(15, 25)
        .recovery(26, 52)
        .buildData();

    set.registerMoveData(std::move(overhead));
    set.registerMoveData(std::move(sweep));
    return set;
}
```

> **Input Buffer Note:** Feed player inputs into `CombatInputBuffer` via `pushAction(actionId, bufferSec, prio, tagHash)` or `pushTag(tag, bufferSec, prio)` (or `ingestFromInputSystem(...)`) — there is no generic `push()` overload.

### 5.2 Multi-Part Boss Armor & Weakpoint Exposure (`PartBreakWorld`)

Each boss armor plate (left/right pauldrons, helm visor, breastplate, greaves) lives in an immutable `PartBreakArchetype` (up to `16` parts per assembly; `92 B` `ArmorPartInstance`, `<= 2048 B` `alignas(128)` `PartBreakAssembly`). While intact, an armor plate absorbs `72%` (`default_armor_absorption_ratio: 0.72`) of incoming kinetic damage. Once broken, `applySweptHit` detaches the plate (`default_detach_eject_speed_mps: 2.8`, spin `5.5 rad/s`), strips the `State.Armored.PauldronIntact` gameplay tag, publishes `PartDetachedEvent`, and exposes the underlying **`2.25×` weakpoint** (`default_weakpoint_multiplier: 2.25`).

```cpp
#include "Engine/Combat/PartBreakSystem.hpp"

using namespace engine::combat;

uint32_t buildBossArmoredVanguardArchetype(
    PartBreakWorld& partWorld,
    const engine::core::Uuid& archetypeUuid,
    engine::gameplay::GameplayTagRegistry& tagReg) {

    PartBreakArchetype arch{};
    const auto tagPauldronL = tagReg.registerTag("State.Armored.PauldronLeft");
    const auto tagPauldronR = tagReg.registerTag("State.Armored.PauldronRight");
    const auto tagVisor     = tagReg.registerTag("State.Armored.HelmVisor");
    const auto tagCuirass   = tagReg.registerTag("State.Armored.Breastplate");
    const auto tagGreaves   = tagReg.registerTag("State.Armored.Greaves");

    auto makePlate = [](uint16_t partId, uint16_t boneIdx, PartShapeKind shape,
                        float maxIntegrity, float absorb, float weakMult,
                        engine::gameplay::TagHandle tag) {
        ArmorPartDef d{};
        d.partId                = partId;
        d.attachedBoneIndex     = boneIdx;
        d.shape                 = shape;
        d.maxIntegrity          = maxIntegrity;
        d.armorAbsorptionRatio  = absorb;
        d.exposedWeakpointMult  = weakMult;
        d.intactTag             = tag;
        return d;
    };

    arch.addPart(makePlate(0, /*clavicle_l=*/12, PartShapeKind::OBB,     320.0f, 0.72f, 2.25f, tagPauldronL));
    arch.addPart(makePlate(1, /*clavicle_r=*/24, PartShapeKind::OBB,     320.0f, 0.72f, 2.25f, tagPauldronR));
    arch.addPart(makePlate(2, /*head=*/8,        PartShapeKind::Sphere,  240.0f, 0.68f, 2.50f, tagVisor));
    arch.addPart(makePlate(3, /*chest=*/6,       PartShapeKind::Capsule, 550.0f, 0.78f, 2.10f, tagCuirass));
    arch.addPart(makePlate(4, /*shin_l=*/36,     PartShapeKind::Capsule, 280.0f, 0.65f, 1.90f, tagGreaves));
    return partWorld.registerArchetype(archetypeUuid, std::move(arch));
}

// Called when a player weapon sweep intersects the boss hurtbox list:
PartHitResult resolvePlayerStrikeOnBossArmor(
    PartBreakWorld& partWorld,
    uint32_t bossAssemblyId,
    const PartHitQuery& hitQuery,
    const engine::materials::MaterialLibrary& matLib,
    engine::gameplay::GameplayTagRegistry& tagReg,
    engine::gameplay::GameplayTagContainer& bossTags,
    engine::physics::rigid::ParallelPhysicsWorld& physWorld,
    engine::events::EventBus& bus,
    engine::events::SimTimeNs simTimeNs,
    const PartBreakSystemConfig& partCfg) {

    PartBreakAssembly& asmRef = partWorld.assembly(bossAssemblyId);
    // Applies wear, checks fracture_wear_threshold_01 (0.5), detaches broken plate into
    // physWorld at 2.8 m/s + 5.5 rad/s, strips intactTag, and publishes PartDetachedEvent:
    return asmRef.applySweptHit(hitQuery, matLib, tagReg, bossTags, physWorld, &bus, simTimeNs, partCfg);
}
```

### 5.3 Resolving Swept Hits, Perfect Deflects, Clashes, Ripostes & Elemental Synergies

```cpp
#include "Engine/Combat/PostureAndClash.hpp"
#include "Engine/Combat/PartBreakSystem.hpp"
#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Combat/CombatInspector.hpp"
#include "Engine/Gameplay/AbilitySystem.hpp"

using namespace engine;

void stepBossCombatExchange120Hz(
    BossActorComponents& boss,
    combat::PostureState& playerPosture,
    combat::LocalTimeDilationState& playerHitstop,
    const combat::ActionMoveSet& bossMoves,
    const combat::WeaponSocketPose& prevWeapon,
    const combat::WeaponSocketPose& currWeapon,
    std::span<const combat::HurtboxVolume> playerHurtboxes,
    const combat::ArmorStack& playerArmor,
    const combat::StrikeEnvironment& strikeEnv,
    const combat::StylizationProfile& style,
    const combat::PostureAndClashConfig& postureCfg,
    const combat::PartBreakSystemConfig& partCfg,
    combat::PartBreakWorld& partWorld,
    const materials::MaterialLibrary& matLib,
    gameplay::GameplayTagRegistry& tagReg,
    physics::rigid::ParallelPhysicsWorld& physWorld,
    events::EventBus& bus,
    events::SimTimeNs simTimeNs,
    float dtSec) {

    // 1. Advance posture regen, stagger/riposte timers, and local hitstop curves:
    combat::PostureAndClashSolver::stepActor(boss.posture, boss.hitstop, dtSec, postureCfg);
    combat::PostureAndClashSolver::stepActor(playerPosture, playerHitstop, dtSec, postureCfg);

    // 2. Step boss ActionTimeline scaled by local hitstop dilation (0.04x freeze at impact peak!):
    const combat::ActionStepOutput stepOut =
        boss.timeline.step(dtSec, boss.hitstop.currentTimeScale, bossMoves, /*armCapacity01=*/0.92f);

    if (stepOut.hitboxActive) {
        // 3. 8-substep swept capsule intersection against player hurtboxes (zero tunneling):
        std::array<combat::SweptHitResult, 8> hits{};
        const size_t hitCount = combat::sweepWeaponHitbox(
            prevWeapon, currWeapon, stepOut.activeStrikeProfile, dtSec,
            playerHurtboxes, boss.timeline.immunity(), hits, /*substeps=*/8u);

        for (size_t i = 0; i < hitCount; ++i) {
            // 4. Construct biomechanical StrikeInput (8 modalities: Cut, Thrust, Blunt, Sweep,
            //    Shockwave, Thermal, Cryo, Acoustic — note: use Thrust, NOT Pierce!):
            combat::StrikeInput strike{};
            strike.modality       = combat::HitModality::Cut;
            strike.zone           = combat::HitZone::Torso;
            strike.impactSpeedMps = 18.5f;
            strike.effectiveMassKg = 4.2f; // Heavy boss greatsword

            // 5. Resolve deflect (<= 55 ms) / timed parry (<= 125 ms) / guard break / recoil:
            auto exRes = combat::PostureAndClashSolver::resolveExchange(
                boss.posture, boss.hitstop,
                playerPosture, playerHitstop,
                strike, playerArmor, strikeEnv,
                /*bladeContactFrac=*/0.72f, // Sweet-spot center of percussion (Forte-Foible)
                combat::WeaponGeometry{}, style, postureCfg);

            if (exRes) {
                const auto& ex = exRes.value();
                // Emit PerfectDeflectEvent / PostureBreakEvent / CombatImpactEvent onto EventBus!
                // On PerfectDeflect: boss receives 1.35x posture transfer + RagdollRecoilImpulse!
                if (ex.defenderOutcome == combat::DefenseOutcome::PerfectDeflect &&
                    boss.posture.phase == combat::StancePhase::GuardBroken) {
                    // Opens 1.40s RiposteVulnerable window (2.4x damage via executeRiposte)!
                }
            }
        }
    }

    // 6. Tick active elemental status effects & environmental synergies on the boss:
    //    Wet + Shock = 1.85x (+1.25x on metal armor), Oil + Fire = 2.4x (+4s burn),
    //    Frost = 1.65x stiffness + 1.45x brittleness, Heavy Rain extinguishes Fire at 2.5/s!
    boss.abilities.tick(dtSec, boss.attributes, boss.tags, tagReg, &bus, simTimeNs);
    (void)partCfg; (void)partWorld; (void)matLib; (void)physWorld;
}
```

### 5.3.1 Configuring Boss Elemental Synergies (`AbilityCatalog` + `StatusTagBindings`)

To make arena puddles, oil braziers, and storm rain interact physically with boss armor plates without ad-hoc `if (boss.isWet)` spaghetti, register the standard elemental status tags and effects once in `gameplay::AbilityCatalog`:

```cpp
#include "Engine/Gameplay/AbilitySystem.hpp"

using namespace engine::gameplay;

AbilityCatalog buildBossElementalCatalog(
    GameplayTagRegistry& tagReg,
    const AbilitySystemConfig& abilityCfg) {

    StatusTagBindings::registerDefaults(tagReg);
    AbilityCatalog catalog{};

    // Effect 1: Oil Flask / Brazier Spill (primes 2.4x OilFireIgnition + 4.0s burn extension)
    GameplayEffectDef oilDrench{};
    oilDrench.effectId       = 10u;
    oilDrench.element        = ElementKind::Oil;
    oilDrench.durationPolicy = EffectDurationPolicy::Duration;
    oilDrench.durationSec    = 14.0f;
    oilDrench.stackingPolicy = StackingPolicy::RefreshDuration;
    catalog.registerEffect(oilDrench);

    // Effect 2: Boss Phase-2 Lightning Slam (triggers 1.85x WetShockConduct x 1.25x metal armor)
    GameplayEffectDef shockArc{};
    shockArc.effectId        = 11u;
    shockArc.element         = ElementKind::Shock;
    shockArc.durationPolicy  = EffectDurationPolicy::Instant;
    catalog.registerEffect(shockArc);

    // Effect 3: Cryo Breath / Freezing Mist (1.65x stiffness, 1.45x brittleness against blunt breaks)
    GameplayEffectDef frostChill{};
    frostChill.effectId       = 12u;
    frostChill.element        = ElementKind::Frost;
    frostChill.durationPolicy = EffectDurationPolicy::Periodic;
    frostChill.durationSec    = 8.0f;
    frostChill.periodSec      = 0.5f;
    frostChill.stackingPolicy = StackingPolicy::ExtendDuration;
    catalog.registerEffect(frostChill);

    (void)abilityCfg;
    return catalog;
}
```

### 5.4 Automated Frame-Data Balance Audits & Scrubbing (`CombatInspector`)

During encounter tuning, `combat::CombatTimelineRecorder` captures `240` frames (`360 B/frame`) for instant frame-stepping with `renderToDebugDraw`, while `combat::CombatBalanceAuditor::auditMoveSet(bossMoves)` automatically flags unfair startup frames (`< 2` frames), unparryable windows (`< 3` parry frames), infinite hitstun loops (`> 12` frames advantage), unsafe warp stretches (`> 1.65×`), and DPS spikes above `350.0` DPS:

```cpp
#include "Engine/Combat/CombatInspector.hpp"

using namespace engine::combat;

void auditAndInspectBossCombat(
    const ActionMoveSet& bossMoves,
    CombatTimelineRecorder& recorder,
    const CombatFrameSnapshot& liveSnap,
    engine::telemetry::DebugDraw& debugDraw,
    const engine::core::ConfigRegistry& configs) {

    const auto inspCfg = *engine::core::requireConfigOrThrow(
        CombatInspectorConfig::loadDefaultConfig(configs));

    // 1. Record 360 B/frame combat ring snapshot (240 frames = 4 s @ 60 fps, 0 allocs):
    recorder.captureLiveFrame(liveSnap);

    // 2. When QA pauses on a questionable deflect, scrub backward frame-by-frame:
    if (recorder.inScrubMode()) {
        recorder.stepBackward();
        recorder.renderToDebugDraw(debugDraw); // Draws swept hitboxes, hurtboxes, detached parts
    }

    // 3. Automated CI balance gate on all boss moves before merging encounter tuning:
    CombatBalanceAuditor auditor(inspCfg);
    const auto auditReport = auditor.auditMoveSet(bossMoves);
    // Rejects moves with startup < 2f, parry window < 3f, hitstun advantage > 12f,
    // DPS > 350.0, or motion-warp stretch > 1.65x.
    const std::string graphJson = auditor.exportStudioCombatGraphJson("VanguardBoss", auditReport);
    (void)graphJson;
}
```

---

## 6. Featherstone Articulations, Armor Detachment, Euphoria Balance & Synced Riposte Warping

Bosses carry heavy asymmetric equipment (25 kg greatswords, flail chains, layered pauldrons) and suffer catastrophic impacts. Combining maximal-coordinate joints on a 1,000:1 mass-ratio flail causes solver stretch and explosion. OrraMetal splits physical articulation cleanly across three specialized systems:

1. **`FeatherstoneArticulationWorld` (`engine::physics::rigid::frontier`) — Pure SI Metres!**
   - Solves articulated chains (boss flail, cloak plates, siege limbs) in reduced coordinates via O(N) FP64 ABA/RNEA + RK4 integration (`substeps_per_frame: 4`, `max_links_per_articulation: 64`, `bytesPerLink() < 256 B`), guaranteeing **`0.000000 m` joint separation** even at **1,000:1 mass ratios**.
   - **Unit Alert:** `FeatherstoneArticulationWorld` operates strictly in **SI metres (`m`)**, while `ParallelPhysicsWorld` and `ArticulatedRagdoll` operate in **centimetres (`cm`)** for positions. Convert `cm * 0.01f` cleanly at the boundary!

2. **`ArticulatedRig` (`engine::physics::ragdoll`) — Kinematic → Detached Part → Additive Recoil:**
   - Detaching a broken boss pauldron (`detachPart`) restores its `collisionGroup` from `rigId + 1` back to `0` so the flying armor plate physically bounces off the boss, player, and arena pillars and publishes `MemberDetachedEvent`.
   - Non-lethal strikes trigger `RagdollRecoilImpulse::applyToRig(bossRig)` + `stepAdditiveRecoil` (`recoil_pos_stiffness: 140`, `recoil_rot_stiffness: 160`, `recoil_max_pos_cm: 12.0`, `recoil_parent_propagation_decay: 0.55`) so the boss flinches anatomically without interrupting hyper-armor animation.

3. **`AnatomicalRagdollConstraints` + `EuphoriaBalanceController` (`engine::physics::ragdoll::frontier`):**
   - When a heavy guard-break or shockwave knocks the boss off-balance, `EuphoriaBalanceController` transitions seamlessly through **`Balanced → StumbleStepping → FallBracing → GrabbingArrest → Limp`**, using `BiomechanicalToneSolver` (`Alert` `30 ms` reflex latency vs. `Dazed` `180 ms` latency, exertion stiffness drop down to `0.35`, zone injury drop up to `0.88`) and progressive J-shaped ligament stiffening (`ligament_soft_onset_ratio: 0.78`, `0.0 mm` self-collision interpenetration).

4. **`SyncedInteractionSolver` (`engine::animation::frontier`) — Zero-Sliding Ripostes:**
   - During a guard-break riposte, `SyncedInteractionSolver::prepareInteraction` aligns both player and boss skeletons onto a shared world contact anchor (`sync_approach_blend_window: 0.35`, `sync_contact_ik_window: 0.14`), guaranteeing **`< 0.5 mm`** blade-to-weakpoint contact lock regardless of terrain slope or arena corner geometry.

```cpp
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"
#include "Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"

using namespace engine;

void applyBossDeflectRecoilAndFlailStep(
    physics::rigid::frontier::FeatherstoneArticulationWorld& flailWorld,
    uint32_t flailArtId,
    physics::ragdoll::ArticulatedRig& bossRagdoll,
    physics::ragdoll::frontier::RagdollPoseSoA& euphoriaPose,
    const physics::ragdoll::frontier::RagdollArchetype& bossArch,
    const physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig& anaCfg,
    const physics::ragdoll::frontier::EnvironmentSurfaceQuery& arenaFloor,
    physics::ragdoll::frontier::BiomechanicalToneSolver& bossTone,
    physics::ragdoll::frontier::RagdollControlBuffer& bossCtrl,
    physics::ragdoll::frontier::RagdollSolverScratch& bossScratch,
    physics::ragdoll::frontier::EuphoriaBalanceController& euphoria,
    const combat::RagdollRecoilImpulse& deflectRecoil,
    bool postureBrokenThisTick,
    float dtSec) {

    // 1. Step boss heavy flail chain in SI metres (0.000000 m joint stretch at 1000:1 mass ratio):
    flailWorld.step(double(dtSec));

    // 2. Apply additive recoil impulse from player PerfectDeflect onto kinematic boss rig:
    deflectRecoil.applyToRig(bossRagdoll);
    bossRagdoll.stepAdditiveRecoil(dtSec);

    // 3. On guard break, shift boss tone to Dazed (180 ms reflex delay) and run Euphoria stumble:
    if (postureBrokenThisTick) {
        bossTone.setConsciousness(physics::ragdoll::frontier::ConsciousnessState::Dazed);
        bossTone.setZoneInjury(physics::ragdoll::frontier::AnatomicalZone::Chest, 0.45f);
        euphoria.step(euphoriaPose, bossArch, arenaFloor, bossTone, bossCtrl, dtSec);
        physics::ragdoll::frontier::stepAnatomicalRagdoll(
            euphoriaPose, bossArch, anaCfg, arenaFloor,
            &bossTone, &bossCtrl, bossScratch, dtSec, /*enableSelfCollision=*/true);
    }
}
```

### 6.1 Event-Driven Destructible Arena Pillars & Falling Debris Combat Coupling

Boss arenas gain real tactical stakes when heavy slams shatter load-bearing stone pillars (`0 Hz EventDriven` `FractureDeformation` domain — **0.00 µs idle CPU**, `232.7 ns/solve` on impact) and falling masonry blocks route back through `DamageModel` as physical blunt strikes (`makeFallingDebrisStrike`):

```cpp
#include "Engine/World/Destruction/DestructionSystem.hpp"

using namespace engine::world::destruction;

void setupBossArenaPillarsAndWireFractureDomain(
    engine::core::DecimaEngineHost& host,
    DestructionWorld& destWorld,
    const engine::core::ConfigRegistry& configs) {

    const auto destCfg = *engine::core::requireConfigOrThrow(
        DestructionSystemConfig::loadDefaultConfig(configs));
    (void)destCfg;

    // 1. Build 4 destructible stone pillars around the boss arena (immutable topology + <1 KiB instance state):
    const std::array<simd_float3, 4> pillarCoordsCm = {{
        { -450.f, -450.f, 0.f }, {  450.f, -450.f, 0.f },
        { -450.f,  450.f, 0.f }, {  450.f,  450.f, 0.f },
    }};
    for (uint32_t i = 0; i < 4; ++i) {
        DestructibleStructure pillar = buildMasonryPillar(/*radiusCm=*/55.f, /*heightCm=*/420.f);
        pillar.setPose(pillarCoordsCm[i], simd_quaternion(0.f, 0.f, 0.f, 1.f));
        pillar.finalizeGraph(/*contactToleranceCm=*/1.25f, /*tagGlassSpiderweb=*/false);
        destWorld.addStructure(std::move(pillar));
    }

    // 2. Register 0 Hz EventDriven FractureDeformation domain:
    //    Sleeps at 0.00 us until a boss CombatImpactEvent or RigidContactEvent wakes it,
    //    then emits StructureBreachedEvent (to AcousticPropagation!), DebrisDetachedEvent,
    //    DestructionDustEvent, and HtnAlertEvent (to boss SensoryCortex/HTN!).
    DestructionTickBinding binding{ &destWorld };
    engine::tick::DomainConfig fracDom = host.scheduler().preset(engine::tick::Domain::FractureDeformation);
    host.registerDomain(
        engine::tick::Domain::FractureDeformation,
        fracDom,
        makeFractureTickEffect(binding));
}
```

---

## 7. Boss Audio: `ProceduralFoley`, Dynamic `AcousticPropagation`, `SpatialAudioEngine` & `DynamicMixAndMusic`

Audio sells the weight of a 250 kg armored boss and delivers split-second parry telegraphing. OrraMetal's audio stack executes with **zero real-time callback allocations** (`13.00 µs` per 256-sample 48 kHz block = `0.24%` of the `5.33 ms` RT audio deadline):

1. **Physics-Driven `ProceduralFoley`:**
   - `AeroacousticWhooshSynth`: synthesizes blade-edge Strouhal whistling (`f = St * v / d`, `strouhal_number_blade: 0.2`, `default_blade_thickness_m: 0.006`, Q `14.0`, turbulence mix `0.28`) straight from live greatsword tip velocity — zero looping WAVs.
   - `ScrapeRollSynthesizer`: synthesizes grinding steel-on-stone drags and detached pauldron rolling (`configureFromMaterialTraits`, `scrape_force_gain_scale: 0.045`).
2. **Real-Time Destruction-Coupled `AcousticPropagationEngine`:**
   - Traces `48` reflection rays (`3` bounces), `96` RT60 probes, and up to `4` portal diffraction hops (`max_diffraction_loss_db: 26`).
   - When the boss smashes an arena pillar or cathedral wall, `applyStructureBreachEvent(StructureBreachedEvent)` opens the acoustic portal in real time, immediately shifting reverberation (`RT60`) and letting distant storm thunder bleed into the hall!
3. **8-Mode Modal `SpatialAudioEngine`:**
   - Consumes `CombatImpactEvent` directly via `consumeCombatImpacts(bus, cursor, acousticBvh)` to trigger material-calibrated modal steel/stone rings (`max_physical_voices: 32`, `max_total_voices: 128`, ITD/ILD/Doppler + 4-ch Hadamard FDN reverb).
4. **HDR Loudness & Bar-Quantized `DynamicMixAndMusic`:**
   - `DynamicMixGraph` maintains an active HDR loudness window (`62..132 dB`, `32 dB` range, `6 ms` attack / `850 ms` release), ducks non-critical ambient/weather buses (`sidechain_duck_max_db: 18`, `dialogue_mid_duck_db: 9`), and hits `-14.0 LUFS` / `-1.0 dBTP`.
   - `AdaptiveMusicDirector` runs beat/bar-quantized vertical stem crossfades (`stem_crossfade_ms: 400`, `MusicSection::{Exploration, Tension, Combat, Boss, Victory, Bridge}`) and fires `NextBeat`-quantized parry/phase-transition stingers via `MusicStingerEvent`.

```cpp
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Audio/AcousticPropagation.hpp"
#include "Engine/Audio/ProceduralFoley.hpp"
#include "Engine/Audio/DynamicMixAndMusic.hpp"

using namespace engine::audio;

struct BossAudioRig {
    SpatialAudioEngine        spatial;
    AcousticPropagationEngine acoustics;
    AeroacousticWhooshSynth   bladeWhoosh;
    ScrapeRollSynthesizer     armorScrape;
    DynamicMixGraph           mixGraph;
    AdaptiveMusicDirector     music;

    // 60 Hz game-thread update (AudioHaptics domain):
    void updateGameThread(
        engine::events::EventBus& bus,
        engine::events::ChannelCursor<engine::events::CombatImpactEvent>& combatCur,
        engine::events::ChannelCursor<engine::world::destruction::StructureBreachedEvent>& breachCur,
        engine::events::ChannelCursor<MusicIntensityEvent>& intensityCur,
        engine::events::ChannelCursor<MusicStingerEvent>& stingerCur,
        const ListenerState& listener,
        simd_float3 listenerPosCm,
        bool bossPhase2Active) {

        // 1. Update live arena geometry if the boss breached a pillar or wall:
        bus.drainEach(breachCur, [&](const auto& ev) {
            acoustics.applyStructureBreachEvent(ev.payload);
        });
        const DynamicRoomEstimate room = acoustics.estimateRoomAcoustics(listenerPosCm);
        spatial.setListener(listener);
        spatial.setRoomAcoustics(room.toRoomAcoustics());

        // 2. Auto-trigger modal impacts (steel parry clangs, heavy flesh/plate hits):
        spatial.consumeCombatImpacts(bus, combatCur, /*acousticBvh=*/nullptr);

        // 3. Drive bar-quantized boss music & parry stingers:
        music.consumeEvents(bus, intensityCur, stingerCur);
        if (bossPhase2Active) {
            music.requestSectionTransition(MusicSection::Boss, MusicQuantize::NextBar, /*useBridge=*/true);
        }
    }

    // Lock-free 48 kHz RT audio callback (256 frames, 0 heap allocations, ~13 us):
    void renderAudioBlock(
        float* outInterleavedLR, float* outL, float* outR,
        float* monoScratch, float* busL, float* busR,
        const AeroacousticInput& swordMotion,
        uint32_t frames) {

        mixGraph.beginBlock();

        // Spatial combat & modal impacts -> Combat bus (high HDR SPL on clash):
        spatial.renderBlock(outInterleavedLR, frames, 48000.0f);
        for (uint32_t i = 0; i < frames; ++i) {
            busL[i] = outInterleavedLR[2u * i];
            busR[i] = outInterleavedLR[2u * i + 1u];
        }
        mixGraph.submitBusAudio(MixBusId::Combat, busL, busR, frames, /*physicalSplDb=*/104.0f);

        // Strouhal blade whoosh -> Foley bus:
        bladeWhoosh.renderBlock(swordMotion, monoScratch, frames);
        mixGraph.submitBusAudio(MixBusId::Foley, monoScratch, monoScratch, frames, 84.0f);

        // Adaptive score -> Music bus:
        music.renderBlock(busL, busR, frames);
        mixGraph.submitBusAudio(MixBusId::Music, busL, busR, frames, 76.0f);

        // Final HDR loudness + sidechain ducking + -1.0 dBTP limiter:
        (void)mixGraph.processMixBlock(outL, outR, frames);
    }
};
```

---

## 8. Combat Cinematography: `CameraDirector` Lock-On, `TraumaShake` & Rack-Focus

`engine::camera::CameraDirector` blends camera rigs cleanly across priority layers (`FollowSpringArm:10`, `CombatLockOn:20`, `AimOverShoulder:30`, `CinematicRail:100`, plus custom cutscene slots `4..15` via `addCustomLayer`) with **0 heap allocations** in `update()` and `buildGpuOpticsPacket()`:

- **Dynamic Lock-On Framing (`CombatLockOnRig`):** Keeps both hero and towering boss readable on screen using rule-of-thirds offset (`rule_of_thirds_right_cm: 65`), adaptive arm extension (`340..520 cm`), collision sphere pull-in (`probe_radius_cm: 18`), and a `32 mm f/2.8` cinema lens.
- **Event-Driven `TraumaShake` (`trauma²`):** `traumaShake().consumeEvents(bus, combatCur, detachCur, camPosCm, 1500.0f)` converts boss slams, clashes, and armor detaches into distance-attenuated spring recoil (`recoil_omega: 26`, `max_roll_rad: 0.055`, `max_translate_cm: 6.5`) that decays smoothly (`exp_decay_rate: 2.4`).
- **Diopter-Space Rack-Focus:** On a guard-break riposte, calling `director.beginRackFocus(currentDistM, bossWeakpointDistM, 0.28f)` executes a quintic smootherstep focus pull with physical focus breathing (`focus_breathing_strength: 0.65`).

```cpp
#include "Engine/Camera/CameraDirector.hpp"

using namespace engine::camera;

CameraPose updateBossCamera(
    CameraDirector& director,
    engine::events::EventBus& bus,
    engine::events::ChannelCursor<engine::events::CombatImpactEvent>& combatCur,
    engine::events::ChannelCursor<engine::events::MemberDetachedEvent>& detachCur,
    const CameraDirector::UpdateInputs& inputs,
    simd_float3 currentCamPosCm,
    bool riposteTriggeredThisFrame,
    float bossWeakpointDistM) {

    // 1. Feed live CombatImpactEvent & MemberDetachedEvent into quadratic TraumaShake:
    director.traumaShake().consumeEvents(bus, combatCur, detachCur, currentCamPosCm, 1500.0f);

    // 2. Smoothly blend CombatLockOn layer (priority 20) active during boss engagement:
    director.setLayerTargetWeight(/*slot=*/1u, 1.0f);

    // 3. Snap focus onto exposed boss weakpoint during riposte slow-motion:
    if (riposteTriggeredThisFrame) {
        director.beginRackFocus(/*fromM=*/4.0f, bossWeakpointDistM, /*durSec=*/0.28f);
        director.traumaShake().addTrauma(0.55f);
    }

    // 4. Evaluate blended pose (0 heap allocations):
    return director.update(inputs);
}
```

### 8.1 Mid-Fight Phase-2 Cutscene Handoff Without Overwriting `FollowSpringArm`

When triggering a mid-fight Phase-2 boss transformation sequence via `engine::cinematics::SequencePlayer`, **never** pass slot `0u` to `SequencePlayer::applyToCameraDirector` (slots `0..3` are built-in: `0 = FollowSpringArm`, `1 = CombatLockOn`, `2 = AimOverShoulder`, `3 = CinematicRail`). Always allocate a dedicated custom layer (`4..15`) at encounter initialization:

```cpp
#include "Engine/Cinematics/Sequencer.hpp"

// Allocate once at boss arena boot (returns slot in 4..15, priority 120 > CombatLockOn 20):
const uint32_t phase2CutsceneSlot = director.addCustomLayer(
    /*priority=*/120,
    BlendTransitionMode::CriticallyDampedSpring,
    /*blendRate=*/11.0f);

// During Phase-2 transformation playback (0 steady-state heap allocations):
// player.step(dtSec, evalFrame, bus);
// engine::cinematics::SequencePlayer::applyToCameraDirector(director, phase2CutsceneSlot, evalFrame.camera);
```

---

## 9. Crash-Safe Checkpointing (`AtomicSaveJournal`) & 18-Probe Replay Desync Bisection

When the boss crosses into Phase 2 (or falls), `InputCombat` emits `CheckpointDirtyEvent`, waking the `0 Hz EventDriven` `CheckpointIO` domain. Every boss checkpoint is committed through **`AtomicSaveJournal`** (`"ORSJ"` v1, 128 B header) with macOS **`F_FULLFSYNC`**, hardware ARMv8 **CRC32 + SHA-256 + constant-time HMAC-SHA256**, and a verified 2-slot rotating backup ring (`.bak0`, `.bak1`) so a mid-save power loss can **never** corrupt the player's progress.

Simultaneously, QA and CI record entire boss encounters in **`LongReplayArchive`** (`"ORLR"` v1, planar RLE+delta + LZFSE, **`< 500 KiB` for a full 1-hour / 216,000-tick 60 Hz session**) alongside a 32 B/tick **`SubsystemDigestTrace`** covering all 5 deterministic subsystems (`Physics`, `Ai`, `Combat`, `Weather`, `Economy`). If a boss fight ever diverges across builds or thread counts (`1T` vs `18T`), **`DesyncBisector::bisectTraces`** pinpoints the exact divergent tick and offending subsystem in **`≤ ceil(log2(216,001)) = 18` probes**!

```cpp
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"

using namespace engine::persistence::frontier;

void commitBossPhaseCheckpointAndVerifyReplay(
    engine::core::ConfigRegistry& configs,
    std::span<const uint8_t> bossCheckpointPayload,
    uint64_t encounterSeed,
    const SubsystemDigestTrace& ref1TTrace,
    const SubsystemDigestTrace& cand18TTrace) {

    // 1. Crash-safe ACID phase checkpoint commit (F_FULLFSYNC + HW SHA-256/HMAC + .bak ring):
    const auto journalCfg = *engine::core::requireConfigOrThrow(
        AtomicSaveJournalConfig::loadDefaultConfig(configs));
    const std::string_view keyStr = "boss-encounter-hmac-key-v1";
    const std::span<const uint8_t> keySpan(
        reinterpret_cast<const uint8_t*>(keyStr.data()), keyStr.size());

    AtomicSaveJournal journal("Saved/BossCheckpoints", journalCfg, keySpan);
    CommitMetadata meta{};
    meta.schemaVersion = 1u;
    meta.worldSeed     = encounterSeed;

    auto commitRes = journal.commitSlot("vanguard_phase2", bossCheckpointPayload, meta);
    if (commitRes) {
        // Guaranteed on physical NVMe NAND flash; previous valid save safely rotated to .bak0!
        const CommitReceipt& receipt = commitRes.value();
        (void)receipt;
    }

    // Automatic corruption-proof load on boss retry:
    auto loadRes = journal.loadWithRecovery("vanguard_phase2");
    if (loadRes && loadRes.value().report.recoveredFromBackup) {
        // Primary .sav was corrupted externally; cleanly recovered highest verified backup generation!
    }

    // 2. O(log T) replay desync bisection across 5 subsystems (<= 18 probes for 216,000 ticks):
    const auto bisectorCfg = *engine::core::requireConfigOrThrow(
        LongReplayDesyncBisectorConfig::loadDefaultConfig(configs));
    auto bisectRes = DesyncBisector::bisectTraces(ref1TTrace, cand18TTrace, bisectorCfg.bisectorMaxProbes);
    if (bisectRes && bisectRes.value().diverged) {
        const auto& r = bisectRes.value();
        // Exact culprit pinpointed in <= 18 probes:
        // r.firstDivergentTick, r.offendingSubsystem (Physics|Ai|Combat|Weather|Economy),
        // r.expectedSubsystemCrc vs r.actualSubsystemCrc, r.probeCount!
    }
}
```

### 9.1 Instant Random-Access Scrubbing Over a 1-Hour Boss Practice Session (`LongReplayArchiveReader`)

When QA reproduces a subtle Phase-2 parry bug 42 minutes into a session, `LongReplayArchiveReader::scrubToTick` decodes **only** the nearest prior compressed keyframe (`keyframe_interval_ticks: 3600` = 1 minute) and **only** the planarized LZFSE input chunk(s) covering `[kfTick + 1 .. targetTick]` — skipping straight to the exact divergent tick without replaying from tick 0:

```cpp
template <class RestoreFn, class StepFn, class DigestFn>
void scrubBossReplayToDivergentTick(
    std::span<const uint8_t> orlrArchiveBytes,
    uint32_t targetTick,
    RestoreFn&& restoreEncounterState,
    StepFn&& stepEncounterTick,
    DigestFn&& computeEncounterDigest) {

    auto readerRes = LongReplayArchiveReader::open(orlrArchiveBytes);
    if (!readerRes) return;

    const auto& reader = readerRes.value();
    auto scrubRes = reader.scrubToTick(
        targetTick,
        std::forward<RestoreFn>(restoreEncounterState),
        std::forward<StepFn>(stepEncounterTick),
        std::forward<DigestFn>(computeEncounterDigest));

    if (scrubRes) {
        const LongScrubReport& rep = scrubRes.value();
        // rep.keyframeTick <= targetTick, rep.chunksDecoded (typically 1),
        // rep.ticksReplayed (<= 3599), rep.finalDigest verified against keyframe digest!
        (void)rep;
    }
}
```

---

## 10. Complete Boss Encounter `ORRA_CONFIG_OVERRIDES` Profile

Drop these minimal, strict RFC 8259 partial JSON overlays into `Overrides/BossArena/` and launch with `ORRA_CONFIG_OVERRIDES=Overrides/BossArena` (every key verified against its base mirrored config on disk):

```jsonc
// Overrides/BossArena/Core/system_scheduler_config.json
{
  "schema_version": 1,
  "allow_parallel": true,
  "input_combat_hz": 120,
  "rigid_physics_hz": 120,
  "rigid_physics_substeps": 2,
  "animation_ik_hz": 120,
  "audio_haptics_hz": 60,
  "ai_htn_planning_hz": 20
}

// Overrides/BossArena/AI/tactical_lookahead_config.json
{
  "schema_version": 1,
  "max_ply_depth": 4,
  "root_parallel_trees": 16,
  "iterations_per_root": 40,
  "ucb_exploration_c": 1.35
}

// Overrides/BossArena/AI/utility_adaptive_ai_config.json
{
  "schema_version": 1,
  "habit_ema_alpha": 0.22,
  "min_observations_for_adaptation": 3,
  "max_global_adaptation_cap": 0.65,
  "max_feint_rate": 0.45,
  "max_delayed_swing_prob": 0.40,
  "max_heal_punish_bonus": 0.40
}

// Overrides/BossArena/Combat/posture_and_clash_config.json
{
  "schema_version": 1,
  "perfect_deflect_window_sec": 0.055,
  "timed_parry_window_sec": 0.125,
  "clash_simultaneity_window_sec": 0.065,
  "guard_break_stagger_sec": 1.65,
  "riposte_window_sec": 1.4,
  "riposte_damage_multiplier": 2.4,
  "hitstop_min_time_scale": 0.04
}

// Overrides/BossArena/Combat/part_break_system_config.json
{
  "schema_version": 1,
  "default_weakpoint_multiplier": 2.25,
  "default_armor_absorption_ratio": 0.72,
  "default_detach_eject_speed_mps": 2.8,
  "default_detach_spin_rad_s": 5.5
}

// Overrides/BossArena/Physics/Rigid/Frontier/featherstone_articulation_config.json
{
  "schema_version": 1,
  "substeps_per_frame": 4,
  "integrator": "rk4",
  "gravity_mps2": -9.80665,
  "enable_parallel": true
}

// Overrides/BossArena/Audio/dynamic_mix_and_music_config.json
{
  "schema_version": 1,
  "target_integrated_lufs": -14.0,
  "limiter_ceiling_dbtp": -1.0,
  "hdr_window_floor_db": 62.0,
  "hdr_window_ceiling_db": 132.0,
  "stem_crossfade_ms": 400.0
}

// Overrides/BossArena/Camera/camera_director_config.json
{
  "schema_version": 1,
  "combat_lock_on": {
    "base_arm_length_cm": 340.0,
    "max_arm_length_cm": 520.0,
    "camera_height_offset_cm": 185.0,
    "rule_of_thirds_right_cm": 65.0
  },
  "trauma_shake": {
    "max_roll_rad": 0.055,
    "max_translate_cm": 6.5,
    "event_falloff_radius_cm": 1500.0
  }
}

// Overrides/BossArena/Persistence/Frontier/atomic_save_journal_config.json
{
  "schema_version": 1,
  "backup_ring_count": 2,
  "require_full_fsync": true,
  "require_hmac_verification": true,
  "verify_backup_on_rotate": true,
  "enable_hardware_sha256": true
}
```

---

## 11. Apple M5 Max Frame-Time & Memory Budget Scorecard

All budgets below reflect verified M5 Max measurements (`ARCHITECTURE.md`) and enforced CI test gates (`CombatMechanicsToolingTest.cpp`, `AiRuntimeTest.cpp`, `FrontierAiCoreTest.cpp`, `ComposableSensesTest.cpp`, `FrontierRagdollTest.cpp`, `DecimaAudioUpgradeTest.cpp`, `FrontierPersistenceTest.cpp`) within a **60 fps (`16.67 ms`)** frame:

| Boss Encounter Subsystem | Cadence | Amortized CPU / Frame (M5 Max) | Per-Encounter Memory Footprint | Key Invariant / Zero-Alloc Gate |
| --- | --- | ---: | --- | --- |
| **`SystemScheduler` + `EventBus`** | Every frame | **`0.17 µs`** serial / `1.04 µs` parallel (`7.48 ns/event`) | `<= 0.4 MiB` (8 channels) | `0` heap allocs; deterministic DAG waves |
| **`SensoryCortex` + 5 Senses** | 20 Hz | `< 15 µs` amortized | `212 B` cortex + `68 B`/sense | Multi-modal belief fusion into HTN |
| **HTN `WorldState` + `OpponentHabitModel` + `UtilityScorer`** | 20 Hz | **`28.2 ns/plan`** + `< 5 µs` utility | `64 B` habit model + `32 B` brain | `0` allocs; hard `0.65` fairness cap |
| **4-Ply MCTS `TacticalLookaheadPlanner`** | 20 Hz | `< 80 µs` amortized (16 roots × 40 iters) | `8 KiB` stack pool / root (`32 B/node`) | `0` heap allocs; deterministic seed |
| **`ActionTimeline` + `PostureAndClash` + `PartBreakWorld` + `DamageModel`** | 120 Hz | **`15.27 ns/strike`** (NEON 4-wide); `< 60 µs` total | `<= 448 B` timeline + `<= 72 B` posture + `<= 2 KiB` assembly | `0` allocs; exact 8-substep swept hitboxes |
| **`AbilityComponent` (Elemental Synergies)** | 120 Hz | `< 10 µs` | `<= 960 B` / actor | Deterministic wet/oil/frost/rain reactions |
| **`FeatherstoneArticulation` + `ArticulatedRig` + `EuphoriaBalance`** | 120 Hz (2–4× sub) | `< 350 µs` (2× 120 Hz steps) | `< 256 B/link` + `80 B/bone` SoA | `0.000000 m` joint sep; `1T == 18T` exact |
| **Arena Pillar `DestructionWorld`** | **0 Hz `EventDriven`** | **`0.00 µs` idle** (`232.7 ns` on breach) | `528 B` world + `< 1 KiB` active state | Wakes strictly on `CombatImpactEvent` |
| **`SpatialAudio` + `ProceduralFoley` + `Acoustics` + `DynamicMixAndMusic`** | 60 Hz + 48 kHz RT | **`13.00 µs` / 256-sample RT block** (`0.24%` RT budget) | 32 phys / 128 virt voices (`<= 2.4 MiB`) | `0` allocs in RT callback; live breach RT60 |
| **`CameraDirector` (Lock-On + Trauma + Rack-Focus)** | Display Hz | `< 15 µs` | `<= 1024 B` `CinemaCameraRig` | `0` allocs in `update` + `buildGpuOpticsPacket` |
| **`AtomicSaveJournal` + `LongReplayArchive` + `DesyncBisector`** | **0 Hz `EventDriven`** | **`0.00 µs` idle** (`F_FULLFSYNC` on phase transition) | `< 500 KiB` for 1-hr 216,000-tick replay | `<= 18` probes for full-hour desync bisect |
| **Total Non-Render Boss Simulation CPU** | **60 Hz Display** | **`~0.60 ms` (< 3.6% of 16.67 ms budget)** | **`< 6 MiB` CPU total** | Leaves `> 16 ms` for world + 4K Metal GPU |

---

## 12. Boss Encounter QA & Balance Audit Checklist

- [ ] **No Input Reading Verified:** Confirm `OpponentHabitModel::observeAction` is called strictly after player actions enter active/committed frames — never from raw unbuffered controller state.
- [ ] **Frame-Data Fairness Audit Passed:** Run `CombatBalanceAuditor::auditMoveSet(bossMoves)` and verify `0` violations (`startup >= 2`, `parry >= 3`, no infinite hitstun loops, warp stretch `<= 1.65×`).
- [ ] **Three `loadEngine<T>` Configs Loaded Cleanly:** `WorldStateConfig`, `DamageModelConfig`, and `ArticulatedRagdollConfig` loaded via `configs.loadEngine<T>(...)` with `ConfigRegistry` strict checks passing (`0` `UnknownKey`).
- [ ] **Unit Boundary Audited (`cm` vs. `m`):** All world poses converted `cm * 0.01f` before entering `FeatherstoneArticulationWorld`; `measureMaxJointSeparationM` == `0.000000 m` across Phase 1 & Phase 2.
- [ ] **Event-Driven Domains Sleep at 0.00 µs Idle:** Confirm via `SystemScheduler::stats(Domain::FractureDeformation)` and `stats(Domain::CheckpointIO)` that tick count stays `0` between impacts and phase transitions.
- [ ] **Live Acoustic Breach Verified:** Breaking an arena pillar fires `StructureBreachedEvent` → `AcousticPropagationEngine::applyStructureBreachEvent` and shifts measured `DynamicRoomEstimate` RT60.
- [ ] **Power-Loss Checkpoint Recovery Tested:** Truncate `vanguard_phase2.sav` after two phase commits and confirm `AtomicSaveJournal::loadWithRecovery` transparently restores `.bak0` with valid HMAC-SHA256.
- [ ] **18-Core Determinism Proof:** Run a full scripted boss kill at `1T` and `18T`, feed both `SubsystemDigestTrace`s into `DesyncBisector::bisectTraces`, and verify `report.diverged == false`.
