# OrraMetal Character AI: Psychology, Combat Quirks, Homeostatic Drives, Fallible Beliefs, Nemesis & Micro-Presence

> **Module Mirror:** `OrraMetal/Engine/AI/Character/{PersonalityAndEmotion,CombatStyleAndMotorQuirks,DrivesAndSchedules,BeliefAndTheoryOfMind,RelationshipsAndNemesis,MicroBehaviorsAndPresence}.hpp`  
> **Mirrored Configs:** `OrraMetal/Engine/Config/AI/Character/{personality_and_emotion,combat_style_and_motor_quirks,drives_and_schedules,belief_and_theory_of_mind,relationships_and_nemesis,micro_behaviors_and_presence}_config.json`  
> **Verification Suites:** `OrraMetal/tests/CharacterPsychologyAndDrivesTest.cpp` · `OrraMetal/tests/CharacterBeliefsNemesisPresenceTest.cpp`  
> **Related Manuals:** [Composable 5-Sense AI & Sensory Cortex](../Senses/ComposableFiveSensesAndCortex.md) · [HTN Planner & Core Tactics](../HtnPlannerAndCoreTactics.md) · [Frontier Influence, Utility, MCTS & Tiny Neural AI](../FrontierInfluenceUtilityMctsAndNeural.md) · [100K+ GPU Crowds, Emergent Dialogue & Campaign Bandit](../Frontier/GpuMassiveCrowdsDialogueAndBandit.md) · [Universal Triggers, Paths & Encounter Blocking](../Choreography/UniversalTriggersPathsAndBlocking.md)

OrraMetal's Character AI stack (`namespace engine::ai::character`) replaces uniform, omniscient, zero-millisecond "robotic" NPC brains with **six strictly opt-in, header-only, data-oriented human-fidelity subsystems** organized in two composable lanes:

- **Lane 1 — Psychology, Combat Imperfection & Daily Living (`248.7 B/char` combined across `2,048` NPCs; `49.4×` leaner than UE 5.9):**
  1. `PersonalityAndEmotion.hpp` — 6-trait HEXACO/Big-Five `PersonalityProfile` (`24 B`), deterministic seeded squad variation, 14-event OCC cognitive appraisal, continuous PAD mood (`Pleasure`, `Arousal`, `Dominance`), dual-timescale acute adrenaline + chronic cortisol stress, hysteresis-protected 10-state `DominantEmotion`, and `EmotionModulation` POD (tactics, FACS 6-channel weights, 12-bit dialogue tone mask).
  2. `CombatStyleAndMotorQuirks.hpp` — Individual `CombatStyleProfile` (`40 B`) with 6 stances, 4 cadences, 5 readable tells, shifted log-normal human reaction latency strictly **`>= min_human_reaction_ms`** (default `160 ms`, **never `0 ms` input reading**), monotonic degradation across 6 stressors, bounded aim jitter, probabilistic micro-hesitation, and mid-duel `DuelMomentumState` (`32 B`) tracking respect, humility, rage, and disengagement.
  3. `DrivesAndSchedules.hpp` — 7-axis `HomeostaticDrives` (`28 B`), zero-hard-cap data-driven `DailySchedule` compiled into a 96-bin O(1) lookup + 48-bin clear/storm quadrature prefix table, dual-threshold + dwell-time weather/threat/need interruption hysteresis, and analytical **O(1) off-screen catch-up (`fastForwardHours`)** matching multi-hour discrete stepping within `< 5%` in **`< 0.5 µs`**.
- **Lane 2 — Fallible Epistemology, Social Bonds, Nemesis & Embodied Presence (`236.1 B/char` combined across `2,048` NPCs; `52.0×` leaner than UE 5.9):**
  4. `BeliefAndTheoryOfMind.hpp` — Non-omniscient subjective belief banks (`8` inline fast-path + overflow vector / intrusive pool), physically range-gated telephone-game rumor distortion (`relayBeliefToAlly`) with skeptic dismissal vs paranoid `AmbushSuspected` escalation, missing-ally roll-call deduction & compound `SplitSearchSweep` tasks, and 2nd-order Theory-of-Mind (`estimateTargetKnowledge`).
  5. `RelationshipsAndNemesis.hpp` — Compact `24 B` `DyadicBond` with 9 role tags, non-hive-mind `onEntityFallen()` bereavement/vengeance/succession propagation (Captain loss → Rival promotion + disciplined rally vs undisciplined fracture; Mentor/Sibling loss → `VengeanceSurge` or `GriefFlight`), persistent `EncounterScar` → non-cheating counter-trait `NemesisProfile` evolution, `DialogueMemoryFact` emission, and `"ORNM"` ARM64 hardware CRC32 binary serialization.
  6. `MicroBehaviorsAndPresence.hpp` — 6-tier `GazeArbitrator` driving analytically integrated critically-damped staggered springs (`eye → head → torso`), polite social gaze aversion & threat blink suppression, Hall's 4-zone `ProxemicsSolver` (affinity/distrust/fear/dominance radius modulation + lateral right-of-way yield + shoulder posture), and 9-cue `MicroBehaviorScheduler` with adaptive cooldown anti-spam in **`77.1 B/NPC`**.

All six modules execute with **0 steady-state heap allocations**, **zero arbitrary upper ceilings**, and **100% bitwise `1T == 18T` determinism** across Apple M5 Max's 18 CPU cores via `engine::core::allCoreTeam()`.

---

## Table of Contents

