---
name: ai-character-choreography-and-crowds
description: "Use when building autonomous NPC minds, 5-sense perception, encounter choreography, path blocking, universal triggers, broad gameplay systems, multi-modal swarms, or GPU massive crowds through AiAndGameplayStudio and CharacterMindComposer. Covers sampleNarrativeTension(), fireTriggerEvent(), and Cinema/Audio coupling."
---

# AI minds, encounter choreography, and crowds

`engine::api::AiAndGameplayStudio` (`OrraMetal/Engine/API/AiAndGameplayStudio.hpp`, config `OrraMetal/Engine/Config/API/ai_and_gameplay_studio_config.json`) composes OrraMetal's 5-sense perception, character psychology, HTN/tactical AI, encounter choreography, gameplay framework, navigation, and GPU massive crowd simulation. Unused modules remain `nullptr` (`0 B`).

## Core AI, choreography, and crowd modules

| Domain | Header (`OrraMetal/Engine/`) | Capabilities |
|---|---|---|
| Character Mind | `API/CharacterMindComposer.hpp` + `AI/Character/` (`PersonalityAndEmotion`, `BeliefAndTheoryOfMind`, `DrivesAndSchedules`, `RelationshipsAndNemesis`, `CombatStyleAndMotorQuirks`, `MicroBehaviorsAndPresence`) | Opt-in `MindFeatures` per archetype: OCEAN/PAD emotion, theory-of-mind beliefs, daily drives/schedules, nemesis memory, combat motor quirks, micro-behaviors |
| 5-Sense Cortex | `AI/Senses/SensoryCortex.hpp` (`Sight`, `Hearing`, `Touch`, `Smell`, `Taste`) | Physical sight cones, acoustic hearing masking (weather/blast), touch/smell/taste stimuli fused into `SensoryCortexSystem` events |
| Encounter Choreography | `AI/Choreography/EncounterChoreographer.hpp`, `EncounterTemplatesAndAuditor.hpp` | Beat-structured encounter staging, pacing phases, template validation & deadlock/fairness auditing |
| Path & Blocking | `AI/Choreography/NpcPathAndBlockingSystem.hpp` | Walk-to-mark staging, actor paths, arrival signals, gait control, cue emission (also used by Stage) |
| Universal Triggers | `AI/Choreography/UniversalTriggerSystem.hpp` | Unified signal bus, typed blackboard floats, encounter phase transitions, scripted conditions |
| Broad Gameplay | `Gameplay/Systems/BroadGameplaySystems.hpp`, `GameplayFramework.hpp`, `AbilitySystem.hpp` | Quests, inventory/crafting, economy, factions, status effects, abilities, gameplay tags |
| Combat & Tactics | `Combat/` (`PostureAndClash`, `DamageModel`, `PartBreakSystem`, `ActionTimeline`, `CombatInspector`) + `AI/` (`SquadDirector`, `PacingAndResponse`, `InfluenceMap`, `TacticalQuery`, `TacticalLookahead`, `SmartObjects`, `UtilityAdaptiveAI`, `TinyNeuralAI`, `EnvironmentalAffordances`, `ArchetypeBuilder`) | Posture/clash combat, limb/armor part breaks, squad coordination, pacing director, utility/neural selection |
| Crowds & Navigation | `AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp`, `AI/Frontier/GpuMassiveCrowdSim.hpp`, `Navigation/` (`DynamicNavMesh`, `MultiRadiusHpaNav`, `VolumetricNavOctree`, `MovingPlatformAndFlowField`) | Ground/aerial/aquatic multi-modal navigation, HPA* multi-radius paths, 3D octree flight nav, Metal 3.1 GPU massive crowd simulation |

## Composing minds and ticking the Studio

```cpp
#include "Engine/API/AiAndGameplayStudio.hpp"
using namespace engine::api;

AiAndGameplayStudio ai;
MindFeatures mind{};
mind.enableSight = true;
mind.enableHearing = true;
mind.enablePersonality = true;
mind.enableBeliefs = true;
(void)ai.initialize(configs, mind);
(void)ai.enableChoreography();
(void)ai.enableUniversalTriggers();
(void)ai.enableGpuMassiveCrowd();

MindTickContext ctx{};
ctx.eventBus = &core.events();
ctx.simTimeNs = core.scheduler().nowNs();
auto summary = ai.tick(core.registry(), engine::units::Seconds{ 1.0f / 60.0f }, ctx);
```

Inside `OrraEngine::stepFrame()`, Phase 4 automatically populates `ctx.sensoryEnv` (rain rate, 3D wind, ambient temperature, relative humidity) from `WorldAndWeatherStudio::weatherCore()` whenever the caller leaves weather fields unset.

## Narrative tension and Cinema/Audio bridging (`sampleNarrativeTension()`)

`ai.sampleNarrativeTension()` computes a zero-allocation `[0, 1]` tension signal by taking the max across:
1. `PacingAndResponse` (`director.intensity01()`),
2. `UniversalTriggerSystem` (`"narrative.tension"` blackboard key and current encounter phase),
3. `EncounterChoreographer` (`triggers().getBlackboardFloat("narrative.tension")` and encounter phase).

`OrraEngine::stepFrame()` feeds `sampleNarrativeTension()` straight into `CinemaAndAutomationStudio`'s `CinemaFrameInput::targetTension01`, and Cinema/Stage cues can drive AI back via `ai.fireTriggerEvent("signal_name", payloadValue)` (delivering both a hashed signal and a blackboard float into `TriggerWorld` and `EncounterChoreographer`).

## Bench labs and engine tests

- Bench labs (no game launch): `bench { lab: "routes", settings: true }`, `bench { lab: "arena", settings: true }` (note: the generic Arena bench tests engine squads, not Saint Orra's apparitions).
- Tests: `AiRuntimeTest`, `ComposableSensesTest`, `CharacterPsychologyAndDrivesTest`, `CharacterBeliefsNemesisPresenceTest`, `NpcChoreographyAndTriggersTest`, `LivingWorldAiTest`, `FrontierAiCoreTest`, `FrontierAiNextGenTest`, `CrowdsSwarmsAndMultiModalNavTest`, `BroadGameplaySystemsTest`, `FrontierNavigationTest`.