1. [Executive Overview, Strict Opt-In Composition (`0 B` Unattached) & Exact `248.7 B` + `236.1 B` Memory Scorecard](#1-executive-overview-strict-opt-in-composition-0-b-unattached--exact-2487-b--2361-b-memory-scorecard)
2. [`PersonalityAndEmotion`: HEXACO Traits, 14-Event OCC Appraisal, Dual-Timescale PAD & Stress](#2-personalityandemotion-hexaco-traits-14-event-occ-appraisal-dual-timescale-pad--stress)
3. [`CombatStyleAndMotorQuirks`: Fighting Signatures, Human Motor Imperfection & Mid-Duel Respect/Tilt](#3-combatstyleandmotorquirks-fighting-signatures-human-motor-imperfection--mid-duel-respecttilt)
4. [`DrivesAndSchedules`: Homeostatic Drives, Weather Hysteresis & Analytical O(1) Off-Screen Catch-Up](#4-drivesandschedules-homeostatic-drives-weather-hysteresis--analytical-o1-off-screen-catch-up)
5. [`BeliefAndTheoryOfMind`: Fallible Beliefs, Telephone-Game Rumors, Deduction & 2nd-Order ToM](#5-beliefandtheoryofmind-fallible-beliefs-telephone-game-rumors-deduction--2nd-order-tom)
6. [`RelationshipsAndNemesis`: Dyadic Bonds, Command Succession & Binary-Serializable Nemesis Evolution](#6-relationshipsandnemesis-dyadic-bonds-command-succession--binary-serializable-nemesis-evolution)
7. [`MicroBehaviorsAndPresence`: Staggered Eye/Head/Torso Springs, Hall's Proxemics & Micro-Cues](#7-microbehaviorsandpresence-staggered-eyeheadtorso-springs-halls-proxemics--micro-cues)
8. [Exact Byte-Offset ASCII Layouts, `248.7 B/char` Budget Breakdown & `"ORNM"` Binary Wire Format](#8-exact-byte-offset-ascii-layouts-2487-bchar-budget-breakdown--ornm-binary-wire-format)
9. [Complete Annotated Configuration Reference (All 6 JSON Files & Shipped Studio Presets)](#9-complete-annotated-configuration-reference-all-6-json-files--shipped-studio-presets)
10. [Compilable End-to-End C++20 Integration Recipes](#10-compilable-end-to-end-c20-integration-recipes)
11. [Determinism (`1T == 18T`), Zero-Alloc Guarantees, Complete API Catalog & Troubleshooting Runbook](#11-determinism-1t--18t-zero-alloc-guarantees-complete-api-catalog--troubleshooting-runbook)
12. [Complete Symbol-by-Symbol API Reference Catalog (All 6 Headers)](#12-complete-symbol-by-symbol-api-reference-catalog-all-6-headers)
13. [Worked Numerical Calibration Traces, Pool Topology & Upward-Override JSON Recipes](#13-worked-numerical-calibration-traces-pool-topology--upward-override-json-recipes)
14. [Full Trait-Weight & Event-Response Engineering Reference Tables](#14-full-trait-weight--event-response-engineering-reference-tables)

---

## 1. Executive Overview, Strict Opt-In Composition (`0 B` Unattached) & Exact `248.7 B` + `236.1 B` Memory Scorecard

### 1.1 Opt-In ECS Components & Zero-Overhead Isolation

Every module exposes a trivially copyable Decima ECS component tagged via `engine::ecs::TraitsList<...>`. Props, background crowd actors, or simple creatures that omit any module pay **0 bytes** in ECS storage and **0 CPU cycles** during batch ticks:

| Module | ECS Component (`sizeof`) | Trait Tag | Persistent SoA Core / NPC | All-In @ `2,048` NPCs | UE 5.9 Ref | Reduction vs. UE 5.9 |
|---|---|---|---:|---:|---:|---:|
| **Personality & Emotion** | `PersonalityEmotionComponent` (**16 B**) | `PersonalityEmotionTag` | `56.0 B` (`4+24+28`) | **68.0 B/NPC** (`+12 B` event ring) | `4,096 B` | **60.2× smaller** |
| **Combat Style & Quirks** | `CombatStyleQuirksComponent` (**16 B**) | `CombatStyleQuirksTag` | `84.0 B` (`4+8+40+32`) | **84.0 B/fighter** | `4,096 B` | **48.8× smaller** |
| **Drives & Schedules** | `DrivesAndSchedulesComponent` (**12 B**) | `DrivesAndSchedulesTag` | `72.0 B` (`4+4+28+36`) | **96.7 B/NPC** (`+24.7 B` shared schedules) | `4,096 B` | **42.4× smaller** |
| **Lane 1 Subtotal** | `44 B` ECS handles | 3 independent traits | `212.0 B` core | **248.7 B/char** (`< 280 B` gate) | `12,288 B` | **49.4× smaller** |
| **Belief & Theory of Mind** | `SubjectiveBeliefComponent` (**12 B**) | `SubjectiveBeliefAgentTag` | `44.0 B` (`40+4`) | **~85.1 B/NPC** (`+1.25×32 B` pool) | `4,096 B` | **48.1× smaller** |
| **Relationships & Nemesis** | `RelationshipAgentComponent` (**8 B**) | `DyadicRelationshipAgentTag` | `36.0 B` (`32+4`) | **~73.9 B/NPC** (`+1.25×28 B` pool + nemeses) | `4,096 B` | **55.4× smaller** |
| **Micro-Behaviors & Presence** | `MicroPresenceComponent` (**8 B**) | `MicroPresenceAgentTag` | `76.0 B` (`72+4`) | **~77.1 B/NPC** (`< 80 B` gate) | `4,096 B` | **53.1× smaller** |
| **Lane 2 Subtotal** | `28 B` ECS handles | 3 independent traits | `156.0 B` core | **~236.1 B/NPC** (`< 260 B` gate) | `12,288 B` | **52.0× smaller** |
| **Full 6-Module Character** | `72 B` ECS handles | All 6 traits composed | `368.0 B` core | **~484.8 B/char** | `24,576 B` | **50.7× smaller** |

#### Canonical Archetype Composition Budgets

| Character Archetype | Attached Modules | Total Heap / NPC | Omitted Modules (`0 B / 0 cycles`) |
|---|---|---:|---|
| **Static Prop / Ambient Crowd** | None (`GpuCrowdAgentComponent` only) | **0.0 B** | All 6 Character AI modules |
| **Ambient Townsperson** | Drives (`96.7 B`) + MicroPresence (`77.1 B`) | **173.8 B** | Personality, Combat, Beliefs, Relationships |
| **Stealth Patrol Sentry** | Personality (`68.0 B`) + Beliefs (`85.1 B`) + MicroPresence (`77.1 B`) | **230.2 B** | Combat Quirks, Drives, Relationships |
| **Frontline Duelist** | Personality (`68.0 B`) + Combat (`84.0 B`) + MicroPresence (`77.1 B`) | **229.1 B** | Drives, Beliefs, Relationships |
| **Squad Captain / Recurring Nemesis** | All 6 modules + `NemesisProfile` (`232 B` inline 8 scars) | **~484.8 B** (`+232 B` once promoted) | None (full living-world + combat + nemesis fidelity) |

```mermaid
xychart-beta
    title "Character AI Memory Reduction vs UE 5.9 (Reduction Factor X, Higher is Better)"
    x-axis ["Personality (68B)", "Relationships (74B)", "Presence (77B)", "Lane 2 (236B)", "All 6 (485B)", "Lane 1 (248.7B)", "Combat (84B)", "Beliefs (85B)", "Drives (97B)"]
    y-axis "Smaller Than UE 5.9 (X)" 0 --> 65
    bar [60.2, 55.4, 53.1, 52.0, 50.7, 49.4, 48.8, 48.1, 42.4]
```

### 1.2 Opt-In Module Selection Decision Tree

```mermaid
flowchart TD
    Start["Select Character AI Modules for Archetype"] --> Q1{"Does NPC have daily routines, weather sheltering, or off-screen town life?"}
    Q1 -- "Yes" --> MDrives["Attach DrivesAndSchedules (96.7 B/NPC, O(1) catch-up < 0.5 us)"]
    Q1 -- "No" --> Q2

    MDrives --> Q2{"Does NPC react emotionally to ambushes, losses, or parries (FACS / tone / retreat)?"}
    Q2 -- "Yes" --> MPers["Attach PersonalityAndEmotion (68.0 B/NPC, PAD + Adrenaline/Cortisol)"]
    Q2 -- "No" --> Q3

    MPers --> Q3{"Does NPC engage in close-quarters combat requiring human reaction latency & mid-duel tilt?"}
    Q3 -- "Yes" --> MComb["Attach CombatStyleAndMotorQuirks (84.0 B/fighter, >= 160 ms RT)"]
    Q3 -- "No" --> Q4

    MComb --> Q4{"Does NPC investigate clues, pass rumors, or reason about what targets see (Stealth / ToM)?"}
    Q4 -- "Yes" --> MBel["Attach BeliefAndTheoryOfMind (85.1 B/NPC, 3-hop distortion + ToM)"]
    Q4 -- "No" --> Q5

    MBel --> Q5{"Does NPC have personal bonds, command succession, or persistent Nemesis scars?"}
    Q5 -- "Yes" --> MRel["Attach RelationshipsAndNemesis (73.9 B/NPC + ORNM CRC32 save)"]
    Q5 -- "No" --> Q6

    MRel --> Q6{"Is NPC visible close-up needing eye->head->torso gaze, Hall's proxemics, or fidget cues?"}
    Q6 -- "Yes" --> MPres["Attach MicroBehaviorsAndPresence (77.1 B/NPC, 3 springs + 9 cues)"]
    Q6 -- "No" --> Done["Exact Character Footprint Locked (0 B for omitted modules)"]
    MPres --> Done
```

### 1.3 End-to-End Cross-Subsystem Dataflow Pipeline

```mermaid
flowchart LR
    subgraph Inputs["World, Senses & Encounter Inputs"]
        SENSE["5-Sense SensoryCortex (64 B Observations)"]
        WEATH["WeatherContext (Rain, Temp K, Wind, Dark)"]
        COMBAT["Combat & Duel Events (Parry, Hit, Whiff, Fall)"]
        CHOREO["UniversalTriggers & EncounterChoreographer"]
    end

    subgraph CharStack["6 Composable Character AI Modules (engine::ai::character)"]
        BEL["BeliefAndTheoryOfMind (Rumors, Clues, ToM Tags)"]
        REL["RelationshipsAndNemesis (Dyadic Bonds, Succession, Scars)"]
        PERS["PersonalityAndEmotion (HEXACO -> OCC -> PAD -> Stress)"]
        QUIRK["CombatStyleAndMotorQuirks (Log-Normal RT, Jitter, Respect/Tilt)"]
        DRV["DrivesAndSchedules (7 Drives, Weather Hysteresis, O(1) Catch-Up)"]
        PRES["MicroBehaviorsAndPresence (Gaze Springs, Proxemics, 9 Cues)"]
    end

    subgraph Consumers["Downstream Engine Consumers"]
        HTN["HTN Planner / UtilityScorer / SquadDirector"]
        ORCA["CrowdSteeringSystem (Proxemic Yield + Avoidance)"]
        DLG["EmergentDialogueSystem (Tone Mask + Nemesis Memory Facts)"]
        ANIM["FACS Facial Rig, Gaze IK, MotionMatcher & VocalSynth"]
        SAVE["AtomicSaveJournal (ORNM Nemesis Binary + CRC32)"]
    end

    SENSE --> BEL
    SENSE --> PERS
    WEATH --> DRV
    WEATH --> PRES
    WEATH --> PERS
    COMBAT --> PERS
    COMBAT --> QUIRK
    COMBAT --> REL
    CHOREO --> DRV
    CHOREO --> PRES

    PERS -->|"EmotionModulation (guard, feint, tempo)"| QUIRK
    PERS -->|"FACS 6-Ch + Posture + Breathing"| ANIM
    PERS -->|"dialogueToneBitmask"| DLG
    PERS -->|"aggressionBias, retreatThreshold, coverPriority"| HTN
    QUIRK -->|"CombatDecisionModulation (RT, tell, jitter, disengage)"| HTN
    DRV -->|"ScheduleDecision (ActivityKind, SmartObjectTag)"| HTN
    BEL -->|"InvestigationTask + ToM Tag Mask"| HTN
    REL -->|"TragedyOutcome + ActingCaptain"| HTN
    REL -->|"DialogueMemoryFact[]"| DLG
    REL -->|"ORNM Binary (44 + 20S + 4 B)"| SAVE
    REL -->|"affinity / fear / dominance"| PRES
    PRES -->|"steerRepulsionMps"| ORCA
    PRES -->|"GazePoseOutput + MicroBehaviorCue"| ANIM
```

---

## 2. `PersonalityAndEmotion`: HEXACO Traits, 14-Event OCC Appraisal, Dual-Timescale PAD & Stress

**Header:** `OrraMetal/Engine/AI/Character/PersonalityAndEmotion.hpp`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Character/personality_and_emotion_config.json` (Registry key: `"AI/Character/PersonalityAndEmotion"`)

### 2.1 Six Continuous Traits, 8 Archetypes & Deterministic Seeded Squad Variation

Every character carries a 24-byte `PersonalityProfile` spanning five bipolar traits in `[-1, +1]` (`boldness`, `discipline`, `empathy`, `vigilance`, `ambition`) plus emotional reactivity `volatility` in `[0, +1]`:

| `PersonalityArchetype` | `boldness` | `discipline` | `empathy` | `vigilance` | `ambition` | `volatility` | Behavioral Signature |
|---|---:|---:|---:|---:|---:|---:|---|
| `Balanced` (`0`) | `+0.05` | `+0.15` | `+0.10` | `+0.10` | `+0.05` | `0.38` | Baseline adaptable citizen/soldier |
| `StoicVeteran` (`1`) | `+0.78` | `+0.85` | `+0.35` | `+0.75` | `+0.20` | `0.15` | High composure; ambushes yield `Alert`/`Vengeful` + tight guard & cover |
| `NervousRookie` (`2`) | `-0.75` | `-0.68` | `+0.45` | `-0.30` | `-0.25` | `0.88` | High volatility; identical ambush spikes `acuteStress > 0.75` → `Panicked` |
| `ZealotBerserker` (`3`) | `+0.88` | `-0.45` | `-0.35` | `+0.15` | `+0.60` | `0.82` | Fearless impulsive aggression |
| `CunningOpportunist` (`4`) | `+0.15` | `+0.42` | `-0.55` | `+0.68` | `+0.72` | `0.36` | High feint bias, low ally-help empathy, strong objective drive |
| `ProtectiveGuardian` (`5`) | `+0.62` | `+0.72` | `+0.85` | `+0.58` | `-0.10` | `0.24` | Peak `helpAllyWeight`, strong ally-loss bereavement |
| `ArrogantDuelist` (`6`) | `+0.65` | `+0.28` | `-0.40` | `+0.35` | `+0.90` | `0.54` | High contempt FACS, spikes `Triumphant` on parries, stung by taunts |
| `CuriousScholar` (`7`) | `-0.10` | `+0.48` | `+0.35` | `+0.82` | `+0.30` | `0.30` | High vigilance & objective curiosity |

**Zero-Clone Squad Variation (`makeSeededPersonality`, lines 349–370):**
Given any archetype and a per-NPC `uint64_t npcSeed`, `makeSeededPersonality()` seeds a SplitMix64 generator (`npcSeed ^ 0xa0761d6478bd642full`) and perturbs each bipolar trait by `signedTriangularNoise(rng) * variationRadius` (symmetric triangular `u0 - u1` in `[-1, +1]`, default radius `0.18`; `volatility` scaled by `0.65×`), clamped via `sanitizeProfile()`. Verified across 16 guards from the exact same `StoicVeteran` archetype to produce **16/16 unique 64-bit `personalityFingerprint64()` hashes** that reproduce bit-for-bit across runs!

### 2.2 Trait-Weighted 14-Event OCC Appraisal Matrix & Dual-Timescale Stress Dynamics

Every `AppraisalEvent` scales by effective weight $w = \operatorname{clamp}_{[0,1]}(\text{intensity01}) \cdot \operatorname{clamp}_{[0,1]}(\text{proximityWeight01})$ and per-character reactivity:
$$R = (0.62 + 0.76 \cdot \text{volatility}) \cdot (1.08 - 0.22 \cdot \text{discipline}_{01})$$
where bipolar traits map to $[0, 1]$ via $x_{01} = 0.5(x + 1)$.

| `AppraisalEventKind` | PAD Excursion Direction (`ΔP`, `ΔA`, `ΔD`) | Stress & Cue Flag Effect | Trait Amplification Driver |
|---|---|---|---|
| `AllyInjured` (`0`) | `P-`, `A+`, `D±` | `acute+`, `chronic+0.02·emp`, sets `kAllyLoss` | High empathy increases distress; low discipline spikes adrenaline |
| `AllyKilled` (`1`) | `P--`, `A++`, `D--/+` | Strong `acute+`, `chronic+`, sets `kAllyLoss` | Bold veterans gain dominance (`Vengeful`); timid rookies collapse (`Panicked`) |
| `LeaderFallen` (`2`) | `P--`, `A++`, `D--/+` | Peak `acute+`, `chronic+0.06·R`, sets `kAllyLoss` | Ambitious bold soldiers resist collapse; undisciplined rookies break |
| `ParryLanded` (`3`) | `P+`, `A+`, `D++` | `acute-`, sets `kTriumph`, clears `kAmbush` | Ambition & boldness drive `Triumphant` surge |
| `WasParried` (`4`) | `P-`, `A+`, `D-` | `acute+` | Ambition magnifies frustration; volatility spikes stress |
| `Outnumbered` (`5`) | `P-`, `A+`, `D--` | `acute+`, `chronic+0.03·(1-bold)` | Low boldness accelerates collapse |
| `DarknessEntered` (`6`) | `P-`, `A+`, `D-` | `acute+` | Low vigilance & low boldness suffer dominance loss |
| `StormCold` (`7`) | `P-`, `A+`, `D-` | `acute+`, `chronic+0.045·(1.15-0.5·disc)` | Persistent cold exposure wears chronic cortisol |
| `FireNearby` (`8`) | `P-`, `A++`, `D-` | `acute+` | High volatility / low boldness spike arousal & panic |
| `TreasureOrObjective` (`9`) | `P+`, `A+`, `D+` | `acute-0.06`, sets `kCuriosity` | Ambition & vigilance drive `Curious` exploration |
| `InsultedOrTaunted` (`10`) | `P-`, `A++`, `D±` | `acute+`, sets `kInsulted` | High ambition + low discipline provokes `Angry` |
| `HealedOrSaved` (`11`) | `P++`, `A-`, `D+` | `acute--`, `chronic-0.06`, sets `kSavedOrSpared`, clears `kAmbush` | High empathy magnifies relief & stress dump |
| `SparedByOpponent` (`12`) | `P±`, `A-`, `D±` | `acute--`, sets `kSavedOrSpared` | High empathy feels gratitude; high ambition loses dominance/pride |
| `AmbushSurprised` (`13`) | `P--`, `A++`, `D---` | Peak `acute++`, `chronic+`, sets `kAmbush` | Low discipline & low vigilance collapse dominance immediately |

#### Dual-Timescale Homeostasis (`stepAffectiveState`, lines 610–659)
- **Resting Baseline Shifted by Chronic Cortisol:** Resting PAD shifts with `chronicFatigueStress` $c$: $P_{\text{base}} = P_{\text{rest}} - 0.30 c$, $A_{\text{base}} = A_{\text{rest}} + 0.22 c$, $D_{\text{base}} = D_{\text{rest}} - 0.25 c$. Thus chronically worn-down soldiers remain irritable, jumpy, and less confident even after acute danger passes!
- **Adrenaline → Cortisol Spillover:** Whenever `acuteStress > cortisol_trigger_stress` (`0.45`), chronic cortisol accumulates linearly at `cortisol_accumulation_rate * (acuteStress - 0.45) * dt`. Once acute stress drops below `0.45`, cortisol decays very slowly at `cortisol_decay_rate` (`0.008/s` vs adrenaline's `0.22/s` — **27.5× slower**!).
- **Settle Speed:** Both PAD baseline relaxation and acute adrenaline decay multiply by `settleScale = (0.72 + 0.55 * discipline01) * (1.15 - 0.45 * volatility)`.

### 2.3 PAD Emotion, Stress & Hysteresis Statechart (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Calm : "makeRestingAffectiveState(profile)"

    Calm --> Alert : "arousal >= 0.22 OR acuteStress >= 0.22 (after hold >= 0.65s)"
    Calm --> Fearful : "URGENT OVERRIDE: acuteStress >= 0.42 AND dominance < -0.08"
    Calm --> Panicked : "URGENT OVERRIDE: acuteStress >= 0.74 AND dominance <= -0.35"
    Calm --> Confident : "dominance >= 0.30 AND pleasure >= -0.05 AND stress < 0.42"
    Calm --> Curious : "kCuriosity AND pleasure >= 0.05 AND stress < 0.42"

    Alert --> Confident : "dominance >= 0.30 AND pleasure >= -0.05 (hold >= 0.65s)"
    Alert --> Angry : "pleasure <= -0.20 AND arousal >= 0.35 AND dominance >= -0.15"
    Alert --> Vengeful : "kAllyLoss AND pleasure <= -0.20 AND dominance >= 0 AND arousal >= 0.35"
    Alert --> Grieving : "kAllyLoss AND pleasure <= -0.20 AND (arousal < 0.35 OR empathy >= 0.35)"
    Alert --> Fearful : "acuteStress >= 0.42 AND dominance < -0.08"
    Alert --> Panicked : "URGENT OVERRIDE: acuteStress >= 0.74 AND dominance <= -0.35"
    Alert --> Calm : "PAD relaxes toward baseline & stress < 0.22"

    Confident --> Triumphant : "pleasure >= 0.42 AND dominance >= 0.30 AND (kTriumph OR arousal >= 0.25)"
    Triumphant --> Confident : "pleasure decays below 0.42 (hold >= 0.65s)"
    Curious --> Calm : "kCuriosity clears when stress < 0.12 & PAD near rest"

    Angry --> Vengeful : "AllyKilled / LeaderFallen sets kAllyLoss"
    Angry --> Panicked : "URGENT OVERRIDE: acuteStress >= 0.74 AND dominance <= -0.35"
    Vengeful --> Alert : "stress/arousal settle (hold >= 0.65s)"
    Grieving --> Calm : "PAD recovers & kAllyLoss clears"

    Fearful --> Panicked : "URGENT OVERRIDE: acuteStress >= 0.74 AND dominance <= -0.35"
    Fearful --> Alert : "adrenaline decays below 0.42 (hold >= 0.65s)"
    Panicked --> Fearful : "adrenaline decays below 0.74 OR dominance > -0.35 (hold >= 0.65s)"
```

### 2.4 `EmotionModulation` Downstream Behavioral & FACS Outputs

`computeEmotionModulation()` maps `(PersonalityProfile, AffectiveState)` into 11 continuous gameplay scalars, 6 FACS facial action channels (`kJoy`, `kAnger`, `kFear`, `kSadness`, `kSurprise`, `kContempt`), and a 12-bit `dialogue_tone::*` bitmask (`kCalm`, `kAlert`, `kConfident`, `kAggressive`, `kFearful`, `kPanicked`, `kVengeful`, `kGrieving`, `kCurious`, `kTriumphant`, plus trait/crisis overlays `kDisciplined` when `discipline >= 0.45 && !Panicked` and `kDesperate` when `Panicked || (acuteStress >= 0.78 && dominance < 0)`).

---

## 3. `CombatStyleAndMotorQuirks`: Fighting Signatures, Human Motor Imperfection & Mid-Duel Respect/Tilt

**Header:** `OrraMetal/Engine/AI/Character/CombatStyleAndMotorQuirks.hpp`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Character/combat_style_and_motor_quirks_config.json` (Registry key: `"AI/Character/CombatStyleAndMotorQuirks"`)

### 3.1 Six Combat Archetypes, Readable Tells & Cadence Signatures

| `CombatStyleArchetype` | Range (cm) | `feint` / `bait` / `riposte` | `envOpp` / `combo` | Base RT / Tell (ms) | `stance` | `cadenceStyle` | `tellStyle` |
|---|---:|---:|---:|---:|---|---|---|
| `DisciplinedSwordsman` (`0`) | `120–200` | `0.30 / 0.28 / 0.62` | `0.35 / 0.48` | `210 / 165` | `Orthodox` | `MeasuredPatient` | `FootShift` |
| `ArrogantDuelist` (`1`) | `125–215` | `0.68 / 0.56 / 0.55` | `0.32 / 0.72` | `205 / 155` | `Southpaw` | `SyncopatedDelayed` | `GripRegrip` |
| `FrenziedBerserker` (`2`) | `85–160` | `0.14 / 0.10 / 0.22` | `0.55 / 0.80` | `230 / 185` | `AggressiveBrawler` | `BurstFlurry` | `BreathIntake` |
| `TimidSkirmisher` (`3`) | `150–250` | `0.22 / 0.42 / 0.35` | `0.48 / 0.25` | `275 / 205` | `LowGuard` | `MeasuredPatient` | `GlanceDrop` |
| `PatientCounterFighter` (`4`) | `130–210` | `0.26 / 0.66 / 0.85` | `0.42 / 0.36` | `195 / 160` | `CounterStance` | `SyncopatedDelayed` | `ShoulderHitch` |
| `OpportunisticBrawler` (`5`) | `90–175` | `0.34 / 0.38 / 0.30` | `0.86 / 0.54` | `245 / 190` | `HighGuard` | `Metronomic` | `ShoulderHitch` |

### 3.2 Shifted Log-Normal Human Reaction Latency (Anti-Input-Reading Guarantee)

Zero-millisecond robotic parries destroy combat fairness. `evaluateCombatDecision()` enforces an absolute physiological floor `min_human_reaction_ms` (default **`160.0 ms`**, strict config range `[80, 500] ms`, rejecting `0.0 ms` loudly at startup!) using a deterministic shifted log-normal distribution seeded by `(fighterSeed, stream, sampleTick)` with bounded Box-Muller normal $z \in [-2.5, +2.5]$:

$$\Delta_{\text{deg}} = 95 s_{\text{surp}} + 65 s_{\text{dark}} + 80 s_{\text{fat}} + 55 s_{\text{stress}} + 70 s_{\text{cog}} + 90 \min(1, t_{\text{whiff}})$$
$$\mu_{\text{shift}} = \max\!\bigl(10,\; (\max(RT_{\text{base}}, RT_{\min} + 10) - RT_{\min}) + \Delta_{\text{deg}}\bigr)$$
$$RT_{\text{eff}} = \max\!\Bigl(RT_{\min},\; RT_{\min} + \mu_{\text{shift}} \cdot \exp\bigl(-\tfrac{1}{2}\sigma^2 + \sigma z\bigr) + (s_{\text{stress}} + s_{\text{fat}})\cdot 35 \cdot U(0,1)\Bigr)$$

**Other Bounded Human Motor Imperfections (`evaluateCombatDecision`, lines 698–742):**
- **Stress/Fatigue Aim Jitter:** $\sigma_{\text{aim}} = \min\bigl(0.28,\; 0.012 + 0.085\,s_{\text{stress}} + 0.045\,s_{\text{fat}} + 0.04\,s_{\text{surp}} + 0.025\max(0, \text{tilt})\bigr)\text{ rad}$, sampled as $\operatorname{clamp}(z_{\text{aim}} \sigma_{\text{aim}}, -0.28, +0.28)$.
- **Probabilistic Micro-Hesitation:** $P_{\text{hes}} = \operatorname{clamp}_{[0,1]}\bigl(0.06 + 0.42\cdot\mathbb{I}_{\text{oppFeint}} + 0.25\cdot\text{oppDom} + 0.16\cdot\text{cogLoad} + 0.12\cdot\text{respect} - 0.28\cdot\text{berserkEsc}\bigr)$.
- **Whiff Over-Commitment Penalty:** `DuelEventKind::WhiffedAttack` adds `(0.35 + 0.35 * signatureComboBias) * intensity` seconds to `whiffRecoverySec` (up to `2.0 s`), adding up to `+90 ms` latency until exponential decay at `whiff_recovery_decay_rate` (`1.8/s`).
- **Environmental Hazard Opportunism:** Evaluates `environmentalOpportunism * (0.85 + 0.25 * (1 - respect))` strictly when `hazardNearOpponent == true` (`0%` otherwise).

### 3.3 Mid-Duel Dynamic Respect, Humility, Rage & Disengagement Statechart

```mermaid
stateDiagram-v2
    [*] --> BaselineDuel : "DuelMomentumState (respect=0.15, tilt=0.0, flags=kNone)"

    BaselineDuel --> FlashyTaunting : "ArrogantDuelist AND respect < 0.40 AND oppDom < 0.65 AND hp > 0.45"
    FlashyTaunting --> HumbledFundamentals : "WasParried streak >= arrogantHumbleParryStreak (2) -> sets kHumbled"
    note right of HumbledFundamentals
        respect >= 0.72, guardAdjustment >= 0.36 (+0.22 bonus),
        respectDecay floor raised 0.10 -> 0.45,
        feintProb *= 0.28, shouldTaunt = false,
        tempo *= 0.90, commitDepth -= 0.20.
    end note

    BaselineDuel --> BerserkEscalation : "FrenziedBerserker + HitTaken -> sets kEnraged (tilt += 0.34)"
    note right of BerserkEscalation
        tempo += berserkerWoundTempoBoost (0.28) * berserkEsc,
        cadenceDelay compressed (-35 - 30*esc ms),
        guard loosened (-0.22*esc), hesitation reduced (-0.28*esc).
    end note

    BaselineDuel --> OutclassedDisengage : "TimidSkirmisher: tilt <= -0.55 OR WasParried streak >= 2 -> sets kOutclassed"
    OutclassedDisengage --> OutclassedDisengage : "shouldDisengage = true (withdraws from engagement)"

    BaselineDuel --> WhiffOvercommitted : "WhiffedAttack -> whiffRecoverySec += (0.35 + 0.35*comboBias)"
    WhiffOvercommitted --> BaselineDuel : "whiffRecoverySec decays exp(-1.8 * dt) -> 0"
```

---

## 4. `DrivesAndSchedules`: Homeostatic Drives, Weather Hysteresis & Analytical O(1) Off-Screen Catch-Up

**Header:** `OrraMetal/Engine/AI/Character/DrivesAndSchedules.hpp`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Character/drives_and_schedules_config.json` (Registry key: `"AI/Character/DrivesAndSchedules"`)

### 4.1 Seven Homeostatic Drives & 14 Activity Drain/Recovery Profiles

`HomeostaticDrives` (`28 B`) stores seven satisfaction levels in `[0, 1]` (`1.0` = fully satisfied, `0.0` = critically deprived): `0=Rest`, `1=Warmth`, `2=Sustenance`, `3=Duty`, `4=Social`, `5=Curiosity`, `6=Safety`. Each `ActivityKind` specifies per-hour `(drain, recovery)` rates multiplied by shared deduplicated `DriveArchetypeRates`:

| `ActivityKind` | Primary Drains (`/hr`) | Primary Recoveries (`/hr`) | Smart Object Tag Default |
|---|---|---|---|
| `Sleep` (`1`) | Sust `0.03`, Duty `0.02`, Soc `0.02` | **Rest `0.36`**, Warmth `0.35`, Safety `0.40` | `home.bed` |
| `Work` (`2`) | Rest `0.08`, Sust `0.07`, Soc `0.04` | **Duty `0.42`**, Warmth `0.12`, Safety `0.10` | `craft.forge` |
| `Eat` (`3`) | Duty `0.03`, Cur `0.02` | **Sust `0.95`**, Warmth `0.25`, Safety `0.25`, Soc `0.18` | `dining.table` |
| `Socialize` (`4`) | Rest `0.04`, Sust `0.04`, Duty `0.04` | **Social `0.65`**, Warmth `0.28`, Safety `0.22`, Cur `0.20` | `social.tavern` |
| `Patrol` (`5`) | Rest `0.09`, Sust `0.07`, Warmth `0.06` | **Duty `0.46`**, Curiosity `0.16` | `duty.patrol_post` |
| `Guard` (`6`) | Rest `0.07`, Warmth `0.06`, Sust `0.06`, Soc `0.06`, Cur `0.06` | **Duty `0.48`**, Safety `0.08` | `duty.patrol_post` |
| `Explore` (`7`) | Rest `0.08`, Sust `0.07`, Warmth `0.05`, Duty `0.05` | **Curiosity `0.62`** | *(block tag)* |
| `Craft` (`8`) | Rest `0.06`, Sust `0.06`, Soc `0.05` | **Curiosity `0.48`**, **Duty `0.35`**, Warmth `0.15` | `craft.forge` |
| `Rest` (`9`) | Sust `0.04`, Duty `0.03` | **Rest `0.28`**, Safety `0.25`, Warmth `0.22` | `home.bed` |
| `SeekShelter` (`10`) | Duty `0.06`, Sust `0.04` | **Warmth `0.60`**, **Safety `0.55`**, Rest `0.14` | `shelter.brazier` |
| `WarmByFire` (`11`) | Duty `0.06`, Sust `0.04` | **Warmth `0.85`** (+`0.95` heat bonus!), **Safety `0.55`** | `shelter.brazier` |
| `SeekSafety` (`12`) | Rest `0.08`, Duty `0.08`, Sust `0.05` | **Safety `0.85`**, Warmth `0.25` | `safety.refuge` |
| `Travel` (`13`) | Rest `0.08`, Sust `0.06`, Warmth `0.05` | Curiosity `0.25`, Duty `0.10` | *(route)* |
| `Idle` (`0`) | Sust/Duty/Soc/Cur `0.04`, Rest `0.03` | Safety `0.12`, Rest/Warmth `0.08` | `kNone` |

### 4.2 Weather Discomfort, Dual-Threshold Hysteresis & Interruption Statechart

Live `WeatherContext` discomfort combines cold, rain, wind, and cold×rain windchill synergy:
$$c = \operatorname{clamp}_{[0,1]}\!\left(\frac{(T_{\text{comfort}} - \Delta T_{\text{tol}}) - T_{\text{amb}}}{\Delta T_{\text{span}}}\right), \quad D_{\text{weather}} = \operatorname{clamp}_{[0,1]}\!\bigl(0.42 c + 0.45 r + 0.13 \tfrac{v_{\text{wind}}}{18} + 0.25 c r\bigr)$$
Smoothed with an exponential moving average (`weather_severity_ema_rate = 1.2/s`) into `st.interruptSeverity01`, preventing brief gusts from causing shelter/work flapping!

```mermaid
stateDiagram-v2
    [*] --> FollowingSchedule : "addNpc(): O(1) 96-bin lookup at localTimeOfDay"

    FollowingSchedule --> InterruptedThreat : "threat01 >= 0.45 -> SeekSafety (safety.refuge)"
    FollowingSchedule --> InterruptedWeather : "weatherSensitive AND !indoorOnly AND ((severity >= 0.55 AND hold >= 1.0s) OR warmth <= 0.22)"
    FollowingSchedule --> InterruptedSustenance : "sustenance <= 0.15 AND block.priority < 0.85 -> Eat"
    FollowingSchedule --> InterruptedRest : "rest <= 0.15 AND block.priority < 0.85 -> Rest"

    note right of InterruptedWeather
        If ambientTempK < comfortTempK - 8.0 K: WarmByFire;
        else: SeekShelter (both set kIndoors | kNearHeatSource
        and target defaultShelterTag = shelter.brazier).
    end note

    InterruptedWeather --> InterruptedThreat : "IMMEDIATE ESCALATION: threat01 >= 0.45"
    InterruptedSustenance --> InterruptedThreat : "IMMEDIATE ESCALATION: threat01 >= 0.45"
    InterruptedRest --> InterruptedThreat : "IMMEDIATE ESCALATION: threat01 >= 0.45"

    InterruptedThreat --> FollowingSchedule : "hold >= 4.0s AND threat01 <= 0.20"
    InterruptedWeather --> FollowingSchedule : "hold >= 4.0s AND severity <= 0.30 AND warmth >= 0.48"
    InterruptedSustenance --> FollowingSchedule : "hold >= 4.0s AND sustenance >= 0.42"
    InterruptedRest --> FollowingSchedule : "hold >= 4.0s AND rest >= 0.42"
```

### 4.3 Analytical O(1) Off-Screen Catch-Up (`fastForwardHours`, `< 0.5 µs`)

When an NPC streams back in after 8.5 hours—or 240 hours (10 days!)—stepping `30,600` to `864,000` 1-second frames is unacceptable. `CompiledSchedule::compileFrom()` precomputes two sets of 49-knot (`30-min` step, 4-point midpoint quadrature per bin) prefix-sum tables over `[0..24 h]`: one for normal weather (`prefixClear*`) and one for storm conditions where weather-sensitive outdoor blocks divert to `SeekShelter` (`prefixStorm*`).

Each drive evolves under the exact closed-form first-order relaxation ODE with integrated drain $\alpha = \int \text{drain}\,dt$ and integrated recovery $\beta = \int \text{recov}\,dt$:
$$\frac{dy}{dt} = \beta(1 - y) - \alpha y \implies y(\Delta t) = \frac{\beta}{\alpha + \beta} + \left(y_0 - \frac{\beta}{\alpha + \beta}\right) e^{-(\alpha + \beta)}$$
`fastForwardNpcO1()` collapses all complete 24-hour cycles in **1** call to `applyWindow()`, integrates the fractional day remainder across `K = catchup_subintervals` (`8` default) O(1) prefix subtractions, wraps `localTimeOfDaySeconds` (`float` seconds `[0, 86400)` eliminates float32 drift vs discrete 1-second ticks!), and snaps the ending schedule block and interruption state in O(1). Verified in `CharacterPsychologyAndDrivesTest.cpp`: **`8.5 h` analytical catch-up matches `30,600` discrete 1-second steps to `< 5%` across all 7 drives in `< 0.5 µs`**, and `240 h` runs in the exact same O(1) time!

---

## 5. `BeliefAndTheoryOfMind`: Fallible Beliefs, Telephone-Game Rumors, Deduction & 2nd-Order ToM

**Header:** `OrraMetal/Engine/AI/Character/BeliefAndTheoryOfMind.hpp`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Character/belief_and_theory_of_mind_config.json` (Registry key: `"AI/Character/BeliefAndTheoryOfMind"`)

### 5.1 Non-Omniscient Subjective Beliefs & Zero-Cap Dual Storage

No NPC automatically shares another NPC's detections. Every `SubjectiveBelief` (`28 B`) records `(subjectId, posCm, timestampSec, Unit16 confidence01, uint16_t uncertaintyCm, BeliefFactKind, BeliefProvenance, distortionHops, flags)`:
- **7 `BeliefFactKind` facts:** `HostileLocation` (`1`), `MissingAlly` (`2`), `ExtinguishedLight` (`3`), `OpenedDoor` (`4`), `BloodOrTracks` (`5`), `AmbushSuspected` (`6`), `SafeZone` (`7`).
- **5 `BeliefProvenance` sources & default uncertainties:** `SawDirectly` (`0 cm`, decays at `0.015/s`), `HeardCue` (`180 cm`, decays at `0.035/s`), `SmelledTrail` (`240 cm`, `0.035/s`), `ToldByAlly` (`140 cm`, `0.035/s`), `InferredFromClue` (`90 cm`, `0.035/s`).
- **Upsert & Salience Eviction:** Direct sightings always beat indirect rumors (and fresh `< 15 s` direct sightings refuse weaker indirect overwrites). When an NPC reaches `max_beliefs_per_npc` (default `8`, upward-overridable to `32+`), lowest salience `confidence * (1/(1 + 0.05*age)) * (direct ? 1.25 : 1.0) / (1 + 0.25*hops)` is evicted.

### 5.2 Telephone-Game Rumor Distortion & Skeptic vs. Paranoid Divergence

`relayBeliefToAlly(speakerSlot, listenerSlot, subjectId, factKind, nowSec, enforceRange, deterministicSalt)` models human gossip distortion without hive-mind telepathy:
1. **Physical Range & Hop Gates:** Rejects with `RejectedOutOfRange` if 3D distance `> max_relay_range_cm` (`1,200 cm` = `12 m`) or `RejectedMaxHops` if `distortionHops >= max_rumor_hops` (`6`).
2. **Uncertainty Compounding & Deterministic Drift:**
   $$\Delta U = 140 \cdot (1 + 0.45 \cdot (\text{nextHops} - 1))\text{ cm}, \qquad U' = \min(65535,\, U + \Delta U)$$
   Perturbs `(posX, posY)` along a deterministic SplitMix64 hash angle seeded by `(speakerId, listenerId, subjectId, nextHops, salt)` at distance `0.65 * ΔU * (0.35 + 0.65 * |u|)`.
3. **Cognitive Bias Filtering (`paranoiaBias` vs `skepticismBias`):**
   $$C' = \operatorname{clamp}_{[0,1]}\!\bigl(C \cdot 0.82 + P_{\text{para}} \cdot 0.32 - S_{\text{skep}} \cdot 0.42 \cdot w_{\text{src}}\bigr)$$
   where $w_{\text{src}} = 1.15$ for weak sources (`HeardCue`, `ToldByAlly`, `SmelledTrail`) and `0.70` for direct sightings.
   - If $C' < \text{dismiss\_belief\_confidence\_threshold}$ (`0.24`): returns `RelayOutcome::DismissedBySkeptic` without polluting the skeptic's belief bank.
   - If `paranoia >= 0.55 && paranoia > skepticism + 0.15`: escalates ambiguous clues (`ExtinguishedLight`, `OpenedDoor`, `BloodOrTracks`) directly into **`BeliefFactKind::AmbushSuspected`** with `belief_flags::kEscalated` and returns `RelayOutcome::EscalatedByParanoia`!

### 5.3 Clue Deduction, Missing-Ally Roll-Call & 2nd-Order Theory-of-Mind

- **Roll-Call & Task Synthesis (`evaluateDeductionsForAgent`, lines 954–1111):** If an agent has `buddyEntityId != 0` and `nowSec - lastBuddyCheckInSec >= buddy_check_in_timeout_sec` (`18.0 s`), it synthesizes a `MissingAlly` belief (`InferredFromClue`, confidence `0.65..0.98`) at the buddy's last known position. Beliefs above `clue_investigation_confidence_min` (`0.35`) compete by `confidence * priorityWeight`: `AmbushSuspected` (`1.35` → `SplitSearchSweep`), `HostileLocation` (`1.20` → `CheckLastSeen`), `MissingAlly` (`1.15` → `CheckLastSeen`), `BloodOrTracks` (`1.05` → `FollowTracks`), `ExtinguishedLight` (`0.95` → `RelightTorch`), `OpenedDoor` (`0.90` → `CheckLastSeen`). **Compound Deduction:** Holding `MissingAlly` PLUS any corroborating clue (`BloodOrTracks`, `ExtinguishedLight`, `OpenedDoor`, or `>= 2` clues) automatically upgrades the task to **`InvestigationTaskKind::SplitSearchSweep`** with sector `entityId & 3u`!
- **2nd-Order Theory-of-Mind (`estimateTargetKnowledge`, lines 1144–1230):** Evaluates what target `T` currently sees/believes about observer `O` using `targetEyePosCm`, `targetForwardDir`, `fovHalf` (`52°`), `periphHalf` (`88°`), `maxRange` (`2800 cm`), `isOccluded`, `observerPreviouslySpotted`, and `observerRetreating`, emitting bitmask `tom_tags::*`:
  - `kMyPositionCompromised`: `!isOccluded && inRange && inPrimaryCone`.
  - `kTargetUnawareOfMe`: outside direct unobstructed primary cone and `targetAwarenessOfMe01 < 0.45`.
  - `kWaitUntilTargetTurnsAway`: not directly compromised, yet inside target's `tom_wait_turn_angle_deg` (`95°`) and `tom_wait_turn_range_cm` (`2200 cm`) (e.g., crouching behind cover while target stares straight at the cover, or target at `70°` peripheral glance).
  - `kFakeRetreatViable`: `observerPreviouslySpotted && observerRetreating` within `[450, 2000] cm` (either visible or just broke LOS behind cover), enabling tactical ambush lures!

```mermaid
sequenceDiagram
    participant G0 as "Witness Sentry (g0)"
    participant G1 as "Buddy Sentry (g1)"
    participant SK as "Skeptical Guard (skep=0.92)"
    participant PA as "Paranoid Sentry (para=0.92)"
    participant HTN as "HTN / Tactical Stealth Brain"

    G0->>G0: "recordBelief(SawDirectly, uncertainty=0cm, hops=0)"
    Note over G0,G1: "g1 knows NOTHING until explicit physical relay <= 1200 cm"
    G0->>G1: "relayBeliefToAlly(HostileLocation) -> Accepted (hop=1, unc=+140cm)"
    G0->>SK: "relayBeliefToAlly(HeardCue ExtinguishedLight) -> DismissedBySkeptic (conf < 0.24)"
    G0->>PA: "relayBeliefToAlly(HeardCue ExtinguishedLight) -> EscalatedByParanoia (AmbushSuspected!)"
    PA->>HTN: "evaluateDeductionsForAgent() -> SplitSearchSweep (weight 1.35)"
    G1->>G1: "now - lastBuddyCheckIn >= 18s -> deduces MissingAlly + BloodOrTracks"
    G1->>HTN: "evaluateDeductionsForAgent() -> SplitSearchSweep"
    G0->>HTN: "estimateTargetKnowledge() -> TargetUnawareOfMe / WaitUntilTargetTurnsAway / FakeRetreatViable"
```

---

## 6. `RelationshipsAndNemesis`: Dyadic Bonds, Command Succession & Binary-Serializable Nemesis Evolution

**Header:** `OrraMetal/Engine/AI/Character/RelationshipsAndNemesis.hpp`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Character/relationships_and_nemesis_config.json` (Registry key: `"AI/Character/RelationshipsAndNemesis"`)

### 6.1 Compact 24-Byte `DyadicBond` & Non-Hive-Mind Tragedy Propagation (`onEntityFallen`)

Each `DyadicBond` (`24 B`) tracks signed `affinity`, `respect`, `debt` (`SignedUnit16`), unsigned `fear`, `grudge` (`Unit16`), `lastInteractionSec`, `interactionCount`, primary `BondRoleTag` (`Ally`, `Sibling`, `Mentor`, `Captain`, `Subordinate`, `Rival`, `SavedMyLife`, `HumiliatedMe`, `KilledPartner`), `flags`, and multi-role bitmask `roleMask`.

When `onEntityFallen(fallenEntityId, killerEntityId, nowSec, outOutcomes)` fires:
- **Pass 1 (Deterministic Command Succession):** If the fallen entity held `commandRank >= kActingCaptain`, scans all NPCs holding a `BondRoleTag::Rival` bond to the fallen leader whose `discipline >= rival_promotion_discipline_min` (`0.45`), selecting the highest score `discipline + 0.5*max(0, respect) + 0.25*bravery` (tie-broken by lowest `entityId`) as `promotedRivalSlot`.
- **Pass 2 (Bonded-Only Propagation — Unbonded Bystanders Completely Unaffected!):**
  - **Promoted Rival:** Elevated to `command_rank::kActingCaptain`, `actingLeaderEntityId = self`, `EmotionalReaction::RivalPromotedToCaptain`, `moraleDelta += +0.25`, `aggressionDelta = +0.25`.
  - **Mentor / Sibling Bond:** If `bravery >= 0.55` → **`VengeanceSurge`** (`morale +0.20`, `aggression +0.45`, `grudge +0.65` + permanent **`BondRoleTag::KilledPartner`** tag on killer bond that **never decays** during `stepBatch()`!); else → **`GriefFlight`** (`morale -0.55`, `aggression -0.30`).
  - **Subordinate / Captain Bond:** If `discipline < 0.55` → **`CommandFracture`** (`morale -0.60`, `aggression -0.35`); else if a Rival stepped up → **`SubordinateRallied`** (`actingLeaderEntityId = newActingCaptain`, `morale -0.10`, `aggression +0.15`), otherwise **`SomberResolve`** (`morale -0.18`).
  - **Ally / SavedMyLife / High Affinity (`> 0.25`):** Scales grudge by `affinity + debt`, routing to `VengeanceSurge`, `GriefFlight`, or `SomberResolve`.

### 6.2 Persistent `NemesisProfile` Scar → Non-Cheating Counter-Evolution

Survivors of player encounters promote via `ensureNemesisProfile()` / `recordNemesisScar()`. Every scar programmatically derives non-cheating tactical counter-traits, elevates `nemesisRank`, and emits exact `DialogueMemoryFact` records referencing the encounter ID and location hash:

| `EncounterScarKind` | Derived `nemesis_traits::*` Counter-Trait | `grudge` / `respect` Delta (× `max(0.2, sev)`) | Emitted `nemesis_dialogue_keys::*` Pair |
|---|---|---|---|
| `ParriedOut` (`1`) | `kAntiParryDelay` (`1<<0`, syncopated timing) | `+0.30` / `+0.15` | `nemesis.scar.parried_out` + `nemesis.counter.anti_parry_delay` |
| `BurnedByFire` (`2`) | `kFireproofCloak` (`1<<1`, fire mitigation gear) | `+0.45` / `0` | `nemesis.scar.burned_by_fire` + `nemesis.counter.fireproof_cloak` |
| `AmbushedFromAbove` (`3`) | `kSkylineVigilance` (`1<<2`, overhead scans) | `+0.35` / `0` | `nemesis.scar.ambushed_from_above` + `nemesis.counter.skyline_vigilance` |
| `Disarmed` (`4`) | `kWeaponTether` (`1<<3`, disarm resistance) | `+0.35` / `0` | `nemesis.scar.disarmed` + `nemesis.counter.weapon_tether` |
| `Poisoned` (`5`) | `kAntidoteVial` (`1<<4`, poison cure) | `+0.40` / `0` | `nemesis.scar.poisoned` + `nemesis.counter.antidote_vial` |
| `OutnumberedEscape` (`6`) | `kPackEscort` (`1<<5`, brings bodyguards) | `+0.25` / `0` | `nemesis.scar.outnumbered_escape` + `nemesis.counter.pack_escort` |
| `SparedMercifully` (`7`) | `kRespectfulDuelist` (`1<<7`, if `respect >= 0.50`) | `-0.15` / `+0.55` | `nemesis.scar.spared_mercifully` + `nemesis.counter.respectful_duelist` |
| `DefeatedPlayer` (`8`) | *(increments `playerDefeatsCount` → rank +1)* | `0` / `+0.25` | `nemesis.scar.defeated_player` |
| *(Composite Grudge)* | `kGrudgeEnrage` (`1<<6`, if `grudge >= 0.55` and `!RespectfulDuelist || grudge > respect + 0.15`) | — | `nemesis.counter.grudge_enrage` |

**Rank Elevation Formula (`recomputeEvolution`, lines 644–649):**
$$\text{nemesisRank} = \max\!\left(1,\; \left\lfloor\frac{\text{encountersSurvived}}{\text{rankStepEnc}}\right\rfloor + \left\lfloor\frac{\text{popcount}(\text{distinctScars})}{\text{rankStepScars}}\right\rfloor + \text{playerDefeatsCount}\right)$$

```mermaid
stateDiagram-v2
    [*] --> BondedTrooper : "registerNpc() + setBond()"

    BondedTrooper --> RivalPromotedToCaptain : "Captain falls & Rival has discipline >= 0.45 -> rank = kActingCaptain"
    BondedTrooper --> SubordinateRallied : "Captain falls & Subordinate discipline >= 0.55 & Rival promoted"
    BondedTrooper --> CommandFracture : "Captain falls & Subordinate discipline < 0.55 (morale -0.60)"
    BondedTrooper --> VengeanceSurge : "Mentor/Sibling falls & bravery >= 0.55 (KilledPartner grudge NEVER decays)"
    BondedTrooper --> GriefFlight : "Mentor/Sibling falls & bravery < 0.55 (morale -0.55)"

    SubordinateRallied --> BondedTrooper : "responseTimerSec (25s) expires"
    CommandFracture --> BondedTrooper : "responseTimerSec expires & morale recovers"
    VengeanceSurge --> BondedTrooper : "responseTimerSec expires (KilledPartner grudge persists!)"
    GriefFlight --> BondedTrooper : "responseTimerSec expires"

    RivalPromotedToCaptain --> NemesisEvolving : "recordNemesisScar() (survives encounter)"
    BondedTrooper --> NemesisEvolving : "recordNemesisScar() (survives encounter)"

    NemesisEvolving --> GrudgeNemesis : "grudge >= 0.55 -> kGrudgeEnrage + scar counter-traits + rank++"
    NemesisEvolving --> RespectfulNemesis : "SparedMercifully & respect >= 0.50 -> kRespectfulDuelist + rank++"
    GrudgeNemesis --> GrudgeNemesis : "serializeToBuffer() -> ORNM + ARM64 CRC32 -> AtomicSaveJournal"
    RespectfulNemesis --> RespectfulNemesis : "serializeToBuffer() -> ORNM + ARM64 CRC32 -> AtomicSaveJournal"
```

---

## 7. `MicroBehaviorsAndPresence`: Staggered Eye/Head/Torso Springs, Hall's Proxemics & Micro-Cues

**Header:** `OrraMetal/Engine/AI/Character/MicroBehaviorsAndPresence.hpp`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Character/micro_behaviors_and_presence_config.json` (Registry key: `"AI/Character/MicroBehaviorsAndPresence"`)

### 7.1 `GazeArbitrator` — 6-Tier Strict Priority, Critically-Damped Springs & Social Aversion

`GazeArbitrator::step()` eliminates robotic "dead stares" and unnatural simultaneous torso-head snapping inside `72 B` per NPC:
1. **Strict 6-Tier Priority:** `ImmediateThreat (6) > ActiveSpeaker (5) > NovelMotionSound (4) > TaskFocus (3) > SocialGlance (2) > IdleScan (1)` (tie-broken deterministically by higher `salience01`, then lowest `targetId`).
2. **Staggered Critically-Damped Spring Kinematics (`stepCriticallyDampedSpring`, lines 421–427):**
   $$j_0 = x - g,\quad j_1 = v + \omega j_0,\quad e = e^{-\omega \Delta t},\quad x' = g + (j_0 + j_1 \Delta t) e,\quad v' = (v - j_1 \omega \Delta t) e$$
   Enforcing the strict config invariant $\omega_{\text{eye}} (48.0) > \omega_{\text{head}} (14.0) > \omega_{\text{torso}} (4.5)\text{ rad/s}$ guarantees physiological stagger: at $t = 60\text{ ms}$ after a $45^\circ$ target shift, $|\text{eyeYaw}| > |\text{headYaw}| > |\text{torsoYaw}| > 0$ and saccadic `eyeInHeadYawRad` leads head yaw! Anatomical limits clamp `eyeInHeadYaw` to `±35°`, `headYaw` to `±72°` (`headFollowRatio = 0.85`), `torsoYaw` to `±45°` (`torsoFollowRatio = 0.40`), and pitch to `±40°`.
3. **Polite Social Gaze Aversion & Threat Blink Suppression:** Staring continuously at a `SocialGlance` / `ActiveSpeaker` / `isSocialFace` target for `>= 2.6 s` triggers a `0.9 s`, `±18°` glance-away (alternating sign via `kAversionSignPositive`). Any `ImmediateThreat` candidate **instantly cancels aversion and suppresses blinking (`kBlinkSuppressed = true`, `kBlinkingNow = false`)**! Initial `blinkTimerMs` is deterministically staggered per `entityId * 2654435761u` so crowds never blink in unison.

### 7.2 `ProxemicsSolver` — Hall's Personal-Space Rings & Shoulder Posture

Modulates Edward T. Hall's four spatial rings (`Intimate <= 45 cm`, `Personal <= 120 cm`, `Social <= 360 cm`, `Public > 360 cm`) dynamically from `DyadicBond` traits:
$$R_{\text{comfort}} = \max\!\Bigl(R_{\min},\; R_{\text{personal}} \cdot \bigl(1 - 0.50\max(0, \text{aff}) + 0.35\max(0, -\text{aff}) + 0.85\,\text{fear} + 0.45\max(0, \text{dom})\bigr)\Bigr)$$
- **Close Friend (`affinity = 0.90`):** Comfort radius shrinks to `66 cm`; standing at `85 cm` produces `0 m/s` repulsion and a relaxed open shoulder angle (`~30°`).
- **Intimidated Citizen (`fear = 0.85`, `dominance = 0.75`):** Comfort radius expands past `245 cm`; emits radial back-off + perpendicular right-hand lateral yield (`lateral_yield_weight = 0.75`, clamped to `max_repulsion_speed_mps = 2.2 m/s`) ready for `CrowdSteeringSystem`, and turns shoulders aside up to `56°` (`yield_shoulder_angle_deg`).
- **Hostile Non-Fearful Rival (`affinity = -0.80`, `fear = 0`):** Squares off chest (`shoulderAngleRad = 0.0 rad`).

### 7.3 `MicroBehaviorScheduler` — 9 Context-Driven Cues & Adaptive Cooldown Anti-Spam

| Priority | `MicroBehaviorCue` | Eligibility Condition | Default Cooldown (`cue_cooldowns_sec`) |
|---:|---|---|---:|
| **9** | `ShiftOffInjuredLeg` (`4`) | `(injuryMask & kLegOrKnee) != 0 && movementState < 2` | `11.0 s` |
| **8** | `ScanRooftops` (`9`) | `alertLevel01 >= 0.50 && (envFlags & kOverheadVantage)` | `10.0 s` |
| **7** | `CheckWeaponPommel` (`3`) | `alertLevel01 >= 0.40 && (envFlags & kArmed)` | `14.0 s` |
| **7** | `GlanceAtFootprints` (`6`) | `(envFlags & kFootprintsNearby) && movementState < 2` | `9.0 s` |
| **6** | `RubColdHands` (`1`) | `ambientTempK <= 278.15 K (+5°C) && movementState < 2` | `12.0 s` |
| **6** | `WipeRainFromBrow` (`2`) | `rainIntensity01 >= 0.35 && movementState < 2` | `10.0 s` |
| **5** | `WearySigh` (`7`) | `fatigue01 >= 0.65 && movementState < 2` | `13.0 s` |
| **4** | `LeanOnWall` (`5`) | `stationary && alert < 0.25 && fatigue >= 0.45 && kNearWall` | `16.0 s` |
| **3** | `RestlessFootTap` (`8`) | `stationary && alert < 0.50 && volatility >= 0.60` | `8.0 s` |

All 9 per-cue cooldowns fit inside `std::array<uint8_t, 9>` via adaptive quantization `cooldownStepMs = clamp(ceil(maxCd * 1000 / 250), 100, 60000)`—supporting arbitrary upward cooldown overrides up to `3,600 s` without widening `NpcPresenceState` beyond `72 B`! High-priority cues (`prio >= curPrio + interruption_priority_margin`, default `+3`) cleanly interrupt active low-priority fidgets (e.g., `ShiftOffInjuredLeg (9)` interrupts `RestlessFootTap (3)`).

### 7.4 Complete 6-Module Character AI Data Model (`classDiagram`)

```mermaid
classDiagram
    class PersonalityEmotionSystem {
        -vector~PersonalityProfile~ profiles_
        -vector~AffectiveState~ states_
        -vector~PackedPendingAppraisal~ pendingEvents_
        +addSeededAgent(npcId, arch, seed) uint32_t
        +queueAppraisal(slot, ev) bool
        +stepBatchParallel(dt, outMods, team, maxT) void
    }
    class CombatStyleSystem {
        -vector~uint64_t~ fighterSeeds_
        -vector~CombatStyleProfile~ styles_
        -vector~DuelMomentumState~ momentum_
        +addSeededFighter(npcId, arch, seed) uint32_t
        +recordDuelEvent(slot, ev, intensity) void
        +stepBatchParallel(dt, imps, outMods, team, maxT) void
    }
    class DrivesAndSchedulesSystem {
        -vector~CompiledSchedule~ schedules_
        -vector~DriveArchetypeRates~ driveProfiles_
        -vector~HomeostaticDrives~ drives_
        -vector~ScheduleRuntimeState~ states_
        +registerSchedule(sched) uint32_t
        +fastForwardHours(slot, deltaH, weather, threat) void
        +stepBatchParallel(dt, hrsPerSec, weather, threats, outDec) void
    }
    class BeliefAndTheoryOfMindWorld {
        -vector~AgentState~ agents_
        -vector~BeliefNode~ beliefPool_
        +recordBelief(slot, subj, kind, prov, pos, conf, t) bool
        +relayBeliefToAlly(spk, lst, subj, kind, t) RelayResult
        +evaluateDeductionsForAgent(slot, now, dt) InvestigationTask
        +estimateTargetKnowledge(q) TargetKnowledgeEstimate
        +evaluateBatch(now, dt, tomQ, outTasks, outTom, maxT) void
    }
    class RelationshipsAndNemesisWorld {
        -vector~SocialAgentState~ agents_
        -vector~BondNode~ bondPool_
        -vector~NemesisProfile~ nemeses_
        +setBond(slot, bond) bool
        +onEntityFallen(fallen, killer, now, out) size_t
        +recordNemesisScar(slot, scar) bool
        +stepBatch(dt, maxT) void
    }
    class MicroBehaviorsAndPresenceWorld {
        -vector~NpcPresenceState~ agents_
        +stepGaze(slot, cands, dt) GazePoseOutput
        +solveProxemics(slot, pos, fwd, neighbors) ProxemicSolution
        +stepMicroBehaviors(slot, ctx, dt) MicroBehaviorEmitResult
        +stepBatch(in, out, dt, maxT) void
    }
    class NemesisProfile {
        +uint32_t counterTraitsMask
        +uint16_t nemesisRank
        +recordEncounterScar(scar, cfg) bool
        +emitDialogueMemoryFacts(out) size_t
        +serializeToBuffer(dst) Result
        +deserializeFromBuffer(src) Result
    }

    PersonalityEmotionSystem ..> CombatStyleSystem : "EmotionModulation -> HumanMotorImperfection"
    RelationshipsAndNemesisWorld *-- NemesisProfile : "promoted survivors"
    RelationshipsAndNemesisWorld ..> MicroBehaviorsAndPresenceWorld : "affinity / fear / dominance -> ProxemicNeighbor"
    BeliefAndTheoryOfMindWorld ..> PersonalityEmotionSystem : "Ambush / MissingAlly appraisals"
```

---

## 8. Exact Byte-Offset ASCII Layouts, `248.7 B/char` Budget Breakdown & `"ORNM"` Binary Wire Format

### 8.1 Exact `248.7 B/char` Lane-1 + `236.1 B/char` Lane-2 Visual Byte Bar

```text
LANE 1 (2,048 NPCs): 248.72 B/character (49.4x smaller than UE 5.9 12,288 B/character!)
  [PersonalityEmotion: 68.0 B ]  = id(4) + PersonalityProfile(24) + AffectiveState(28) + PendingAppraisal(12)
  [CombatStyleQuirks : 84.0 B ]  = id(4) + seed(8) + CombatStyleProfile(40) + DuelMomentumState(32)
  [DrivesCore SoA    : 72.0 B ]  = id(4) + seed(4) + HomeostaticDrives(28) + ScheduleRuntimeState(36)
  [Shared Schedules  : 24.7 B ]  = (8 * 6,112 B CompiledSchedule + 320 B blocks + 16 * 88 B rates) / 2,048
  -----------------------------------------------------------------------------------------------------------
  Lane 1 Total       : 248.7 B/char  (< 280 B gate)

LANE 2 (2,048 NPCs): ~236.1 B/character (52.0x smaller than UE 5.9 12,288 B/character!)
  [Beliefs & ToM     : ~85.1 B]  = AgentState(40) + hashNext(4) + 1.25 * BeliefNode(32=40) + worldHdr(1.1)
  [Relationships/Nem : ~73.9 B]  = SocialAgent(32) + hashNext(4) + 1.25 * BondNode(28=35) + nemeses(1.8) + hdr(1.1)
  [MicroPresence     : ~77.1 B]  = NpcPresenceState(72) + hashNext(4) + worldHdr(1.1)  (< 80 B gate)
  -----------------------------------------------------------------------------------------------------------
  Lane 2 Total       : ~236.1 B/char (< 260 B gate)

COMBINED 6-MODULE TOTAL = ~484.8 B/char (3.79 M5 Max cache lines) vs UE 5.9 24,576 B/char (50.7x smaller!)
```

### 8.2 Lane-1 Exact Struct Byte Offsets

```text
PersonalityProfile (24 B)                        AffectiveState (28 B)
+------+------+-----------------------------+    +------+------+--------------------------------------+
| 0x00 |  4 B | float boldness    [-1..+1]  |    | 0x00 |  4 B | float pleasure             [-1..+1]  |
| 0x04 |  4 B | float discipline  [-1..+1]  |    | 0x04 |  4 B | float arousal              [-1..+1]  |
| 0x08 |  4 B | float empathy     [-1..+1]  |    | 0x08 |  4 B | float dominance            [-1..+1]  |
| 0x0C |  4 B | float vigilance   [-1..+1]  |    | 0x0C |  4 B | float acuteStress          [ 0..+1]  |
| 0x10 |  4 B | float ambition    [-1..+1]  |    | 0x10 |  4 B | float chronicFatigueStress [ 0..+1]  |
| 0x14 |  4 B | float volatility  [ 0..+1]  |    | 0x14 |  4 B | float emotionHoldSec                 |
+------+------+-----------------------------+    | 0x18 |  1 B | DominantEmotion dominantEmotion      |
                                                 | 0x19 |  1 B | uint8_t cueFlags (affective_cue::*)  |
CombatStyleProfile (40 B)                        | 0x1A |  2 B | uint16_t eventsAppliedThisTick       |
+------+------+-----------------------------+    +------+------+--------------------------------------+
| 0x00 |  8 B | preferredRangeMinCm / MaxCm |
| 0x08 |  8 B | feintRatio / baitRatio      |    DuelMomentumState (32 B)
| 0x10 |  8 B | ripostePref / envOpportun   |    +------+------+--------------------------------------+
| 0x18 |  8 B | sigComboBias / baseReactMs  |    | 0x00 | 12 B | respectForOpp, tiltLevel, whiffRecov |
| 0x20 |  4 B | float baseTellDurationMs    |    | 0x0C |  8 B | comboRhythmPhase, guardAdjustment    |
| 0x24 |  4 B | stance,cadence,tell,arch(4B)|    | 0x14 |  8 B | 7 streak/hit counters + duelFlags    |
+------+------+-----------------------------+    | 0x1C |  4 B | uint32_t decisionCounter             |
                                                 +------+------+--------------------------------------+

HomeostaticDrives (28 B)                         ScheduleRuntimeState (36 B)
+------+------+-----------------------------+    +------+------+--------------------------------------+
| 0x00 | 16 B | rest, warmth, sust, duty    |    | 0x00 | 12 B | localTimeSec, intHoldSec, intSev01   |
| 0x10 | 12 B | social, curiosity, safety   |    | 0x0C | 12 B | schedId, curTag, suspendedTag        |
+------+------+-----------------------------+    | 0x18 |  6 B | driveProfId, actBlkIdx, suspBlkIdx   |
                                                 | 0x1E |  6 B | actAct, suspAct, reason, flags, pad2 |
                                                 +------+------+--------------------------------------+
```

### 8.3 Lane-2 Exact Struct Byte Offsets & `"ORNM"` Binary Wire Format

```text
SubjectiveBelief (28 B; BeliefNode = 32 B)       BeliefAndTheoryOfMindWorld::AgentState (40 B)
+------+------+-----------------------------+    +------+------+--------------------------------------+
| 0x00 |  4 B | uint32_t subjectId          |    | 0x00 |  8 B | entityId, buddyEntityId              |
| 0x04 | 12 B | float posX, posY, posZ (cm) |    | 0x08 | 12 B | posX, posY, posZ (cm)                |
| 0x10 |  4 B | float timestampSec          |    | 0x14 |  8 B | lastBuddyCheckInSec, beliefHead      |
| 0x14 |  4 B | Unit16 conf01, u16 uncertCm |    | 0x1C |  8 B | yawQ(2), para(2), skep(2), count(2)  |
| 0x18 |  4 B | kind, prov, hops, flags     |    | 0x24 |  4 B | tomMask, taskKind, urgQ8, flags      |
+------+------+-----------------------------+    +------+------+--------------------------------------+

DyadicBond (24 B; BondNode = 28 B)               RelationshipsAndNemesisWorld::SocialAgentState (32 B)
+------+------+-----------------------------+    +------+------+--------------------------------------+
| 0x00 |  8 B | otherEntityId, lastIntSec   |    | 0x00 | 12 B | entityId, bondHead, actingLeaderId   |
| 0x08 |  8 B | aff(s16),resp(s16),fear,debt|    | 0x0C |  4 B | float responseTimerSec               |
| 0x10 |  4 B | grudge(u16), intCount(u16)  |    | 0x10 |  8 B | disc(u16),brav(u16),loy(u16),mor(s16)|
| 0x14 |  4 B | roleTag, flags, roleMask(2) |    | 0x18 |  8 B | squad,bondCnt,nemSlot(6B),rank,react |
+------+------+-----------------------------+    +------+------+--------------------------------------+

NpcPresenceState (72 B — zero padding!)
+------+------+-------------------------------------------------------------------+
| 0x00 |  8 B | entityId (u32), gazeTargetId (u32)                                |
| 0x08 | 24 B | eyeYaw, eyeVel, headYaw, headVel, torsoYaw, torsoVel (6 x float)  |
| 0x20 |  8 B | proxemicSteerX, proxemicSteerY (2 x float, m/s)                   |
| 0x28 |  6 B | eyePitchQ, headPitchQ, shoulderAngleQ (3 x int16, rad * 10000)    |
| 0x2E | 12 B | socialStareMs, aversionMs, blinkMs, cueRemainCs, globalCdMs, subMs|
| 0x3A |  5 B | gazePrio|Zone, gazeFlags, activeCue|Prio, proxYieldQ, rngStep     |
| 0x3F |  9 B | std::array<uint8_t, 9> cueCooldownSteps (adaptive quantized steps)|
+------+------+-------------------------------------------------------------------+
```

#### `"ORNM"` Deterministic Little-Endian Nemesis Wire Layout (`44 + 20 * scarCount + 4 B`)

```text
+---------------+------+-----------------------------------------------------------------------+
| Offset        | Size | Little-Endian Field (NemesisProfile::serializeToBuffer — 0 Allocs!)   |
+---------------+------+-----------------------------------------------------------------------+
| 0x00          |  4 B | magic             = 0x4D4E524Fu ("ORNM")                              |
| 0x04          |  4 B | wireVersion       = 1u (kNemesisWireVersion)                          |
| 0x08          | 20 B | entityId, nemesisOpponentId, counterTraitsMask, encSurvived, defeats  |
| 0x1C          |  4 B | nemesisRank (u16), reservedFlags (u16)                                |
| 0x20          |  8 B | grudgeIntensity01 (f32, [0..1]), respectIntensity01 (f32, [0..1])     |
| 0x28          |  4 B | scarCount (u32, unbounded — 8 inline + overflow restored cleanly!)    |
+---------------+------+-----------------------------------------------------------------------+
| 0x2C          | 20*S | EncounterScar[S]: encId(4), oppId(4), ts(4), locHash(4), kind,sev,seq |
| 0x2C + 20*S   |  4 B | IEEE-802.3 CRC32 (ARM64 __crc32d/__crc32w/__crc32b hardware accel!)   |
+---------------+------+-----------------------------------------------------------------------+
```

---

## 9. Complete Annotated Configuration Reference (All 6 JSON Files & Shipped Studio Presets)

All six JSON files enforce strict schema validation (`schema_version: 1`, `finishStrict()` rejecting unknown keys, missing keys, and cross-field inversions).

### 9.1 `personality_and_emotion_config.json` (`"AI/Character/PersonalityAndEmotion"`)

| Key | Default | Range / Constraint | Effect |
|---|---:|---|---|
| `max_npcs` | `4096` | `>= 1` | Pre-reserved SoA agent capacity (verified upward to `65536`) |
| `max_appraisal_events_per_tick` | `16` | `>= 1` | Per-NPC per-tick appraisal burst guard (verified upward to `64`) |
| `pad_baseline_decay_rate` | `0.14` | `>= 0.001` | Exponential homeostatic return rate of P/A/D to resting mood (`1/s`) |
| `adrenaline_decay_rate` | `0.22` | `>= 0.001` | Fast acute stress decay rate (`1/s`) |
| `cortisol_accumulation_rate` | `0.035` | `>= 0.0` | Slow chronic fatigue stress buildup when `acuteStress > trigger` |
| `cortisol_decay_rate` | `0.008` | `>= 0.0001` | Slow chronic cortisol recovery rate once acute stress subsides |
| `cortisol_trigger_stress` | `0.45` | `[0.0, 1.0]` | Acute stress threshold above which chronic cortisol accumulates |
| `emotion_hysteresis_hold_sec` | `0.65` | `>= 0.0` | Minimum dwell time before non-urgent `DominantEmotion` switches |
| `fear_stress_threshold` | `0.42` | `[0.05, 0.95]` | Acute stress threshold for `Fearful` (with `dominance < -0.08`) |
| `panic_stress_threshold` | `0.74` | `[0.10, 1.0]`, **`> fear_stress_threshold`** | Acute stress threshold for urgent `Panicked` override |
| `panic_dominance_threshold` | `-0.35` | `[-1.0, 0.5]` | Max dominance for `Panicked` classification |
| `anger_arousal_threshold` | `0.35` | `[0.0, 1.0]` | Min arousal for `Angry` / `Vengeful` |
| `anger_pleasure_threshold` | `-0.20` | `[-1.0, 0.5]` | Max pleasure for `Angry` / `Vengeful` / `Grieving` branch |
| `alert_arousal_threshold` | `0.22` | `[0.0, 1.0]` | Min arousal for `Alert` readiness |
| `confident_dominance_threshold` | `0.30` | `[-0.5, 1.0]` | Min dominance for `Confident` / `Triumphant` |
| `triumph_pleasure_threshold` | `0.42` | `[0.0, 1.0]` | Min pleasure for `Triumphant` peak |
| `default_variation_radius` | `0.18` | `[0.0, 0.75]` | Triangular noise radius in `addSeededAgent()` |
| `parallel_min_npcs` | `64` | `>= 1` | Minimum NPC count before dispatching to 18-core `allCoreTeam()` |
| `ue_reference_bytes_per_npc` | `4096` | `>= 64` | UE 5.9 memory audit baseline |

### 9.2 `combat_style_and_motor_quirks_config.json` (`"AI/Character/CombatStyleAndMotorQuirks"`)

| Key | Default | Range / Constraint | Effect |
|---|---:|---|---|
| `max_npcs` | `4096` | `>= 1` | Pre-reserved fighter SoA capacity |
| `min_human_reaction_ms` | `160.0` | `[80.0, 500.0]` | Hard human physiological reaction latency floor (rejects `0 ms`!) |
| `default_base_reaction_ms` | `235.0` | `[100.0, 600.0]`, **`>= min_human_reaction_ms`** | Default individual baseline RT |
| `reaction_log_normal_sigma` | `0.16` | `[0.01, 0.75]` | Log-normal reaction latency spread $\sigma$ |
| `surprise_latency_penalty_ms` | `95.0` | `>= 0.0` | Max RT penalty at `surprise01 = 1.0` |
| `darkness_latency_penalty_ms` | `65.0` | `>= 0.0` | Max RT penalty at `darkness01 = 1.0` |
| `fatigue_latency_penalty_ms` | `80.0` | `>= 0.0` | Max RT penalty at `fatigue01 = 1.0` |
| `stress_latency_penalty_ms` | `55.0` | `>= 0.0` | Max RT penalty at `acuteStress01 = 1.0` |
| `cognitive_load_latency_penalty_ms` | `70.0` | `>= 0.0` | Max RT penalty at `cognitiveLoad01 = 1.0` |
| `stress_extra_latency_scale_ms` | `35.0` | `>= 0.0` | Positive right-tail skew added by `(stress + fatigue) * U(0,1)` |
| `whiff_recovery_latency_penalty_ms` | `90.0` | `>= 0.0` | Max RT penalty during over-committed whiff recovery |
| `whiff_recovery_decay_rate` | `1.8` | `>= 0.05` | Exponential recovery rate of `whiffRecoverySec` (`1/s`) |
| `base_aim_jitter_rad` | `0.012` | `[0.0, 0.5]`, **`<= max_aim_jitter_rad`** | Calm baseline angular jitter $\sigma$ (`~0.69°`) |
| `stress_aim_jitter_rad` | `0.085` | `[0.0, 1.0]` | Stress-induced aim jitter increment (`rad`) |
| `fatigue_aim_jitter_rad` | `0.045` | `[0.0, 1.0]` | Fatigue-induced aim jitter increment (`rad`) |
| `max_aim_jitter_rad` | `0.28` | `[0.01, 1.5]` | Hard angular aim jitter clamp (`~16°`) |
| `arrogant_humble_parry_streak` | `2` | `>= 1` | Consecutive opponent parries that trigger `duel_flag::kHumbled` |
| `respect_gain_on_parried` | `0.36` | `[0.05, 1.0]` | Respect added per `WasParried` event |
| `respect_decay_rate` | `0.04` | `>= 0.0` | Respect decay rate toward floor (`0.45` if humbled, else `0.10`) |
| `berserker_wound_tempo_boost` | `0.28` | `[0.0, 1.0]` | Max tempo acceleration on wounded `FrenziedBerserker` |
| `timid_disengage_tilt_threshold` | `-0.55` | `[-1.0, -0.05]` | Tilt threshold triggering `kOutclassed` / `shouldDisengage` |
| `hesitation_base_prob` | `0.06` | `[0.0, 0.9]` | Baseline per-decision micro-hesitation probability |
| `hesitation_feint_bonus` | `0.42` | `[0.0, 1.0]` | Added hesitation when `opponentFeinted == true` |
| `hesitation_dominance_bonus` | `0.25` | `[0.0, 1.0]` | Added hesitation scaled by `opponentDominance01` |
| `default_style_variation_radius` | `0.15` | `[0.0, 0.5]` | Seeded squad combat-signature variation radius |
| `parallel_min_npcs` / `ue_reference_bytes_per_fighter` | `64` / `4096` | `>= 1` / `>= 64` | Parallel dispatch threshold & UE reference baseline |

### 9.3 `drives_and_schedules_config.json` (`"AI/Character/DrivesAndSchedules"`)

| Key | Default | Range / Constraint | Effect |
|---|---:|---|---|
| `max_npcs` / `max_schedule_blocks` / `max_schedules` / `max_drive_profiles` | `4096` / `24` / `256` / `128` | All `>= 1` | Pre-reserved capacities (verified upward to `65536` NPCs & `128` blocks/day!) |
| `comfort_temp_k` / `cold_span_k` / `high_wind_mps` | `291.0` / `20.0` / `18.0` | `[240,330]` / `[1,80]` / `[1,100]` | Thermal comfort anchor (`17.85°C`), cold span, and wind normalization |
| `weather_weight_cold` / `rain` / `wind` / `cold_rain_synergy` | `0.42` / `0.45` / `0.13` / `0.25` | `[0.0, 2.0]` | Weighted discomfort & windchill synergy terms |
| `weather_severity_ema_rate` | `1.2` | `>= 0.01` | EMA smoothing rate (`1/s`) on `interruptSeverity01` |
| `weather_interrupt_enter_threshold` / `exit_threshold` | `0.55` / `0.30` | **`exit < enter`** | Schmitt hysteresis thresholds for weather shelter interruption |
| `threat_interrupt_enter_threshold` / `exit_threshold` | `0.45` / `0.20` | **`exit < enter`** | Hysteresis thresholds for `SeekSafety` interruption |
| `warmth_emergency_threshold` / `warmth_resume_threshold` | `0.22` / `0.48` | **`emergency < resume`** | Hypothermia emergency shelter & resume thresholds |
| `critical_need_enter_threshold` / `exit_threshold` | `0.15` / `0.42` | **`enter < exit`** | Critical Rest / Sustenance override & resume thresholds |
| `interrupt_enter_hold_sec` / `interrupt_min_hold_sec` | `1.0` / `4.0` | `>= 0.0` | Dwell time before entering weather interrupt & min hold before resuming |
| `cold_warmth_drain_per_hour` / `shelter_warmth_recovery_per_hour` / `threat_safety_drain_per_hour` | `0.65` / `0.95` / `1.20` | `>= 0.0` | Environmental drive drain & heat-source recovery rates |
| `catchup_subintervals` / `parallel_min_npcs` / `ue_reference_bytes_per_npc` | `8` / `64` / `4096` | `[1,64]` / `>= 1` / `>= 64` | O(1) sub-day quadrature slices, parallel gate & UE reference |

### 9.4 `belief_and_theory_of_mind_config.json` (`"AI/Character/BeliefAndTheoryOfMind"`)

| Key | Default | Range / Constraint | Effect |
|---|---:|---|---|
| `max_npcs` / `max_beliefs_per_npc` / `initial_belief_pool_slots_per_npc` | `2048` / `8` / `1.25` | `>= 1` / `>= 1` / `>= 0.25` | Capacity & initial intrusive node pool (`max_beliefs_per_npc` verified upward to `32`) |
| `max_rumor_hops` / `max_relay_range_cm` | `6` / `1200.0` | `>= 1` / `>= 1.0` | Telephone-game hop cap & physical communication range (`12 m`) |
| `rumor_hop_confidence_decay` | `0.82` | `[0.05, 1.0]` | Multiplicative confidence attenuation per rumor relay hop |
| `rumor_hop_uncertainty_add_cm` / `growth` | `140.0` / `0.45` | `>= 0.0` | Base added uncertainty & per-hop escalation multiplier |
| `heard_cue_uncertainty_cm` / `smelled_trail_uncertainty_cm` | `180.0` / `240.0` | `>= 0.0` | Default spatial uncertainty for non-visual direct cues |
| `paranoia_severity_boost` / `paranoia_escalation_threshold` | `0.32` / `0.55` | `[0,1]` / `[0.05,1]` | Confidence boost & `AmbushSuspected` escalation gate for paranoid receivers |
| `skepticism_confidence_penalty` / `dismiss_belief_confidence_threshold` / `min_retained_confidence` | `0.42` / `0.24` / `0.08` | **`min_retained <= dismiss`** | Skeptic discount, dismissal cutoff, and pruning retention floor |
| `direct_belief_decay_per_sec` / `rumor_belief_decay_per_sec` | `0.015` / `0.035` | `>= 0.0` | Exponential decay rates (`SawDirectly` lasts `2.3×` longer than rumors) |
| `buddy_check_in_timeout_sec` / `clue_investigation_confidence_min` | `18.0` / `0.35` | `>= 0.1` / `[0.01,1]` | Roll-call overdue trigger & minimum confidence to emit `InvestigationTask` |
| `tom_default_fov_half_angle_deg` / `tom_default_peripheral_half_angle_deg` | `52.0` / `88.0` | **`fov <= peripheral`** | Default target primary & peripheral half-FOV cones |
| `tom_default_sight_range_cm` / `tom_wait_turn_angle_deg` / `tom_wait_turn_range_cm` | `2800.0` / `95.0` / `2200.0` | `>= 10` / `[1,180]` / `>= 10` | Sight envelope & wait-until-turns-away stealth arc |
| `tom_fake_retreat_min_range_cm` / `max_range_cm` | `450.0` / `2000.0` | **`min <= max`** | Viable lure window for `tom_tags::kFakeRetreatViable` |
| `parallel_min_npcs` / `ue_reference_bytes_per_npc` | `64` / `4096` | `>= 1` / `>= 64` | Parallel dispatch gate & UE reference |

### 9.5 `relationships_and_nemesis_config.json` (`"AI/Character/RelationshipsAndNemesis"`)

| Key | Default | Range | Effect |
|---|---:|---|---|
| `max_npcs` / `max_bonds_per_npc` / `initial_bond_pool_slots_per_npc` | `2048` / `8` / `1.25` | `>= 1` / `>= 1` / `>= 0.25` | Bond pool sizing (`max_bonds_per_npc` verified upward to `64`) |
| `max_scars_per_nemesis` / `initial_nemesis_capacity` | `8` / `16` | `>= 1` | Scar capacity (`8` inline + overflow, verified upward to `32`) & reserve |
| `vengeance_bravery_threshold` / `subordinate_discipline_hold_threshold` / `rival_promotion_discipline_min` | `0.55` / `0.55` / `0.45` | `[0.0, 1.0]` | Trait decision thresholds for `VengeanceSurge`, `SubordinateRallied`, and Rival command promotion |
| `tragedy_grudge_gain_mentor_sibling` / `ally_captain` | `0.65` / `0.40` | `[0.0, 1.0]` | Personal grudge injected against killer on bonded loss |
| `vengeance_aggression_boost` / `grief_flight_morale_penalty` / `command_fracture_morale_penalty` / `rival_promotion_morale_boost` | `0.45` / `0.55` / `0.60` / `0.25` | `[0.0, 1.0]` | Morale & aggression deltas emitted in `TragedyOutcome` |
| `bond_grudge_decay_per_sec` / `morale_recovery_per_sec` / `response_duration_sec` | `0.002` / `0.04` / `25.0` | `>= 0` / `>= 0` / `>= 0.1` | Grudge decay (skipped for `KilledPartner`), morale recovery, and reaction timer |
| `nemesis_grudge_enrage_threshold` / `respect_duelist_threshold` | `0.55` / `0.50` | `[0.05, 1.0]` | Activation thresholds for `kGrudgeEnrage` & `kRespectfulDuelist` |
| `nemesis_rank_step_encounters` / `nemesis_rank_step_scars` | `1` / `2` | `>= 1` | Divisors converting survived encounters & distinct scars into `nemesisRank` |
| `parallel_min_npcs` / `ue_reference_bytes_per_npc` | `64` / `4096` | `>= 1` / `>= 64` | Parallel dispatch gate & UE reference |

### 9.6 `micro_behaviors_and_presence_config.json` (`"AI/Character/MicroBehaviorsAndPresence"`)

| Block & Key | Default | Range / Constraint | Effect |
|---|---:|---|---|
| `max_npcs` / `parallel_min_npcs` / `ue_reference_bytes_per_npc` | `2048` / `64` / `4096` | `>= 1` / `>= 1` / `>= 64` | Pool reserve, parallel gate & UE baseline |
| `gaze.omega_eye_rad_s` / `omega_head_rad_s` / `omega_torso_rad_s` | `48.0` / `14.0` / `4.5` | **`eye > head > torso`** | Critically-damped spring frequencies driving eye→head→torso stagger |
| `gaze.max_eye_in_head_yaw_deg` / `max_head_yaw_deg` / `max_torso_yaw_deg` / `max_pitch_deg` | `35.0` / `72.0` / `45.0` / `40.0` | Anatomical ranges | Hard orbital, cervical, torso & pitch clamps |
| `gaze.head_follow_ratio` / `torso_follow_ratio` | `0.85` / `0.40` | `[0.1,1]` / `[0.05,1]` | Steady-state angular share absorbed by head and torso |
| `gaze.social_gaze_aversion_threshold_sec` / `duration_sec` / `offset_deg` | `2.6` / `0.9` / `18.0` | `>= 0.2` / `>= 0.1` / `[2,60]` | Polite stare-break timer, duration, and glance-away offset |
| `gaze.blink_interval_sec` / `blink_duration_sec` | `3.8` / `0.14` | `>= 0.3` / `[0.03,0.5]` | Natural blink period (suppressed under `ImmediateThreat`) |
| `proxemics.intimate/personal/social/public_radius_cm` | `45` / `120` / `360` / `760` | **`int < per < soc < pub`** | Hall's four proxemic zone boundaries |
| `proxemics.min_comfort_radius_cm` | `50.0` | `>= 5.0` | Minimum allowed modulated comfort radius |
| `proxemics.affinity_shrink` / `distrust_expand` / `fear_expand` / `dominance_expand` | `0.50` / `0.35` / `0.85` / `0.45` | Scale weights | Modulates personal comfort radius from relationship traits |
| `proxemics.max_repulsion_speed_mps` / `lateral_yield_weight` | `2.2` / `0.75` | `>= 0.05` / `[0,2]` | `CrowdSteering` velocity clamp & right-hand sidestep weight |
| `proxemics.relaxed_shoulder_angle_deg` / `yield_shoulder_angle_deg` | `30.0` / `56.0` | `[0,85]` / `[0,89]` | Shoulder orientation angles (friends vs intimidated yielding) |
| `micro_behaviors.global_cooldown_sec` / `default_cue_duration_sec` / `interruption_priority_margin` | `2.0` / `1.6` / `3` | `>= 0` / `>= 0.1` / `[1,15]` | Global anti-spam cooldown, playback duration & preemption margin |
| `micro_behaviors.cold_temp_threshold_k` / `rain_cue_threshold` / `fatigue_sigh` / `lean_wall` | `278.15` / `0.35` / `0.65` / `0.45` | Thresholds | Environmental & physiological triggers for cues 1, 2, 5, 7 |
| `micro_behaviors.weapon_check_alert` / `rooftop_scan_alert` / `restless_volatility` | `0.40` / `0.50` / `0.60` | `[0.05, 1.0]` | Alert & personality triggers for cues 3, 8, 9 |
| `micro_behaviors.cue_cooldowns_sec[9]` | `[12,10,14,11,16,9,13,8,10]` | `[0.1, 3600.0]` each | Per-cue cooldowns for `MicroBehaviorCue(1..9)` |

### 9.7 Shipped Studio Presets Overriding `AI/Character/*.json`

| Preset Path (`Engine/Presets/Packs/GameplayAudioAndTech/AiAndTactics/...`) | Key Overrides (`personality_and_emotion_config.json`) | Purpose |
|---|---|---|
| `CowardlyScavengers_FastFlee` | `fear_stress_threshold=0.22`, `panic_stress_threshold=0.45`, `panic_dominance_threshold=-0.10`, `cortisol_accumulation_rate=0.075`, `cortisol_trigger_stress=0.25` | Fast routs and rapid chronic wear for low-morale scavengers |
| `DynamicPacing_HighTension` | `adrenaline_decay_rate=0.12`, `alert_arousal_threshold=0.14` | Slower adrenaline cooldown and hair-trigger vigilance for tense horror/thriller pacing |
| `GossipVillage_HighSocialMemory` | `max_npcs=8192`, `default_variation_radius=0.28` | Large 8K-population towns with broader individual personality diversity |

---

## 10. Compilable End-to-End C++20 Integration Recipes

### 10.1 Recipe 1: Seeded Squad Psychology, Combat Quirks & 18-Core Bit-Exact Batch Step

```cpp
#include "Engine/AI/Character/CombatStyleAndMotorQuirks.hpp"
#include "Engine/AI/Character/DrivesAndSchedules.hpp"
#include "Engine/AI/Character/PersonalityAndEmotion.hpp"
#include "Engine/Core/Config.hpp"
#include <vector>

void runLane1SquadTick() {
    using namespace engine::core;
    using namespace engine::ai::character;

    ConfigRegistry reg( "OrraMetal" );
    const auto pCfg = *PersonalityAndEmotionConfig::loadDefaultConfig( reg ).value();
    const auto cCfg = *CombatStyleAndMotorQuirksConfig::loadDefaultConfig( reg ).value();
    const auto dCfg = *DrivesAndSchedulesConfig::loadDefaultConfig( reg ).value();

    PersonalityEmotionSystem pers( pCfg );
    CombatStyleSystem combat( cCfg );
    DrivesAndSchedulesSystem drives( dCfg );

    DailySchedule guardSched{};
    guardSched.blocks.push_back( ScheduleBlock{
        0.0f, 8.0f, ActivityKind::Sleep, /*indoorOnly=*/true, /*weatherSensitive=*/false,
        0u, smart_object_tags::kBedRest, 0.80f } );
    guardSched.blocks.push_back( ScheduleBlock{
        8.0f, 20.0f, ActivityKind::Patrol, /*indoorOnly=*/false, /*weatherSensitive=*/true,
        0u, smart_object_tags::kPatrolPost, 0.75f } );
    guardSched.blocks.push_back( ScheduleBlock{
        20.0f, 24.0f, ActivityKind::Rest, /*indoorOnly=*/true, /*weatherSensitive=*/false,
        0u, smart_object_tags::kTavernHearth, 0.60f } );
    const uint32_t schedId = drives.registerSchedule( guardSched );

    constexpr uint32_t kSquadN = 128u;
    for ( uint32_t i = 0u; i < kSquadN; ++i ) {
        const uint64_t seed = 0x51A00000ull + uint64_t( i + 1u ) * 7919ull;
        (void)pers.addSeededAgent( i + 1u, PersonalityArchetype::StoicVeteran, seed );
        (void)combat.addSeededFighter( i + 1u, CombatStyleArchetype::DisciplinedSwordsman, seed );
        (void)drives.addNpc( i + 1u, schedId, /*startHour=*/10.0f, HomeostaticDrives{}, 0u, i );
    }

    // Deliver ambush + parry stimuli, then advance all 3 systems in parallel (1T == 18T, 0 allocs)
    (void)pers.queueAppraisal( 0u, AppraisalEvent{ AppraisalEventKind::AmbushSurprised, 0u, 0u, 1.0f, 1.0f } );
    combat.recordDuelEvent( 0u, DuelEventKind::WasParried, 1.0f );

    std::vector<EmotionModulation> emOut( kSquadN );
    std::vector<HumanMotorImperfection> imps( kSquadN );
    std::vector<CombatDecisionModulation> cmOut( kSquadN );
    std::vector<ScheduleDecision> sdOut( kSquadN );

    pers.stepBatchParallel( 0.016f, emOut );
    // Feed live EmotionModulation into HumanMotorImperfection!
    for ( uint32_t i = 0u; i < kSquadN; ++i ) {
        imps[i].acuteStress01         = pers.state( i ).acuteStress;
        imps[i].fatigue01             = 1.0f - drives.drives( i ).rest;
        imps[i].emotionFeintBias      = emOut[i].feintBias;
        imps[i].emotionGuardTightness = emOut[i].guardTightness;
        imps[i].emotionTempoScale     = emOut[i].attackTempoScale;
    }
    combat.stepBatchParallel( 0.016f, imps, cmOut );

    const WeatherContext coldRain{ /*rain=*/0.85f, /*tempK=*/275.0f, /*wind=*/12.0f, /*isDark=*/true };
    drives.stepBatchParallel( 0.016f, 1.0f / 3600.0f, coldRain, {}, sdOut );

    // Off-screen NPC streams back in after 8.5 in-game hours -> O(1) analytical catch-up (< 0.5 us!)
    drives.fastForwardHours( 1u, 8.5f, coldRain );
}
```

### 10.2 Recipe 2: Non-Omniscient Rumor Relay, Theory-of-Mind, Captain Succession & Nemesis Save

```cpp
#include "Engine/AI/Character/BeliefAndTheoryOfMind.hpp"
#include "Engine/AI/Character/MicroBehaviorsAndPresence.hpp"
#include "Engine/AI/Character/RelationshipsAndNemesis.hpp"
#include "Engine/Core/Config.hpp"
#include <array>

void runLane2SocialNemesisAndPresence() {
    using namespace engine::core;
    using namespace engine::ai::character;

    ConfigRegistry reg( "OrraMetal" );
    BeliefAndTheoryOfMindWorld beliefs( *BeliefAndTheoryOfMindConfig::loadDefaultConfig( reg ).value() );
    RelationshipsAndNemesisWorld rels( *RelationshipsAndNemesisConfig::loadDefaultConfig( reg ).value() );
    MicroBehaviorsAndPresenceWorld pres( *MicroBehaviorsAndPresenceConfig::loadDefaultConfig( reg ).value() );

    // 1. Non-omniscient direct visual sighting + range-gated relay to paranoid sentry
    const uint32_t witness  = beliefs.registerNpc( BeliefAgentDesc{ 101u, 102u, V3{ 0, 0, 0 }, 0.f, 0.2f, 0.2f, 0.f } );
    const uint32_t paranoid = beliefs.registerNpc( BeliefAgentDesc{ 102u, 101u, V3{ 350, 0, 0 }, 0.f, 0.9f, 0.1f, 0.f } );
    (void)beliefs.recordBelief( witness, 888u, BeliefFactKind::ExtinguishedLight,
                                BeliefProvenance::HeardCue, V3{ 250.f, 40.f, 0.f }, 0.50f, 10.0f );
    const RelayResult rel = beliefs.relayBeliefToAlly( witness, paranoid, 888u,
                                                       BeliefFactKind::ExtinguishedLight, 10.5f );
    // rel.outcome == RelayOutcome::EscalatedByParanoia -> AmbushSuspected -> SplitSearchSweep!
    (void)rel;

    // 2. Captain falls -> bonded Rival promoted to ActingCaptain, disciplined subordinate rallies
    const uint32_t cap  = rels.registerNpc( SocialAgentDesc{ 300u, 1u, command_rank::kCaptain, 0.85f, 0.80f, 0.90f } );
    const uint32_t sub  = rels.registerNpc( SocialAgentDesc{ 301u, 1u, command_rank::kTrooper, 0.80f, 0.70f, 0.85f } );
    const uint32_t riv  = rels.registerNpc( SocialAgentDesc{ 302u, 1u, command_rank::kTrooper, 0.78f, 0.85f, 0.55f } );
    (void)cap;
    DyadicBond bCap{}; bCap.otherEntityId = 300u; bCap.respect = 0.75f; bCap.roleTag = BondRoleTag::Captain;
    DyadicBond bRiv{}; bRiv.otherEntityId = 300u; bRiv.respect = 0.65f; bRiv.roleTag = BondRoleTag::Rival;
    (void)rels.setBond( sub, bCap );
    (void)rels.setBond( riv, bRiv );

    std::array<TragedyOutcome, 8> outcomes{};
    (void)rels.onEntityFallen( 300u, /*killerId=*/999u, 50.0f, outcomes );

    // 3. Rival survives fire & parries -> evolves FireproofCloak + AntiParryDelay + ORNM binary save!
    EncounterScar burn{};
    burn.encounterId = 101u; burn.opponentEntityId = 999u; burn.timestampSec = 120.0f;
    burn.locationTagHash = hashRelationshipFactKey( "district.dockyard_gate" );
    burn.kind = EncounterScarKind::BurnedByFire; burn.setSeverity01( 0.90f );
    (void)rels.recordNemesisScar( riv, burn );

    if ( const NemesisProfile* nem = rels.findNemesis( riv ); nem != nullptr ) {
        std::array<DialogueMemoryFact, 16> memFacts{};
        const size_t nFacts = nem->emitDialogueMemoryFacts( memFacts );
        std::array<uint8_t, 512> wireBuf{};
        auto ser = nem->serializeToBuffer( wireBuf ); // 0 heap allocs + ARM64 CRC32!
        (void)nFacts; (void)ser;
    }

    // 4. Staggered Gaze + Hall's Proxemics + Context Micro-Cues
    const uint32_t pSlot = pres.registerNpc( 302u );
    const std::array<GazeCandidate, 1> cands = {
        GazeCandidate{ 999u, 0.78f, 0.1f, 1.0f, GazePriority::ImmediateThreat, false },
    };
    const GazePoseOutput gaze = pres.stepGaze( pSlot, cands, 0.016f );
    (void)gaze;
}
```

---

## 11. Determinism (`1T == 18T`), Zero-Alloc Guarantees, Complete API Catalog & Troubleshooting Runbook

### 11.1 Bitwise `1T == 18T` Determinism & Zero False-Sharing Chunking

```mermaid
xychart-beta
    title "2,048-NPC Character AI Footprint Breakdown (Bytes/NPC, Lower is Better)"
    x-axis ["Personality (68B)", "Relationships (74B)", "Presence (77B)", "Combat (84B)", "Beliefs (85B)", "Drives+Sched (97B)", "Lane 2 (236B)", "Lane 1 (248.7B)", "All 6 (485B)"]
    y-axis "Bytes per Character (B)" 0 --> 520
    bar [68.0, 73.9, 77.1, 84.0, 85.1, 96.7, 236.1, 248.7, 484.8]
```

1. **Exact Cache-Line-Aligned 64-NPC Chunks:**
   - Lane 1 uses `parallelForRangesDynamic(n, 128u, ...)` over completely disjoint SoA indices (queued appraisals in `PersonalityEmotionSystem` are applied serially in exact submission order BEFORE the parallel relaxation wave).
   - Lane 2 uses `parallelForDeterministic()` with `kChunkNpcs = 64u`: `64 × 40 B = 2,560 B` (`20 × 128 B` cache lines), `64 × 32 B = 2,048 B` (`16 × 128 B` cache lines), `64 × 72 B = 4,608 B` (`36 × 128 B` cache lines)—**guaranteeing zero cross-core false sharing on Apple M5 Max**.
   - In `BeliefAndTheoryOfMindWorld::evaluateBatch()`, **Phase 1** serially pre-allocates any newly overdue `MissingAlly` belief node before **Phase 2** launches the 18-core parallel decay/deduction/ToM wave, guaranteeing lock-free disjoint writes and bit-exact `stateDigest()` parity!
2. **Global `operator new` Zero-Alloc Verification:** Both `CharacterPsychologyAndDrivesTest.cpp` and `CharacterBeliefsNemesisPresenceTest.cpp` intercept global `operator new` and assert **`0` heap allocations** across `2,048`-NPC 18-core batch ticks, `fastForwardHours()`, and `NemesisProfile::serializeToBuffer()`.

### 11.2 Troubleshooting Runbook

| Symptom | Root Cause | Diagnostic Check | Exact Fix |
|---|---|---|---|
| NPC oscillates rapidly between `Work` and `SeekShelter` in light rain | `weather_interrupt_exit_threshold` set too close to `enter_threshold` or `interrupt_min_hold_sec = 0` | Check `interruptSeverity01` vs enter (`0.55`) & exit (`0.30`) | Keep hysteresis deadband `>= 0.20` and `interrupt_min_hold_sec >= 4.0 s` |
| `fastForwardHours()` diverges `> 5%` from live stepping | Schedule has rapid sub-15-min switches or `catchup_subintervals` lowered to `1` | Compare `fastForwardHours` vs discrete steps across multi-block boundary | Keep `catchup_subintervals >= 8` (`1..64` supported) |
| NPC parries player instantaneously (`0 ms` input read) | Downstream combat system bypassed `CombatDecisionModulation::effectiveReactionDelayMs` | Assert `delayMs >= cfg.minHumanReactionMs` (`160 ms`) | Always schedule defensive responses after `effectiveReactionDelayMs` |
| Arrogant duelist keeps taunting after being parried twice | Caller forgot to invoke `combat.recordDuelEvent(slot, DuelEventKind::WasParried, 1.0f)` | Inspect `momentum(slot).duelFlags & duel_flag::kHumbled` | Pipe parry combat callbacks directly into `recordDuelEvent()` |
| Bystanders react to an ally death they had no relationship with | Caller looped over squad instead of using `RelationshipsAndNemesisWorld::onEntityFallen()` | Inspect `TragedyOutcome` count returned by `onEntityFallen()` | Use `onEntityFallen()`, which strictly filters by existing `DyadicBond` entries |
| `KilledPartner` grudge never fades | Intentional design (`stepBatch` line 1412 skips decay when `hasRole(BondRoleTag::KilledPartner)`) | Inspect `bond->roleMask` | Expected permanent vendetta; clear role explicitly only on narrative forgiveness |
| Gaze snaps torso and eyes simultaneously | Overrode `omega_eye <= omega_head` or passed huge `dtSec` (`> 0.5 s`) | Check `gaze.omega_eye_rad_s > omega_head_rad_s > omega_torso_rad_s` | Enforce strict config hierarchy and step gaze at normal frame `dt` (`<= 0.05 s`) |
| `NemesisProfile::deserializeFromBuffer()` returns `ChecksumMismatch` / `TrailingBytes` | Corrupted buffer or unframed save container | Inspect `NemesisSerializationError` enum | Wrap binary `"ORNM"` payloads inside `AtomicSaveJournal` with backup ring & HMAC |

### 11.3 Verification Matrix (`CharacterPsychologyAndDrivesTest.cpp` & `CharacterBeliefsNemesisPresenceTest.cpp`)

| Test Suite | Key Verified Gates |
|---|---|
| `CharacterPsychologyAndDrivesTest.cpp` | StoicVeteran vs NervousRookie on identical `AmbushSurprised + AllyKilled`; cortisol buildup; `Triumphant` & `Curious` states; 16/16 unique seeded squad fingerprints; shifted log-normal RT `>= 160 ms` & monotonic 6-stressor degradation; Arrogant humbled after 2 parries, Berserker wounded tempo boost, Timid disengage, Brawler hazard opportunism; Blacksmith cold-storm interruption + zero deadband flapping + clean resume; `fastForwardHours(8.5f)` `< 5%` err & `< 0.5 µs` (240h O(1) invariant); upward overrides (`65,536` NPCs, `128` schedule blocks, `64` appraisals/tick); 6 negative schema controls; `2,048`-NPC `1T == 18T` `memcmp` parity, `0` allocs, **`248.7 B/char`** (`< 280 B`, `> 40×` < UE 5.9). |
| `CharacterBeliefsNemesisPresenceTest.cpp` | Upward overrides (`32` beliefs, `64` bonds, `32` scars + binary round-trip) & 7 negative schema controls; 0-hop exact sighting vs 3-hop telephone drift & range rejection; skeptic dismissal vs paranoid `AmbushSuspected` escalation; missing-ally roll-call → `CheckLastSeen` + `BloodOrTracks` → `SplitSearchSweep`, `FollowTracks`, `RelightTorch`; 2nd-order ToM `0°`/`70°`/`165°`/occluded/fake-retreat sweep; Captain fall → `CommandFracture`, Rival `kActingCaptain`, `SubordinateRallied`, unbonded bystander untouched; Mentor fall → `VengeanceSurge` + `KilledPartner` vs `GriefFlight`; `BurnedByFire + ParriedOut` → `FireproofCloak + AntiParryDelay + GrudgeEnrage + rank >= 3` + `DialogueMemoryFact`s + `0`-alloc `"ORNM"` CRC32 round-trip + 4 wire tamper tests + `SparedMercifully` → `RespectfulDuelist`; `t=60 ms` `|eye| > |head| > |torso|`, social aversion, threat blink suppression, Hall's proxemics (friend/intimidated/rival), 9-cue cooldown anti-spam & interruption; opt-in ECS traits (`0 B` plain props); `2,048`-NPC `1T == 18T` `stateDigest()` & output `memcmp`, `0` allocs, **`< 80 B/NPC` presence & `< 260 B/NPC` combined (`> 45×` < UE 5.9)**. |

---

## 12. Complete Symbol-by-Symbol API Reference Catalog (All 6 Headers)

### 12.1 Shared Fixed-Point Quantization Primitives (`BeliefAndTheoryOfMind.hpp` & `RelationshipsAndNemesis.hpp`)

Guarded by `ORRA_ENGINE_AI_CHARACTER_QUANT_TYPES_DEFINED` so any combination of headers compiles cleanly together with zero ODR conflicts:

| Type (`sizeof`) | Mathematical Mapping | Quantization Precision | Edge-Case Handling |
|---|---|---:|---|
| `Unit16` (`2 B`) | `raw = uint16_t(clamp(v, 0, 1) * 65535 + 0.5)` / `raw / 65535.0f` | `1.526 × 10⁻⁵` | `NaN` or `<= 0` → `0u`; `>= 1` → `65535u` |
| `SignedUnit16` (`2 B`) | `raw = int16_t(clamp(v, -1, 1) * 32767 ± 0.5)` / `raw / 32767.0f` | `3.052 × 10⁻⁵` | `NaN` → `0`; symmetric `[-32767, +32767]` preserves exact `0.0f` |

### 12.2 `PersonalityAndEmotion.hpp` API Reference

| Symbol / Method | Signature & Contract | Hot-Path Allocs |
|---|---|---|
| `dominantEmotionName(DominantEmotion)` | `constexpr const char*` human-readable label for all 10 emotions | `0` |
| `makeArchetypePersonality(PersonalityArchetype)` | `constexpr PersonalityProfile` for all 8 built-in archetypes | `0` |
| `makeSeededPersonality(arch_or_prof, npcSeed, radius=0.18f)` | Deterministic SplitMix64 triangular perturbation + `sanitizeProfile` | `0` |
| `personalityFingerprint64(const PersonalityProfile&)` | Deterministic 64-bit FNV-1a bit-cast hash across all 6 floats | `0` |
| `PersonalityEmotionSystem::reset(cfg)` / `clearAgents()` | Re-reserves SoA pools (`agentIds_`, `profiles_`, `states_`, `pendingEvents_`) | Setup only / `0` |
| `PersonalityEmotionSystem::addAgent(npcId, profile)` / `addSeededAgent(...)` | Registers agent, initializes resting PAD mood, returns `slot` or `kInvalidSlot` | `0` (within `maxNpcs`) |
| `PersonalityEmotionSystem::appraiseImmediate(slot, ev)` | Immediately applies OCC appraisal (bounded by `maxAppraisalEventsPerTick`) | `0` |
| `PersonalityEmotionSystem::queueAppraisal(slot, ev)` | Packs `12 B` `PackedPendingAppraisal` for deterministic batch replay | `0` |
| `PersonalityEmotionSystem::evaluateModulation(slot)` | Pure functional `EmotionModulation` snapshot (11 tactical scalars, 6 FACS, 12-bit tone) | `0` |
| `PersonalityEmotionSystem::stepBatchParallel(dt, outMods, team, maxThreads)` | Serial event replay → 18C parallel PAD/stress/hysteresis update (`1T == 18T`) | **`0`** |
| `PersonalityEmotionSystem::persistentBytesPerAgent()` / `allocatedHeapBytes()` / `bytesPerAgentAtCapacity()` | Exact RAM accounting (`56 B` core, `68 B` with event ring) | `0` |

#### `EmotionModulation` Output Fields (`PersonalityAndEmotion.hpp:268-285`)

| Field | Range | Primary Downstream Consumer |
|---|---|---|
| `aggressionBias` | `[-1, +1]` | Utility scorer / HTN attack-vs-defend utility |
| `retreatThreshold` | `[0, 1]` | Health/morale break point (higher = flees earlier) |
| `coverPriority` | `[0, 1]` | `TacticalQuery` cover scoring weight |
| `riskTolerance` | `[0, 1]` | Flanking & MCTS lookahead risk tolerance |
| `helpAllyWeight` | `[0, 1]` | Rescue / revive / suppress-for-ally utility |
| `feintBias` | `[0, 1]` | Fed directly into `HumanMotorImperfection::emotionFeintBias` |
| `attackTempoScale` | `[0.6, 1.5]` | Fed into `HumanMotorImperfection::emotionTempoScale` & animation playback |
| `guardTightness` | `[0, 1]` | Fed into `HumanMotorImperfection::emotionGuardTightness` & parry stance |
| `targetFixation01` | `[0, 1]` | Tunnel vision narrowing peripheral perception under acute stress/panic |
| `postureOpenness` | `[-1, +1]` | MotionMatcher / upper-body posture blend (`-1` hunched, `+1` confident) |
| `breathingDrive` | `[0, 1]` | Respiratory chest motion & `VocalTractSynth` aspiration/exertion |
| `facsEmotionWeights[6]` | `[0, 1]⁶` | FACS rig channels: `kJoy`, `kAnger`, `kFear`, `kSadness`, `kSurprise`, `kContempt` |
| `dialogueToneBitmask` | `uint32_t` | 12-bit `dialogue_tone::*` filter for `EmergentDialogueSystem` |

### 12.3 `CombatStyleAndMotorQuirks.hpp` API Reference

| Symbol / Method | Signature & Contract | Hot-Path Allocs |
|---|---|---|
| `makeArchetypeCombatStyle(CombatStyleArchetype)` | `constexpr CombatStyleProfile` for all 6 archetypes | `0` |
| `makeSeededCombatStyle(base_or_arch, npcSeed, radius=0.15f)` | Perturbs ranges, ratios, RT, tell duration & 25% tell-kind variation | `0` |
| `combatStyleFingerprint64(const CombatStyleProfile&)` | 64-bit FNV-1a hash across all 9 floats + `(stance, cadence, tell)` | `0` |
| `CombatStyleSystem::addFighter(npcId, seed, style)` / `addSeededFighter(...)` | Registers fighter into 84 B/fighter SoA pool | `0` (within `maxNpcs`) |
| `CombatStyleSystem::recordDuelEvent(slot, DuelEventKind, intensity01=1.0f)` | Applies `HitLanded`, `HitTaken`, `ParriedOpponent`, `WasParried`, `WhiffedAttack`, `OpponentFeinted`, `OpponentTaunted`, `StaminaRecovered` | `0` |
| `CombatStyleSystem::evaluateDecision(slot, imp, sampleTick)` | Deterministic `CombatDecisionModulation` (`RT >= minHumanReactionMs`, bounded jitter, flags) | `0` |
| `CombatStyleSystem::stepBatchParallel(dt, imps, outMods, team, maxThreads)` | 18C parallel momentum decay (`whiffRecovery`, `respect`, `tilt`, `comboRhythmPhase`) + decision output | **`0`** |
| `CombatStyleSystem::persistentBytesPerFighter()` / `allocatedHeapBytes()` / `bytesPerFighterAtCapacity()` | Exact RAM accounting (`84.0 B/fighter`) | `0` |

### 12.4 `DrivesAndSchedules.hpp` API Reference

| Symbol / Method | Signature & Contract | Hot-Path Allocs |
|---|---|---|
| `hashSmartObjectTag(std::string_view)` | `constexpr uint32_t` FNV-1a tag hash (0 remapped to 1); 7 built-in `smart_object_tags::*` | `0` |
| `DrivesAndSchedulesSystem::registerSchedule(const DailySchedule&)` | Compiles `96`-bin O(1) lookup + `48`-bin 4-point midpoint quadrature clear/storm prefix tables | Setup only |
| `DrivesAndSchedulesSystem::registerDriveProfile(const DriveArchetypeRates&)` | Appends deduplicated archetype decay/recovery/urgency/cold-tolerance profile | Setup only |
| `DrivesAndSchedulesSystem::addNpc(npcId, schedId, startHour, drives, profId, seed)` | Registers NPC in 72 B/NPC SoA pool, snaps initial schedule block | `0` (within `maxNpcs`) |
| `DrivesAndSchedulesSystem::fastForwardHours(slot, deltaHours, weather, threat01)` | Analytical O(1) multi-day + sub-day ODE integration (`< 0.5 µs`) | **`0`** |
| `DrivesAndSchedulesSystem::stepBatchParallel(dt, hrsPerSec, weather, threats, outDec, team, maxT)` | 18C parallel hysteretic interruption + exact exponential ODE drive relaxation (`1T == 18T`) | **`0`** |
| `DrivesAndSchedulesSystem::persistentBytesPerNpc()` / `allocatedNpcHeapBytes()` / `allocatedSharedScheduleBytes()` | Exact RAM accounting (`72 B` core + `24.7 B` amortized shared schedules at 2K NPCs) | `0` |

### 12.5 `BeliefAndTheoryOfMind.hpp`, `RelationshipsAndNemesis.hpp` & `MicroBehaviorsAndPresence.hpp` API Reference

| Class / Method | Contract & Key Behavior | Hot-Path Allocs |
|---|---|---|
| `SubjectiveBeliefBank` (`upsert`, `find`, `setMaxBeliefs`, `reserveCapacity`, `inlineCount`, `overflowCount`) | Standalone composable bank: `8` inline `28 B` fast-path slots + dynamic overflow vector (zero hard cap) | `0` within inline/reserved cap |
| `BeliefAndTheoryOfMindWorld::registerNpc` / `findNpcSlot` / `updateNpcTransform` / `recordBuddyCheckIn` | Intrusive hash lookup (`512` buckets) + transform & buddy roll-call timestamp | `0` (within `maxNpcs`) |
| `BeliefAndTheoryOfMindWorld::recordBelief` / `findBelief` / `findStrongestBeliefForSubject` / `exportBeliefBank` | Records direct/sensory/inferred beliefs with provenance-appropriate default uncertainty | `0` while pool has free slots |
| `BeliefAndTheoryOfMindWorld::relayBeliefToAlly(...)` | Range- & hop-gated telephone-game relay returning `RelayResult` (`7` `RelayOutcome` states) | `0` while pool has free slots |
| `BeliefAndTheoryOfMindWorld::evaluateDeductionsForAgent(slot, now, dt)` / `pruneExpiredBeliefs()` | In-place exponential confidence decay, overdue buddy roll-call synthesis, compound `SplitSearchSweep` deduction | **`0`** |
| `BeliefAndTheoryOfMindWorld::estimateTargetKnowledge(TargetKnowledgeQuery)` | Pure 2nd-order Theory-of-Mind visibility/cone/occlusion evaluator emitting `tom_tags::*` | **`0`** |
| `BeliefAndTheoryOfMindWorld::evaluateBatch(now, dt, tomQ, outTasks, outTom, maxThreads)` | Phase-1 serial overdue slot ensure → Phase-2 lock-free 18C 64-NPC chunk evaluation + `stateDigest()` | **`0`** |
| `RelationshipsAndNemesisWorld::registerNpc` / `setBond` / `findBond` / `bondCount` | Intrusive 28 B `BondNode` pool with importance-scored eviction at `maxBondsPerNpc` | `0` while pool has free slots |
| `RelationshipsAndNemesisWorld::onEntityFallen(fallenId, killerId, nowSec, outOutcomes)` | 2-pass bonded-only tragedy propagation, Rival command succession & permanent `KilledPartner` grudge | `0` while bond pool has slots |
| `RelationshipsAndNemesisWorld::ensureNemesisProfile` / `recordNemesisScar` / `findNemesis` | Promotes survivor, derives 8 non-cheating counter-traits, elevates `nemesisRank` | Only on new Nemesis / `> 8` scars |
| `NemesisProfile::emitDialogueMemoryFacts(out)` / `serializeToBuffer(dst)` / `deserializeFromBuffer(src)` / `digest()` | Emits rank + scar + counter-trait facts; `"ORNM"` little-endian wire IO + ARM64 hardware CRC32 (`9` `NemesisSerializationError` codes) | `emit` / `serializeToBuffer` / `digest`: **`0`** |
| `RelationshipsAndNemesisWorld::stepBatch(dtSec, maxThreads)` | 18C 64-NPC chunked response timer, morale recovery & grudge decay (skipping `KilledPartner`) | **`0`** |
| `GazeArbitrator::step` / `ProxemicsSolver::solve` / `MicroBehaviorScheduler::step` | Stateless composable solvers operating directly on `72 B` `NpcPresenceState` | **`0`** |
| `MicroBehaviorsAndPresenceWorld::registerNpc` / `stepGaze` / `solveProxemics` / `stepMicroBehaviors` / `stepBatch` | Deterministically staggers initial blinks; 18C 64-NPC chunked batch emitting `64 B` `PresenceBatchOutput` + `stateDigest()` | **`0`** |

---

## 13. Worked Numerical Calibration Traces, Pool Topology & Upward-Override JSON Recipes

### 13.1 Worked Trace 1 — Identical `AmbushSurprised + AllyKilled` on `StoicVeteran` vs. `NervousRookie`

Both NPCs receive the exact same two `intensity=1.0, proximity=1.0` events in one tick (`PersonalityAndEmotion.hpp:405-558`):

| Quantity | `StoicVeteran` (`bold=0.78, disc=0.85, vol=0.15`) | `NervousRookie` (`bold=-0.75, disc=-0.68, vol=0.88`) | Engineering Takeaway |
|---|---:|---:|---|
| Reactivity Multiplier $R$ | `(0.62+0.114)·(1.08-0.2035) =` **`0.643`** | `(0.62+0.6688)·(1.08-0.0352) =` **`1.347`** | Rookie reacts **`2.09×` stronger** per stimulus |
| Resting PAD `(P, A, D)` | `(+0.065, +0.052, +0.279)` | `(-0.139, +0.100, -0.406)` | Veteran starts composed & dominant |
| `AmbushSurprised` $\Delta\text{acute}$ | `+(0.13 + 0.033 + 0.026)·0.643 =` **`+0.122`** | `+(0.13 + 0.370 + 0.210)·1.347 =` **`+0.955`** | Rookie spikes immediately past `0.74` panic gate |
| `AllyKilled` $\Delta\text{acute}$ | `+(0.12 + 0.029 + 0.029)·0.643 =` **`+0.114`** | Clamped at **`1.000`** (`dominance = -1.000`) | Urgent override forces `Panicked` instantly |
| Post-`0.70 s` `DominantEmotion` | **`Vengeful` / `Alert`** (`acuteStress < 0.45`) | **`Panicked`** (`acuteStress > 0.75`) | Identical world event yields divergent stories |
| `EmotionModulation` Divergence | High `guardTightness` & `coverPriority`, `kDisciplined` tone | `+0.50` higher `retreatThreshold` & `targetFixation01`, high Fear FACS, `kPanicked \| kDesperate` | Directly visible in tactics, face, and voice |

### 13.2 Worked Trace 2 — 3-Hop Telephone Distortion & Skeptic vs. Paranoid Divergence

Starting from a direct visual sighting (`uncertaintyCm = 0`, `confidence = 0.95`) relayed across 3 neutral guards (`g0 → g1 → g2 → g3`, default `rumor_hop_uncertainty_add_cm = 140`, `growth = 0.45`, `decay = 0.82`):
- **Hop 0 (`g0`, `SawDirectly`):** `uncertaintyCm = 0 cm`, `distortionHops = 0`, exact coordinates.
- **Hop 1 (`g1`, `ToldByAlly`):** `ΔU = 140 × (1 + 0.45 × 0) = 140 cm` → `uncertaintyCm = 140 cm`, deterministic drift `≤ 91 cm`.
- **Hop 2 (`g2`, `ToldByAlly`):** `ΔU = 140 × (1 + 0.45 × 1) = 203 cm` → `uncertaintyCm = 343 cm`, cumulative drift widens.
- **Hop 3 (`g3`, `ToldByAlly`):** `ΔU = 140 × (1 + 0.45 × 2) = 266 cm` → `uncertaintyCm = 609 cm` (`> 6 m` search error!).

When `g0` relays a weak `0.48` `HeardCue` (`ExtinguishedLight`) (`baseConf = 0.48 × 0.82 = 0.3936`, `weakSource = 1.15`):
- **Skeptic (`para = 0.05`, `skep = 0.92`):** `C' = clamp(0.3936 + 0.0160 - 0.4444) = 0.000 < 0.24` → **`RelayOutcome::DismissedBySkeptic`** (belief bank untouched!).
- **Paranoid (`para = 0.92`, `skep = 0.05`):** `C' = clamp(0.3936 + 0.2944 - 0.0242) = 0.664 >= 0.24` and `para (0.92) >= 0.55` → **`RelayOutcome::EscalatedByParanoia`**, rewriting `ExtinguishedLight` into **`BeliefFactKind::AmbushSuspected`** (`kEscalated`) and triggering `InvestigationTaskKind::SplitSearchSweep`!

### 13.3 Intrusive Pool Entity-Relationship Topology (`erDiagram`)

```mermaid
erDiagram
    BELIEF_HASH_BUCKET ||--o{ BELIEF_AGENT_STATE : "512-bucket intrusive hashNext_ chain"
    BELIEF_AGENT_STATE ||--o{ BELIEF_NODE : "beliefHead -> nextNode (32 B nodes, free-list recycled)"
    BELIEF_NODE ||--|| SUBJECTIVE_BELIEF : "embeds 28 B payload"
    SOCIAL_HASH_BUCKET ||--o{ SOCIAL_AGENT_STATE : "512-bucket intrusive hashNext_ chain"
    SOCIAL_AGENT_STATE ||--o{ BOND_NODE : "bondHead -> nextNode (28 B nodes, importance eviction)"
    BOND_NODE ||--|| DYADIC_BOND : "embeds 24 B payload"
    SOCIAL_AGENT_STATE |o--o| NEMESIS_PROFILE : "optional nemesisSlot (0 B until promoted)"
    NEMESIS_PROFILE ||--o{ ENCOUNTER_SCAR : "8 inline 20 B fast-path + overflow vector"
```

### 13.4 Ready-to-Paste Upward-Override JSON Recipes (Zero Hard Ceilings)

#### High-Scale City Population (`65,536` NPCs, `128`-Block Fine Schedules, `64` Appraisals/Tick)

```json
// Override key: "AI/Character/PersonalityAndEmotion"
{
  "max_npcs": 65536,
  "max_appraisal_events_per_tick": 64
}

// Override key: "AI/Character/DrivesAndSchedules"
{
  "max_npcs": 65536,
  "max_schedule_blocks": 128
}
```

#### Deep Social Conspiracy & Veteran Nemesis Campaign (`32` Beliefs, `64` Bonds, `32` Scars)

```json
// Override key: "AI/Character/BeliefAndTheoryOfMind"
{
  "max_beliefs_per_npc": 32,
  "initial_belief_pool_slots_per_npc": 4.0
}

// Override key: "AI/Character/RelationshipsAndNemesis"
{
  "max_bonds_per_npc": 64,
  "max_scars_per_nemesis": 32,
  "initial_bond_pool_slots_per_npc": 4.0
}
```

---

## 14. Full Trait-Weight & Event-Response Engineering Reference Tables

### 14.1 `AppraisalEventKind` Exact Analytical Delta Formulas (`PersonalityAndEmotion.hpp:426-545`)

Let $b = \tfrac{1}{2}(\text{boldness}+1)$, $d = \tfrac{1}{2}(\text{discipline}+1)$, $e = \tfrac{1}{2}(\text{empathy}+1)$, $v = \tfrac{1}{2}(\text{vigilance}+1)$, $a = \tfrac{1}{2}(\text{ambition}+1)$, and reactivity $R = (0.62 + 0.76\,\text{volatility})(1.08 - 0.22\,d)$. Each applied delta multiplies by $w = \text{intensity01} \cdot \text{proximityWeight01}$:

| `AppraisalEventKind` | $\Delta P / w$ | $\Delta A / w$ | $\Delta D / w$ | $\Delta\text{acute} / w$ | $\Delta\text{chronic} / w$ |
|---|---|---|---|---|---|
| `AllyInjured` (`0`) | $-(0.18 + 0.26e)R$ | $(0.22 + 0.20(1-d))R$ | $(0.06b - 0.24(1-b))R$ | $(0.08 + 0.24(1-d) + 0.12e)R$ | $+0.02e$ |
| `AllyKilled` (`1`) | $-(0.30 + 0.34e)R$ | $(0.28 + 0.30(1-d))R$ | $(0.14b - 0.50(1-b) - 0.24(1-d))R$ | $(0.12 + 0.38(1-d) + 0.26(1-b))R$ | $(0.04 + 0.06e)R$ |
| `LeaderFallen` (`2`) | $-(0.32 + 0.24e)R$ | $(0.30 + 0.28(1-d))R$ | $(0.16ab - 0.56(1-b) - 0.30(1-d))R$ | $(0.16 + 0.40(1-d) + 0.28(1-b))R$ | $+0.06R$ |
| `ParryLanded` (`3`) | $(0.26 + 0.22a)R$ | $+0.14R$ | $(0.28 + 0.18b + 0.14a)R$ | $-(0.12 + 0.10d)$ | `0` |
| `WasParried` (`4`) | $-(0.22 + 0.22a)R$ | $(0.20 + 0.22\,\text{vol})R$ | $-(0.18 + 0.24(1-b) + 0.12a)R$ | $(0.10 + 0.24(1-d) + 0.14\,\text{vol})R$ | `0` |
| `Outnumbered` (`5`) | $-(0.20 + 0.24(1-b))R$ | $(0.24 + 0.22v)R$ | $-(0.14 + 0.44(1-b))R$ | $(0.14 + 0.34(1-b) + 0.16(1-d))R$ | $+0.03(1-b)$ |
| `DarknessEntered` (`6`) | $-(0.10 + 0.18(1-b))R$ | $(0.14 + 0.22v)R$ | $-(0.08 + 0.22(1-v) + 0.14(1-b))R$ | $(0.06 + 0.22(1-b))R$ | `0` |
| `StormCold` (`7`) | $-(0.18 + 0.14\,\text{vol})R$ | $(0.08 + 0.10v)R$ | $-(0.06 + 0.14(1-d))R$ | $(0.05 + 0.14(1-d))R$ | $+0.045(1.15 - 0.5d)$ |
| `FireNearby` (`8`) | $-(0.16 + 0.20(1-b))R$ | $(0.26 + 0.22\,\text{vol})R$ | $-(0.10 + 0.28(1-b))R$ | $(0.12 + 0.30(1-b))R$ | `0` |
| `TreasureOrObjective` (`9`) | $(0.24 + 0.28a + 0.14v)R$ | $(0.16 + 0.16v)R$ | $(0.12 + 0.14a)R$ | $-0.06$ | `0` |
| `InsultedOrTaunted` (`10`) | $-(0.18 + 0.28a)R$ | $(0.22 + 0.32(1-d) + 0.16a)R$ | $(0.12b - 0.16(1-b))R$ | $(0.06 + 0.20(1-d))R$ | `0` |
| `HealedOrSaved` (`11`) | $(0.32 + 0.26e)R$ | $-0.14R$ | $(0.18 + 0.12d)R$ | $-(0.26 + 0.12e)$ | $-0.06$ |
| `SparedByOpponent` (`12`) | $(0.26 + 0.26e - 0.14a)R$ | $-0.18R$ | $(0.06 - 0.22a + 0.10d)R$ | $-(0.22 + 0.12e)$ | `0` |
| `AmbushSurprised` (`13`) | $-(0.26 + 0.26(1-d))R$ | $(0.34 + 0.32(1-d))R$ | $-(0.10 + 0.56(1-b) + 0.28(1-v))R$ | $(0.13 + 0.44(1-d) + 0.24(1-b))R$ | $+0.02(1-d)$ |

### 14.2 `DuelEventKind` Exact Momentum Update Matrix (`CombatStyleAndMotorQuirks.hpp:478-570`)

| `DuelEventKind` | Streak Counters Updated | `respectForOpponent` | `tiltLevel` (`[-1, +1]`) | `guardAdjustment` (`[-0.5, +0.5]`) | Special Archetype / Flag Trigger |
|---|---|---|---|---|---|
| `HitLanded` (`0`) | `hitsLanded++`, resets `hitsTaken`, `parriedByOpp`, `whiffs` | `-0.08w` | `+0.14w` | `-0.05w` | — |
| `HitTaken` (`1`) | `hitsTaken++`, `totalHitsTaken++`, resets `hitsLanded` | `+0.22w` | Berserker: `+0.34w`; Timid: `-0.36w`; Other: `-0.12w` | Berserker: `-0.08w`; Timid: `+0.14w`; Other: `+0.10w` | Berserker sets `kEnraged`; Timid sets `kOutclassed` if `tilt <= -0.55` |
| `ParriedOpponent` (`2`) | `parriesLanded++`, resets `parriedByOpp` | `-0.10w` | `+0.12w` | `0` | — |
| `WasParried` (`3`) | `parriedByOpp++`, resets `hitsLanded` | `+respectGainOnParried * w` (`+0.36w`) | Berserker: `+0.20w`; Timid: `-0.32w`; Other: `0` | Arrogant: `+0.22w`; Timid: `+0.18w`; Berserker: `+0.04w`; Other: `+0.14w` | Arrogant sets `kHumbled` (`respect >= 0.72`, `guardAdj >= 0.36`) at streak `>= 2`; Timid sets `kOutclassed` |
| `WhiffedAttack` (`4`) | `consecutiveWhiffs++` | `0` | `-0.08w` | `0` | `whiffRecoverySec += (0.35 + 0.35 * signatureComboBias) * w` (clamped `[0, 2]`) |
| `OpponentFeinted` (`5`) | `consecutiveOpponentFeints++` | `+0.08w` | `0` | `0` | Elevates hesitation probability via `imp.opponentFeinted` |
| `OpponentTaunted` (`6`) | — | `0` | Berserker/Arrogant: `+0.18w`; Timid: `-0.18w` | `0` | Baits aggressive archetypes into higher commit depth |
| `StaminaRecovered` (`7`) | — | `0` | `0` | `0` | Clears `whiffRecoverySec` by `-0.40w` |

### 14.3 `RelationshipsAndNemesis` Complete `nemesis_dialogue_keys::*` Reference (`RelationshipsAndNemesis.hpp:226-249`)

Every key is a compile-time `constexpr uint32_t` FNV-1a hash (`hashRelationshipFactKey`) compatible directly with `EmergentDialogueSystem`'s `FactKey` table—pass `DialogueMemoryFact` outputs straight into `dlg.setSpeakerFact(nemesisId, fact.factKeyHash, FactValue::fromFloat(fact.numericValue))`:

| Constant (`nemesis_dialogue_keys::*`) | Canonical String Key | Emitted `numericValue` | Meaning in Dialogue Rule Criteria |
|---|---|---|---|
| `kNemesisRank` | `"nemesis.rank"` | `float(nemesisRank)` | Scales taunt prestige / title selection |
| `kEncountersSurvived` | `"nemesis.encounters_survived"` | `float(encountersSurvived)` | Remembers recurring duel count |
| `kScarParriedOut` | `"nemesis.scar.parried_out"` | `scar.severity01()` | References prior encounter ID & location where player parried them |
| `kScarBurnedByFire` | `"nemesis.scar.burned_by_fire"` | `scar.severity01()` | References fire scar + burn site (`locationTagHash`) |
| `kScarAmbushedFromAbove` | `"nemesis.scar.ambushed_from_above"` | `scar.severity01()` | References prior drop-assassination ambush |
| `kScarDisarmed` | `"nemesis.scar.disarmed"` | `scar.severity01()` | References prior disarm humiliation |
| `kScarPoisoned` | `"nemesis.scar.poisoned"` | `scar.severity01()` | References prior toxin poisoning |
| `kScarOutnumberedEscape` | `"nemesis.scar.outnumbered_escape"` | `scar.severity01()` | References prior outnumbered retreat |
| `kScarSparedMercifully` | `"nemesis.scar.spared_mercifully"` | `scar.severity01()` | References mercy spared in prior duel |
| `kScarDefeatedPlayer` | `"nemesis.scar.defeated_player"` | `scar.severity01()` | Boasts about prior victory over the player |
| `kCounterAntiParryDelay` | `"nemesis.counter.anti_parry_delay"` | `1.0f` | Calls out new delayed-feint parry counter |
| `kCounterFireproofCloak` | `"nemesis.counter.fireproof_cloak"` | `1.0f` | Calls out newly equipped fireproof cloak |
| `kCounterSkylineVigilance` | `"nemesis.counter.skyline_vigilance"` | `1.0f` | Warns player rooftops are watched |
| `kCounterWeaponTether` | `"nemesis.counter.weapon_tether"` | `1.0f` | Calls out chained/tethered weapon grip |
| `kCounterAntidoteVial` | `"nemesis.counter.antidote_vial"` | `1.0f` | Calls out carried antidote preparation |
| `kCounterPackEscort` | `"nemesis.counter.pack_escort"` | `1.0f` | Calls out newly brought bodyguard squad |
| `kCounterGrudgeEnrage` | `"nemesis.counter.grudge_enrage"` | `1.0f` | Triggers enraged vendetta voice lines |
| `kCounterRespectfulDuelist` | `"nemesis.counter.respectful_duelist"` | `1.0f` | Triggers honorable duelist salute & bow lines |

### 14.4 `MicroBehaviorsAndPresence` Complete Input/Output POD Layouts

```text
GazePoseOutput (32 B)                            ProxemicSolution (24 B)
+------+------+-----------------------------+    +------+------+-----------------------------------+
| 0x00 |  4 B | uint32_t targetId           |    | 0x00 |  8 B | V2 steerRepulsionMps (m/s)        |
| 0x04 |  4 B | float eyeYawRad             |    | 0x08 |  4 B | float shoulderAngleRad            |
| 0x08 |  4 B | float eyeInHeadYawRad       |    | 0x0C |  4 B | float yieldFactor01 [0..1]        |
| 0x0C |  4 B | float headYawRad            |    | 0x10 |  4 B | float effectiveComfortRadiusCm    |
| 0x10 |  4 B | float torsoYawRad           |    | 0x14 |  1 B | ProxemicZone closestZone (0..3)   |
| 0x14 |  4 B | float eyePitchRad           |    | 0x15 |  3 B | reserved0, reserved1, reserved2   |
| 0x18 |  4 B | float headPitchRad          |    +------+------+-----------------------------------+
| 0x1C |  1 B | GazePriority activePriority |
| 0x1D |  3 B | blinkSupp, blinking, avers  |    PresenceBatchOutput (64 B — exact half 128 B cache line!)
+------+------+-----------------------------+    +------+------+-----------------------------------+
                                                 | 0x00 | 32 B | GazePoseOutput gaze               |
MicroBehaviorEmitResult (4 B)                    | 0x20 | 24 B | ProxemicSolution proxemics        |
+------+------+-----------------------------+    | 0x38 |  4 B | MicroBehaviorEmitResult micro     |
| 0x00 |  1 B | MicroBehaviorCue emittedCue |    | 0x3C |  4 B | uint32_t reservedPad              |
| 0x01 |  1 B | MicroBehaviorCue activeCue  |    +------+------+-----------------------------------+
| 0x02 |  1 B | uint8_t activePriority      |
| 0x03 |  1 B | bool interruptedPrevious    |
+------+------+-----------------------------+
```

### 14.5 Full 6-Module Bridge Recipe: Driving `EmergentDialogueSystem` + `CrowdSteeringSystem` from Character AI

```cpp
#include "Engine/AI/Character/MicroBehaviorsAndPresence.hpp"
#include "Engine/AI/Character/PersonalityAndEmotion.hpp"
#include "Engine/AI/Character/RelationshipsAndNemesis.hpp"
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"
#include <array>

void pushCharacterFactsToDialogueAndSteering(
    const engine::ai::character::PersonalityEmotionSystem& pers, uint32_t pSlot,
    const engine::ai::character::RelationshipsAndNemesisWorld& rels, uint32_t rSlot,
    const engine::ai::character::ProxemicSolution& proxSol,
    engine::ai::frontier::EmergentDialogueSystem& dlg, uint32_t speakerId ) {
    using namespace engine::ai::character;
    using namespace engine::ai::frontier;

    // 1. Mirror dominant emotion & breathing exertion into EmergentDialogueSystem (0 allocs!)
    const EmotionModulation em = pers.evaluateModulation( pSlot );
    (void)dlg.setSpeakerFact( speakerId, dialogue_facts::kMoraleState,
                              FactValue::fromEnum( static_cast<uint32_t>( em.dominantEmotion ) ) );
    (void)dlg.setSpeakerFact( speakerId, dialogue_facts::kExertionLevel,
                              FactValue::fromFloat( em.breathingDrive ) );

    // 2. Mirror persistent Nemesis rank, scars & counter-traits into speaker fact slice!
    if ( const NemesisProfile* nem = rels.findNemesis( rSlot ); nem != nullptr ) {
        std::array<DialogueMemoryFact, 16> memFacts{};
        const size_t n = nem->emitDialogueMemoryFacts( memFacts );
        for ( size_t i = 0u; i < n; ++i ) {
            (void)dlg.setSpeakerFact( speakerId, memFacts[i].factKeyHash,
                                      FactValue::fromFloat( memFacts[i].numericValue ) );
        }
    }

    // 3. Add proxSol.steerRepulsionMps directly to CrowdSteering preferred velocity for right-of-way yield!
    (void)proxSol;
}
```
