# OrraMetal Preset Pack — Gameplay, Audio Spaces, AI/Anim/Rigging & Core Tech

> **Scope:** Authoritative designer & engineering guide for the **65 curated presets** under `OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/**` (**256 strict partial deep-JSON overlays** across **99 live `Engine/Config/**` schemas**, **1,674 validated leaf keys**) and the pure-C++20 studio CLI [`Tools/orra presets`](../../../../Tools/orra) (implemented in [`PresetCatalogEngine.hpp`](../../Core/PresetCatalogEngine.hpp) and [`OrraCli.mm`](../../CLI/OrraCli.mm)).
>
> **Zero-Fuss Integration:** Every preset directory works out of the box via `ORRA_CONFIG_OVERRIDES=dir1:dir2:...` (zero C++ code) or via 1-line C++20 `engine::core::PresetLibrary::applyStack({...});` with atomic rollback on error. Every manifest and overlay passes strict RFC 8259 duplicate-key rejection, 1-to-1 base config resolution, exact JSON value-kind parity (`bool` strictly distinct from `int`), and live C++20 `T::fromConfig()` range & invariant auditing.

---

## Table of Contents

1. [Preset Pack Architecture & 5-Domain Summary](#1-preset-pack-architecture--5-domain-summary)
2. [Interactive Selection Decision Trees (Mermaid)](#2-interactive-selection-decision-trees-mermaid)
   - [2.1 Combat & Abilities Selector](#21-combat--abilities-selector)
   - [2.2 Audio Acoustic Spaces & Mastering Selector](#22-audio-acoustic-spaces--mastering-selector)
   - [2.3 AI Tactics, Navigation, Animation & Rigging Selector](#23-ai-tactics-navigation-animation--rigging-selector)
   - [2.4 Core, Streaming, Networking, VFX & Accessibility Selector](#24-core-streaming-networking-vfx--accessibility-selector)
3. [`Tools/orra presets` Studio CLI Playbook](#3-toolsorra-presets-studio-cli-playbook)
4. [Curated Multi-Layer Stacking Recipes](#4-curated-multi-layer-stacking-recipes)
5. [Complete 65-Preset Master Catalog](#5-complete-65-preset-master-catalog)
   - [5.1 Combat & Abilities (12 Presets)](#51-combat--abilities-12-presets)
   - [5.2 Audio Acoustic Spaces & Mastering (14 Presets)](#52-audio-acoustic-spaces--mastering-14-presets)
   - [5.3 AI, Senses & Tactical Coordination (12 Presets)](#53-ai-senses--tactical-coordination-12-presets)
   - [5.4 Navigation, Animation & Rigging (13 Presets)](#54-navigation-animation--rigging-13-presets)
   - [5.5 Core, Streaming, Networking, VFX, Tooling & Accessibility (14 Presets)](#55-core-streaming-networking-vfx-tooling--accessibility-14-presets)

---

## 1. Preset Pack Architecture & 5-Domain Summary

| Domain Group | Presets | Primary Stack Layer | Focus Areas |
| --- | ---: | --- | --- |
| `CombatAndAbilities/` | 12 | Layer 2 (Genre) & Layer 4 (Inspector) | Lethal Bushido, Parry Duels, Arcade Cancels, Heavy Poise, Aerial Juggle, Weakpoint Hunt, Status Synergy, 48-Part Colossus, Hitbox Dojo, Cinematic Hitstop, Symmetric Arena, Swarm Defense |
| `AudioAcousticSpaces/` | 14 | Layer 5 (Subsystem) | Closet, Tavern, Marble Palace, Cavern, Meadow, Alley Flutter, Subway Resonance, Underwater, Stealth Whisper, Cinema -24 LUFS, Late-Night Mix, Boss Roar Synth, 32K HW RT, Rain/Metal Foley |
| `AiAndTactics/` | 12 | Layer 5 (Subsystem) | Scent/Hearing Predator, Pack Flankers, Fast-Flee Scavengers, Habit Boss, 4K Arena Bench, 40-Member Squads, 512-Node MCTS, FP16 GRU Neural, 20K Gossip Village, High-Tension Pacing, Blind Stalker, Elevated Vigilance |
| `NavAnimAndRigging/` | 13 | Layer 5 (Subsystem) & Layer 4 (Workbench) | Tight Dungeons, 256x256 Plains HPA*, Parkour Metropolis, Zero-G 3D SVO, Ballet Soft Landings, Heavy Brute, Hyper-Snappy Combat Anim, 96-AU Hero Face, 60 fps Lean Crowd, 768-Bone Winged Boss, 2,048 Anim Batch, 12-Weight QEM LOD, Character Workbench |
| `CoreStreamingNetAndAccessibility/` | 14 | Layer 1 (Hardware), Layer 4 (Debug/Replay), Layer 5 (Net/VFX/A11y) | Cold 8 TB NVMe ORGT, ASTC/NTC Lean VRAM, M5 Max 18-Core Zero-Spin, 60 Hz Server Auth, GGPO LAN Co-Op, Speedrun Bisector, Ironman HMAC, High-Contrast Large UI, One-Handed Hold-Toggle, Deuteranopia UI, 8 kHz Esports Input, 512K VFX, Node-Graph Debugger, Warm PSO Archive |
| **Total** | **65** | **Layers 1, 2, 4 & 5** | **256 overlays across 99 distinct live engine configs (1,674 validated leaf keys)** |

---

## 2. Interactive Selection Decision Trees (Mermaid)

### 2.1 Combat & Abilities Selector

```mermaid
flowchart TD
    CStart["Choose Combat & Ability Ruleset"] --> CQ1{"Primary Combat Philosophy?"}

    CQ1 -->|"Precision Steel / High Stakes"| CQSteel{"Lethality vs Posture Rhythm?"}
    CQSteel -->|"Single Clean Cut Kills"| C1["CombatAndAbilities/OneHitLethal_Bushido"]
    CQSteel -->|"Rhythmic Deflect & Deathblow"| C2["CombatAndAbilities/ParryFocused_SekiroDuel"]
    CQSteel -->|"Fair 1v1 Zero-Magnetism Esports"| C11["CombatAndAbilities/DuelArena_SymmetricRules"]

    CQ1 -->|"Momentum / Stylish Action"| CQAct{"Grounded vs Aerial vs Horde?"}
    CQAct -->|"Hyper-Fast Cancel Chains"| C3["CombatAndAbilities/RelentlessArcade_FastCancel"]
    CQAct -->|"Air Juggles & 480 cm Warps"| C5["CombatAndAbilities/AerialCharacterAction_WideWindow"]
    CQAct -->|"128-Hit Multi-Target Cleave"| C12["CombatAndAbilities/SwarmDefense_MultiTarget"]

    CQ1 -->|"Heavy Weight & Impact"| CQHeavy{"Weapon Weight vs Freeze-Frame?"}
    CQHeavy -->|"Towering Poise & Hyper-Armor"| C4["CombatAndAbilities/HeavyGreatsword_HighPoise"]
    CQHeavy -->|"Dramatic Hitstop & Camera Trauma"| C10["CombatAndAbilities/CinematicHitstop_HeavyImpact"]

    CQ1 -->|"Systems / Bosses / Debugging"| CQSys{"Specialized Encounter Need?"}
    CQSys -->|"4.2x Weakpoint Sniper Hunt"| C6["CombatAndAbilities/TacticalWeakpoint_SniperHunt"]
    CQSys -->|"64-Effect Elemental Status Combos"| C7["CombatAndAbilities/StatusSynergy_DeepBuffs"]
    CQSys -->|"48-Part Breakable Titan Boss"| C8["CombatAndAbilities/ColossusBoss_48PartBreak"]
    CQSys -->|"1,800-Frame Hitbox Lab (Layer 4)"| C9["CombatAndAbilities/TrainingDojo_FullHitboxInspector"]
```

### 2.2 Audio Acoustic Spaces & Mastering Selector

```mermaid
flowchart TD
    AStart["Choose Audio Space, Mix or Synthesis Preset"] --> AQ1{"Acoustic Space vs Mix/Synthesis?"}

    AQ1 -->|"Physical Environment Space"| AQSpace{"Interior, Exterior or Medium?"}
    AQSpace -->|"Tiny Damped Room (14 m3)"| A1["AudioAcousticSpaces/TinyCloset_DryTight"]
    AQSpace -->|"Warm Timber Hall (320 m3)"| A2["AudioAcousticSpaces/WoodenTavern_WarmEarly"]
    AQSpace -->|"Reflective Stone Palace (4.5 s Tail)"| A3["AudioAcousticSpaces/MarblePalace_LongReverb"]
    AQSpace -->|"Vast Limestone Cavern (6.0 s Tail)"| A4["AudioAcousticSpaces/UndergroundCavern_HugeTail"]
    AQSpace -->|"Open Field / Zero Ceiling"| A5["AudioAcousticSpaces/OpenMeadow_ZeroCeiling"]
    AQSpace -->|"Urban Canyon Slapback Echo"| A6["AudioAcousticSpaces/DenseCityAlley_FlutterEcho"]
    AQSpace -->|"Steel Transit Bore Resonance"| A7["AudioAcousticSpaces/SubwayTunnel_MetalResonance"]
    AQSpace -->|"Submerged / Bubble Foley"| A8["AudioAcousticSpaces/Underwater_MuffledLowPass"]

    AQ1 -->|"Dynamic Range & Mix Curve"| AQMix{"Listening Scenario?"}
    AQMix -->|"Hyper-Sensitive Stealth Footsteps"| A9["AudioAcousticSpaces/WhisperQuiet_StealthMix"]
    AQMix -->|"Theatrical -24 LUFS Wide Range"| A10["AudioAcousticSpaces/CinemaWideDynamicRange"]
    AQMix -->|"Late-Night Apartment / Laptop"| A11["AudioAcousticSpaces/LateNight_CompressedMix"]

    AQ1 -->|"Synthesis & High-End Hardware"| AQSyn{"Specialized Audio Engine?"}
    AQSyn -->|"52 Hz 6-Formant Boss Roar"| A12["AudioAcousticSpaces/CreatureBoss_LowFormantRoar"]
    AQSyn -->|"32,768-Ray M5 Max HW RT Showcase"| A13["AudioAcousticSpaces/HwRtAcoustics_Ultra32KRays"]
    AQSyn -->|"64-Voice Raindrops & Steel Whistle"| A14["AudioAcousticSpaces/ProceduralFoley_RainAndMetal"]
```

### 2.3 AI Tactics, Navigation, Animation & Rigging Selector

```mermaid
flowchart TD
    NStart["Choose AI, Navigation, Animation & Rigging"] --> NQ1{"Target Discipline?"}

    NQ1 -->|"AI Senses & Ecology"| AIQ1{"Predator, Stealth or Living World?"}
    AIQ1 -->|"Scent Plumes & Hearing Hunter"| AI1["AiAndTactics/StealthPredator_SmellAndHearing"]
    AIQ1 -->|"Blind Echolocation & Seismic"| AI11["AiAndTactics/AcousticOnly_BlindStalker"]
    AIQ1 -->|"All 5 Senses High-Alert Garrison"| AI12["AiAndTactics/AllSenses_ElevatedVigilance"]
    AIQ1 -->|"20K Inhabitants & Rumor Web"| AI9["AiAndTactics/GossipVillage_HighSocialMemory"]
    AIQ1 -->|"Relentless Horror Tension Director"| AI10["AiAndTactics/DynamicPacing_HighTension"]

    NQ1 -->|"AI Combat Tactics & Scale"| AIQ2{"Squad, Boss or Deep Search?"}
    AIQ2 -->|"Aggressive Envelopment Tokens"| AI2["AiAndTactics/PackFlankers_AggressiveTokens"]
    AIQ2 -->|"Fast Morale Break & Panic Flee"| AI3["AiAndTactics/CowardlyScavengers_FastFlee"]
    AIQ2 -->|"Fast Habit-Learning Rival Boss"| AI4["AiAndTactics/BossDuelist_AdaptiveHabit"]
    AIQ2 -->|"40-Member Battalion Formation"| AI6["AiAndTactics/DenseSquad_40Members"]
    AIQ2 -->|"512-Node 6-Ply Tactical MCTS"| AI7["AiAndTactics/DeepLookahead_512Node_MCTS"]
    AIQ2 -->|"256-Wide FP16 Neural GRU"| AI8["AiAndTactics/HighCapacity_NeuralGRU"]
    AIQ2 -->|"4,096-Encounter Headless CI Bench"| AI5["AiAndTactics/ArenaTournament_MaxThroughput"]

    NQ1 -->|"Navigation Topology"| NAVQ{"World Geometry?"}
    NAVQ -->|"Narrow Dungeons & Catacombs"| NV1["NavAnimAndRigging/TightDungeon_NarrowCorridors"]
    NAVQ -->|"Open Plains 256x256 HPA*"| NV2["NavAnimAndRigging/OpenPlains_LongRangeHPA"]
    NAVQ -->|"Vertical Rooftop Parkour Links"| NV3["NavAnimAndRigging/VerticalMetropolis_ParkourLinks"]
    NAVQ -->|"Zero-G / 3D Space Station SVO"| NV4["NavAnimAndRigging/ZeroG_3D_SpaceStation_SVO"]

    NQ1 -->|"Animation & Rigging"| ANQ{"Character Archetype or Budget?"}
    ANQ -->|"Ballet Carriage & Soft Landings"| AN5["NavAnimAndRigging/BalletGrace_SoftLandings"]
    ANQ -->|"Heavy Grounded Brute Weight"| AN6["NavAnimAndRigging/HeavyBrute_GroundedWeight"]
    ANQ -->|"30 ms Ultra-Snappy Combat Anim"| AN7["NavAnimAndRigging/HyperSnappy_CombatAnim"]
    ANQ -->|"96-AU Close-Up Hero Face"| AN8["NavAnimAndRigging/FacialPerformance_CloseUpHero"]
    ANQ -->|"60 fps 4-Weight Lean Crowd"| AN9["NavAnimAndRigging/Crowd60FPS_UltraLeanRig"]
    ANQ -->|"768-Bone Quadruped / Winged Boss"| AN10["NavAnimAndRigging/QuadrupedBoss_WingedRig"]
    ANQ -->|"2,048-Actor Batched Crowd Anim"| AN11["NavAnimAndRigging/MassiveCrowd_2048AnimBatch"]
    ANQ -->|"12-Weight Seam-Locked QEM LOD"| AN12["NavAnimAndRigging/HighDetail_QemAutoLod_12Weights"]
    ANQ -->|"Blocking & Wireframe Workbench (L4)"| AN13["NavAnimAndRigging/FastPrototyping_CharacterWorkbench"]
```

### 2.4 Core, Streaming, Networking, VFX & Accessibility Selector

```mermaid
flowchart TD
    TStart["Choose Core, Streaming, Net, VFX or Accessibility"] --> TQ1{"System Layer?"}

    TQ1 -->|"Layer 1: Hardware & Streaming"| TQH{"Storage / Memory / CPU Goal?"}
    TQH -->|"Cold 8 TB NVMe Direct ORGT"| T1["CoreStreamingNetAndAccessibility/Cold8TB_NvmeDirect_ORGT"]
    TQH -->|"64 MiB ASTC/NTC Lean VRAM"| T2["CoreStreamingNetAndAccessibility/Astc4x4_UltraLeanVram"]
    TQH -->|"M5 Max 18-Core Zero-Spin Jobs"| T3["CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin"]
    TQH -->|"Zero-Stall Pre-Warmed Metal PSOs"| T14["CoreStreamingNetAndAccessibility/ZeroStall_WarmPsoArchive"]

    TQ1 -->|"Networking & Persistence"| TQN{"Multiplayer or Save Policy?"}
    TQN -->|"60 Hz Dedicated Server + Lag Comp"| T4["CoreStreamingNetAndAccessibility/ServerAuthoritative_Competitive60Hz"]
    TQN -->|"1-Frame Delay LAN / Co-Op GGPO"| T5["CoreStreamingNetAndAccessibility/CoopLan_LowDelay_GGPO"]
    TQN -->|"Speedrun Replay & 64-Probe Bisector"| T6["CoreStreamingNetAndAccessibility/Speedrun_FrameExactReplay"]
    TQN -->|"Ironman Hardware SHA-256 HMAC"| T7["CoreStreamingNetAndAccessibility/Ironman_StrictHmac_AntiTamper"]

    TQ1 -->|"Accessibility (Drop-In Layer 5)"| TQA{"Player Accessibility Need?"}
    TQA -->|"High-Contrast 150% Large UI"| T8["CoreStreamingNetAndAccessibility/Accessibility_HighContrast_LargeUI"]
    TQA -->|"One-Handed Hold-Toggle & Assist"| T9["CoreStreamingNetAndAccessibility/Accessibility_OneHanded_HoldToggle"]
    TQA -->|"Deuteranopia Colorblind-Safe UI"| T10["CoreStreamingNetAndAccessibility/Accessibility_Deuteranopia_UI"]

    TQ1 -->|"Input, VFX & Live Graph Debug"| TQI{"Specialized Tech?"}
    TQI -->|"8 kHz Esports Zero-Deadzone Input"| T11["CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone"]
    TQI -->|"512K GPU Particles & 1080p WBOIT"| T12["CoreStreamingNetAndAccessibility/ExplosiveVfx_512K_Particles"]
    TQI -->|"Node-Graph Breakpoints & Remote (L4)"| T13["CoreStreamingNetAndAccessibility/NodeGraph_LiveDebugger_Attached"]
```

---

## 3. `Tools/orra presets` Studio CLI Playbook

`Tools/orra presets` (backed by pure C++20 [`PresetCatalogEngine.hpp`](../../Core/PresetCatalogEngine.hpp) via [`OrraCli.mm`](../../CLI/OrraCli.mm), zero Python) works across the entire `OrraMetal/Engine/Presets/**` library (Performance, Genre, LookDev, Authoring, Subsystems, Catalog bundles, and all Preset Packs).

### Command Reference

| Command | Flags | Purpose |
| --- | --- | --- |
| `list` | `--category X`, `--domain Y`, `--tag Z`, `--search SUBSTR`, `--json` | Recursively discover, filter, and group every `preset_manifest.json` under `OrraMetal/Engine/Presets/`. |
| `inspect <preset_id>` | `--json` | Display manifest metadata, tradeoffs, and exact `key: base_value -> preset_value` diffs per module. Accepts full IDs or unique trailing names (e.g. `ParryFocused_SekiroDuel`). |
| `stack <id1> <id2> [...]` | `--export-env`, `--export-cpp`, `--check-conflicts`, `--json` | Deep-merge an ordered preset stack, detect & show every multi-layer key overlap with its exact **precedence winner**, and export paste-ready `ORRA_CONFIG_OVERRIDES=...` & C++20 `PresetLibrary::applyStack({...});`. |
| `validate` | `--path SUBDIR`, `--verbose`, `--json` | Strict RFC 8259 JSON parser with duplicate-key & non-finite rejection, 1-to-1 base config resolution, `schema_version` match, `overridden_modules` disk parity, recursive key-tree subset check, and exact JSON value-kind parity (`bool` != `int` != `float`). Exits `1` on ANY error. |

### 3.1 Discover & Filter (`list`)

```bash
Tools/orra presets list --domain CombatAndAbilities
Tools/orra presets list --tag accessibility
Tools/orra presets search "reverb" --json
```

Sample output:

```text
OrraMetal Presets Catalog — 12 matched (of 300 total)

=== Packs / GameplayAudioAndTech / CombatAndAbilities (12) ===
  ID                                                                              Lyr  Mods  Title
  ------------------------------------------------------------------------------  ---  ----  ------------------------------------------
  Packs/GameplayAudioAndTech/CombatAndAbilities/AerialCharacterAction_WideWindow  L2      4  Aerial Character Action — Wide Juggle & Warp Windows
  Packs/GameplayAudioAndTech/CombatAndAbilities/CinematicHitstop_HeavyImpact      L2      4  Cinematic Hitstop — Visceral Freeze-Frame & Camera Trauma
  Packs/GameplayAudioAndTech/CombatAndAbilities/ColossusBoss_48PartBreak          L2      4  Colossus Boss — 48-Part Breakable Titan Armor
  Packs/GameplayAudioAndTech/CombatAndAbilities/DuelArena_SymmetricRules          L2      4  Duel Arena — Symmetric 120 Hz Tournament Ruleset
  Packs/GameplayAudioAndTech/CombatAndAbilities/HeavyGreatsword_HighPoise         L2      4  Heavy Greatsword — Towering Poise & Hyper-Armor
  Packs/GameplayAudioAndTech/CombatAndAbilities/OneHitLethal_Bushido              L2      4  One-Hit Lethal — Bushido Steel Realism
  Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel           L2      4  Parry-Focused — Rhythmic Posture Duel
  Packs/GameplayAudioAndTech/CombatAndAbilities/RelentlessArcade_FastCancel       L2      4  Relentless Arcade — High-Speed Cancel Chains
  Packs/GameplayAudioAndTech/CombatAndAbilities/StatusSynergy_DeepBuffs           L2      3  Status Synergy — Deep Elemental & Buff Combos
  Packs/GameplayAudioAndTech/CombatAndAbilities/SwarmDefense_MultiTarget          L2      4  Swarm Defense — 128-Hit Multi-Target Cleave
  Packs/GameplayAudioAndTech/CombatAndAbilities/TacticalWeakpoint_SniperHunt      L2      4  Tactical Weakpoint — Precision Part-Break Hunt
  Packs/GameplayAudioAndTech/CombatAndAbilities/TrainingDojo_FullHitboxInspector  L4      3  Training Dojo — 1,800-Frame Hitbox & Frame-Data Inspector
```

### 3.2 Inspect Base-to-Preset Deltas (`inspect`)

```bash
Tools/orra presets inspect Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel
# Shorthand works whenever the trailing preset name is unique:
Tools/orra presets inspect ParryFocused_SekiroDuel
```

Sample output:

```text
Preset:   Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel
Title:    Parry-Focused — Rhythmic Posture Duel
Category: Packs | Domain: CombatAndAbilities | Layer: 2 (Genre / Gameplay)
Summary:  Deflect-first rhythmic steel dueling: crisp 75 ms perfect deflects, 2.25x deflect posture transfer, 0.15x guard-hold posture regen penalty, 3.4x riposte deathblows, amplified clash sparks, and locked 120 Hz combat/physics/IK timing.
Tags:     combat, parry, deflect, posture, duel, sekiro, 120hz
Tradeoffs:
  cpu_impact    : low (+0.4 ms for 120 Hz combat/IK and 16-substep blade sweeps)
  gpu_impact    : negligible
  memory_impact : negligible
  notes         : Rewards rhythmic timed deflects over passive blocking or health-bar trading.
Path:     OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel

Overridden Modules (4 files, 28 leaf keys, 25 changed from base):

  [Combat/action_timeline_config.json]
    nominal_fps                             : 60 -> 120
    default_sweep_substeps                  : 8 -> 16
    default_input_buffer_sec                : 0.16 -> 0.15
    default_hit_confirm_cancel_bonus_frames : 2.0 -> 3.0
    max_buffered_inputs                     : 8 -> 12

  [Combat/damage_model_config.json]
    solver.default_global_damage_scale                       : 1.0 -> 0.85
    solver.perfect_deflect_window_sec                        : 0.055 -> 0.075
    solver.timed_parry_window_sec                            : 0.125 -> 0.165
    stylization_presets.cinematic_action.hitstop_scale       : 1.65 -> 1.45
    stylization_presets.cinematic_action.parry_spark_yield   : 1.9 -> 2.8
    stylization_presets.cinematic_action.parry_arc_shockwave : 1.6 -> 2.2

  [Combat/posture_and_clash_config.json]
    default_max_posture            : 100.0 -> 120.0
    default_max_poise              : 60.0 -> 55.0
    base_posture_regen_per_sec     : 14.0 -> 16.0
    posture_regen_delay_sec        : 0.85 -> 1.15
    guard_hold_regen_scale         : 0.35 -> 0.15
    perfect_deflect_window_sec     : 0.055 -> 0.075
    timed_parry_window_sec         : 0.125 -> 0.165
    clash_simultaneity_window_sec  : 0.065 -> 0.085
    guard_break_stagger_sec        : 1.65 -> 2.1
    riposte_window_sec             : 1.4 -> 1.85
    riposte_damage_multiplier      : 2.4 -> 3.4
    deflect_posture_transfer_scale : 1.35 -> 2.25
    hitstop_min_time_scale         : 0.04 -> 0.03
    hitstop_max_duration_sec       : 0.22 -> 0.18

  [Core/system_scheduler_config.json]
    input_combat_hz  : 120 -> 120  (pinned to base)
    rigid_physics_hz : 120 -> 120  (pinned to base)
    animation_ik_hz  : 120 -> 120  (pinned to base)
```

### 3.3 Deep-Merge Stack, Detect Conflicts & Export (`stack`)

```bash
Tools/orra presets stack \
  Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin \
  Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel \
  Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal \
  Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit \
  Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone \
  --check-conflicts --export-env --export-cpp
```

Sample output:

```text
=== OrraMetal Preset Stack (5 layers, ascending precedence) ===
  [1] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin  (Layer 1: Performance / Hardware, 4 modules)
  [2] Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel  (Layer 2: Genre / Gameplay, 4 modules)
  [3] Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal  (Layer 5: Subsystem Override, 4 modules)
  [4] Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit  (Layer 5: Subsystem Override, 4 modules)
  [5] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone  (Layer 5: Subsystem Override, 3 modules)

Merged Result: 17 unique config modules, 101 effective leaf overrides, 3 multi-layer key overlaps.

--- Multi-Layer Overrides / Conflict Resolution (Rightmost Layer Wins) ---
  [SAME-VALUE OVERLAP] Core/system_scheduler_config.json :: animation_ik_hz  (base=120)
      chain  : [1] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin=120 -> [2] Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel=120
      WINNER : [2] Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel = 120
  [OVERRIDE CONFLICT] Core/system_scheduler_config.json :: input_combat_hz  (base=120)
      chain  : [1] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin=120 -> [2] Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel=120 -> [5] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone=240
      WINNER : [5] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone = 240
  [SAME-VALUE OVERLAP] Core/system_scheduler_config.json :: rigid_physics_hz  (base=120)
      chain  : [1] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin=120 -> [2] Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel=120 -> [5] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone=120
      WINNER : [5] Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone = 120

--- CLI Export (Zero C++ Code) ---
ORRA_CONFIG_OVERRIDES=OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin:OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel:OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal:OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit:OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone

--- C++20 One-Liner ---
engine::core::PresetLibrary::applyStack({"Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin", "Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel", "Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal", "Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit", "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone"});
```

### 3.4 Strict Validation Gate (`validate`)

```bash
# Validate only this pack:
Tools/orra presets validate --path Packs/GameplayAudioAndTech

# Validate the ENTIRE OrraMetal/Engine/Presets/ tree (for CI):
Tools/orra presets validate
```

Sample output:

```text
=== OrraMetal Preset Validator (OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech) ===
Presets validated:  65
Overlays validated: 256
Leaf keys verified: 1674
Errors:             0
PASS — 100% strict RFC 8259 JSON, 1-to-1 base schemas, exact key-tree subset & value-kind parity.
```

---

## 4. Curated Multi-Layer Stacking Recipes

### Recipe A: Rain-Slicked Sekiro Boss Duel (M5 Max + Parry + Adaptive Boss + Rain/Metal Foley)

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin:\
OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ZeroStall_WarmPsoArchive:\
OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel:\
OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit:\
OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal:\
OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/NavAnimAndRigging/HyperSnappy_CombatAnim
```

```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin",
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ZeroStall_WarmPsoArchive",
    "Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel",
    "Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit",
    "Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal",
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/HyperSnappy_CombatAnim",
});
```

### Recipe B: Subterranean Horror Stealth (Blind Stalker + Cavern Acoustics + Whisper Mix + High Tension)

```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/TightDungeon_NarrowCorridors",
    "Packs/GameplayAudioAndTech/AiAndTactics/AcousticOnly_BlindStalker",
    "Packs/GameplayAudioAndTech/AiAndTactics/DynamicPacing_HighTension",
    "Packs/GameplayAudioAndTech/AudioAcousticSpaces/UndergroundCavern_HugeTail",
    "Packs/GameplayAudioAndTech/AudioAcousticSpaces/WhisperQuiet_StealthMix",
});
```

### Recipe C: Massive Open-World Siege (Cold 8 TB NVMe + 2,048 Anim Batch + 40-Member Squads + 512K VFX)

```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Cold8TB_NvmeDirect_ORGT",
    "Packs/GameplayAudioAndTech/CombatAndAbilities/SwarmDefense_MultiTarget",
    "Packs/GameplayAudioAndTech/AiAndTactics/DenseSquad_40Members",
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/OpenPlains_LongRangeHPA",
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/MassiveCrowd_2048AnimBatch",
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ExplosiveVfx_512K_Particles",
});
```

### Recipe D: Accessible Hero Character Blocking Studio (Ballet Grace + Hero Face + Workbench + Deuteranopia Safe)

```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/BalletGrace_SoftLandings",
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/FacialPerformance_CloseUpHero",
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/HighDetail_QemAutoLod_12Weights",
    "Packs/GameplayAudioAndTech/NavAnimAndRigging/FastPrototyping_CharacterWorkbench",
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_Deuteranopia_UI",
});
```

### Recipe E: Competitive 1v1 LAN / Speedrun Verification (Symmetric Duel + 8 kHz Input + GGPO + Frame-Exact Replay)

```cpp
engine::core::PresetLibrary::applyStack({
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ZeroStall_WarmPsoArchive",
    "Packs/GameplayAudioAndTech/CombatAndAbilities/DuelArena_SymmetricRules",
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone",
    "Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/CoopLan_LowDelay_GGPO",
    "Packs/GameplayAudioAndTech/CombatAndAbilities/TrainingDojo_FullHitboxInspector",
});
```

---

## 5. Complete 65-Preset Master Catalog

### 5.1 Combat & Abilities (12 Presets)

Melee rulesets, lethal steel, posture/parry duels, aerial juggles, 48-part colossus bosses, deep status synergies, and frame-data inspection.

| # | Preset ID | Lyr | Modules | Summary | Resource Tradeoffs |
| ---: | --- | :---: | --- | --- | --- |
| 1 | `Packs/GameplayAudioAndTech/CombatAndAbilities/AerialCharacterAction_WideWindow` | L2 | `Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/posture_and_clash_config.json`<br>`Gameplay/ability_system_config.json` | Stylish aerial juggle and gap-closing combat: 480 cm warp reach, 68-degree vertical slope warping, 2.2x stride stretch, 250 ms buffer, generous 90 ms deflect / 210 ms parry windows, stylized launch impulse, and expanded 32-ability / 8-modifier slots. | CPU: low (+0.2 ms for extended warp & combo-branch lookups); GPU: negligible; Mem: negligible |
| 2 | `Packs/GameplayAudioAndTech/CombatAndAbilities/CinematicHitstop_HeavyImpact` | L2 | `Audio/dynamic_mix_and_music_config.json`<br>`Camera/camera_director_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/posture_and_clash_config.json` | Maximum tactile impact sell: deep 0.015x freeze-frame hitstop up to 340 ms, 1.9x ragdoll recoil, boosted parry spark yields & shockwaves, high-frequency camera trauma shake, and 22 dB HDR audio sidechain ducking on crushing blows. | CPU: negligible; GPU: negligible; Mem: negligible |
| 3 | `Packs/GameplayAudioAndTech/CombatAndAbilities/ColossusBoss_48PartBreak` | L2 | `Combat/combat_inspector_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/part_break_system_config.json`<br>`Combat/posture_and_clash_config.json` | Monumental multi-part boss encounter tuning: 48 individually destructible armor/limb/crest parts per assembly, 1,250 kg titan mass & 1.8 m base of support, 420 posture / 320 poise, 4.5x hyper-armor, 3.5 s guard-break punish windows, and 48-hurtbox inspector tracking. | CPU: low (+0.3 ms for 48-part hit/fracture propagation); GPU: negligible; Mem: low (~3 MiB for 128x48 part assemblies) |
| 4 | `Packs/GameplayAudioAndTech/CombatAndAbilities/DuelArena_SymmetricRules` | L2 | `Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/posture_and_clash_config.json`<br>`Core/system_scheduler_config.json` | Zero-magnetism competitive 1v1 combat calibration: tight 160 cm warp cap & 1.18x stride ceiling, deterministic 120 Hz combat/physics/IK cadence with 2-step catch-up ceiling, balanced 55 ms deflect / 120 ms parry timings, and clean 16-substep blade collision. | CPU: low (+0.3 ms for 120 Hz deterministic tick and 16-substep sweeps); GPU: negligible; Mem: negligible |
| 5 | `Packs/GameplayAudioAndTech/CombatAndAbilities/HeavyGreatsword_HighPoise` | L2 | `Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/part_break_system_config.json`<br>`Combat/posture_and_clash_config.json` | Deliberate heavy-weapon warfare: 145 poise pool, 3.8x hyper-armor trading multiplier, low 5.5 rad/s committed swing yaw, crushing 0.32 s heavy hitstop, 2.15x ragdoll recoil, and rapid armor-plating fracture with explosive part ejection. | CPU: negligible; GPU: negligible; Mem: negligible |
| 6 | `Packs/GameplayAudioAndTech/CombatAndAbilities/OneHitLethal_Bushido` | L2 | `Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/part_break_system_config.json`<br>`Combat/posture_and_clash_config.json` | Razor-thin lethal swordplay where clean cuts kill instantly: 42 J lethal trauma threshold, 3.25x global damage, amplified head/neck/chest hit zones, tight 48 ms deflects, 55-posture guard fragility, and 16-substep 120 Hz swept blade tracing. | CPU: low (+0.3 ms for 16-substep blade sweeps at 120 Hz); GPU: negligible; Mem: negligible |
| 7 | `Packs/GameplayAudioAndTech/CombatAndAbilities/ParryFocused_SekiroDuel` | L2 | `Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/posture_and_clash_config.json`<br>`Core/system_scheduler_config.json` | Deflect-first rhythmic steel dueling: crisp 75 ms perfect deflects, 2.25x deflect posture transfer, 0.15x guard-hold posture regen penalty, 3.4x riposte deathblows, amplified clash sparks, and locked 120 Hz combat/physics/IK timing. | CPU: low (+0.4 ms for 120 Hz combat/IK and 16-substep blade sweeps); GPU: negligible; Mem: negligible |
| 8 | `Packs/GameplayAudioAndTech/CombatAndAbilities/RelentlessArcade_FastCancel` | L2 | `Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/posture_and_clash_config.json`<br>`Gameplay/ability_system_config.json` | Ultra-snappy character-action cancel rhythm: 240 ms input buffering, +6-frame hit-confirm cancel bonus, 32 combo branches per move, 18 rad/s warp yaw, rapid posture/poise recovery, and brief crisp hitstop that never stalls chain momentum. | CPU: low (+0.2 ms for expanded combo branch & input buffer evaluation); GPU: negligible; Mem: negligible (< 1 MiB for 128-move timeline tables) |
| 9 | `Packs/GameplayAudioAndTech/CombatAndAbilities/StatusSynergy_DeepBuffs` | L2 | `Combat/combat_inspector_config.json`<br>`Gameplay/ability_system_config.json`<br>`Gameplay/gameplay_framework_config.json` | Build-crafting RPG & systemic elemental synergy: 64 active effects and 48 abilities per actor (12 modifiers/effect), 2,048 gameplay tags, 96 attributes, and supercharged Wet+Shock (2.85x), Oil+Fire (3.6x, +7.5 s burn), and Frost+Brittleness (2.15x) chains. | CPU: low (+0.2 ms for larger per-actor modifier stacks); GPU: negligible; Mem: low (~4 MiB for 2,048 gameplay tags & 64-effect actor tables) |
| 10 | `Packs/GameplayAudioAndTech/CombatAndAbilities/SwarmDefense_MultiTarget` | L2 | `Combat/action_timeline_config.json`<br>`Combat/part_break_system_config.json`<br>`Combat/posture_and_clash_config.json`<br>`Gameplay/ability_system_config.json` | Horde-defense & crowd-cleaving combat profile: 128 swept hits per step, 64 per-swing immunity entries, 1,024 breakable enemy assemblies, rapid 16 rad/s target-switching yaw, high posture/poise regen, minimal hitstop stall, and amplified AoE elemental synergy. | CPU: low-medium (scales cleanly via 32-item parallel part-break chunks); GPU: negligible; Mem: low (~3 MiB for 1,024 breakable assemblies & 128-hit buffers) |
| 11 | `Packs/GameplayAudioAndTech/CombatAndAbilities/TacticalWeakpoint_SniperHunt` | L2 | `Camera/camera_director_config.json`<br>`Combat/action_timeline_config.json`<br>`Combat/damage_model_config.json`<br>`Combat/part_break_system_config.json` | Precision weakpoint hunting: 4.2x weakpoint multiplier against 86% armored body plating, 32 breakable parts per target with high-velocity 5.5 m/s part detachment, 24-substep swept hit accuracy, and tight 85 mm over-the-shoulder aim framing. | CPU: low (+0.3 ms for 24-substep swept queries & 512 part assemblies); GPU: negligible; Mem: low (~2 MiB for 512x32 breakable part assemblies) |
| 12 | `Packs/GameplayAudioAndTech/CombatAndAbilities/TrainingDojo_FullHitboxInspector` | L4 | `Combat/action_timeline_config.json`<br>`Combat/combat_inspector_config.json`<br>`Telemetry/debug_draw_config.json` | Fighting-game & combat designer lab: 30-second (1,800-frame) CombatInspector history ring, 24 hitboxes / 32 hurtboxes / 24 status effects per frame, tight frame-advantage & DPS audit thresholds, 16-substep weapon arcs, and 4x DebugDraw geometry capacity. | CPU: low-medium (+0.6 ms for per-frame hitbox/hurtbox ring capture & debug draw); GPU: low (up to 131K debug wireframe lines); Mem: low-medium (~18 MiB for 1,800-frame inspector ring & 131K debug lines) |

### 5.2 Audio Acoustic Spaces & Mastering (14 Presets)

Physical acoustic room/exterior spaces (closet to subterranean cavern), underwater propagation, stealth/cinema/late-night mixes, creature vocal synth, 32K-ray HW RT acoustics, and storm/metal foley.

| # | Preset ID | Lyr | Modules | Summary | Resource Tradeoffs |
| ---: | --- | :---: | --- | --- | --- |
| 1 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/CinemaWideDynamicRange` | L5 | `Audio/audio_stream_decoder_config.json`<br>`Audio/dynamic_mix_and_music_config.json`<br>`Audio/hrtf_ambisonics_config.json`<br>`Audio/spatial_audio_engine_config.json` | Theatrical reference mastering mix: -24 LUFS dialogue calibration, expansive 54 dB HDR window (48-148 dB SPL), transparent -2.0 dBTP limiter ceiling, slow 1.4 s release, 64 physical / 256 total spatial voices, and 32 concurrent audio decode streams. | CPU: low-medium (64 physical spatial voices & 32 stream decoders); GPU: negligible; Mem: low (~8 MiB streaming SPSC ring buffers) |
| 2 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/CreatureBoss_LowFormantRoar` | L5 | `Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/audio_dsp_graph_config.json`<br>`Audio/dynamic_mix_and_music_config.json` | Monstrous physical vocal tract synthesis: deep 52 Hz fundamental pitch, 6 vocal formants, guttural 0.14 fatigue jitter & 0.72 aspiration turbulence, 0.98 lip radiation, heavy 2.8x DSP soft-clip growl, and dramatic 24 dB mix sidechain ducking when the titan bellows. | CPU: low (6-formant vocal tract filter bank); GPU: negligible; Mem: negligible |
| 3 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/DenseCityAlley_FlutterEcho` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/audio_dsp_graph_config.json`<br>`Audio/spatial_audio_engine_config.json` | Tight urban canyon acoustics: dense early slapback reflections (48 propagation / 96 RT taps at 0.65 ms minimum delta), 6-bounce parallel-wall flutter, 6-hop corner portal diffraction, and crisp 35-320 cm edge-diffraction probes. | CPU: medium (dense early-tap cluster & 6-hop street portals); GPU: medium (6,144 6-bounce RT rays); Mem: low (~6 MiB) |
| 4 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/HwRtAcoustics_Ultra32KRays` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/hrtf_ambisonics_config.json`<br>`Audio/spatial_audio_engine_config.json` | Maximum physical acoustic fidelity: 32,768 hardware ray-traced acoustic rays, 8 bounces, 128 emitters, 128 early taps, 32 diffraction probes, 4.0 s RIR (256 echogram bins), 1,024-partition FFT convolution, 64-tap 3rd-order HRTF, and 64 physical spatial voices. | CPU: high (1,024-partition convolution, 64 physical voices & 64-tap 3rd-order HRTF); GPU: high (32,768 8-bounce Metal RT acoustic rays); Mem: medium (~24 MiB echogram, IR & spatial voice buffers) |
| 5 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/LateNight_CompressedMix` | L5 | `Audio/audio_dsp_graph_config.json`<br>`Audio/dynamic_mix_and_music_config.json`<br>`Audio/spatial_audio_engine_config.json` | Apartment & laptop-speaker friendly midnight mix: -12 LUFS loudness target, compact 16 dB HDR dynamic window (74-112 dB), brisk 2.5 ms HDR attack & 280 ms release, strong 14 dB dialogue mid-ducking, and gentle -0.6 dBTP peak limiting so footsteps stay clear without waking neighbors. | CPU: negligible; GPU: negligible; Mem: negligible |
| 6 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/MarblePalace_LongReverb` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/audio_dsp_graph_config.json`<br>`Audio/spatial_audio_engine_config.json` | Opulent 4,800 m^3 polished marble hall: specular 0.11 surface absorption, spacious 28 ms predelay, 0.52 wet mix, 6-bounce 8,192-ray RT acoustics, 4.5 s partitioned convolution (864 partitions), bright dry palace air (0.35 humidity), and 16K DSP delay lines. | CPU: medium (864-partition convolution & 6-hop portal graph); GPU: medium (8,192 6-bounce RT rays); Mem: low-medium (~12 MiB IR & 16K DSP delay buffers) |
| 7 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/OpenMeadow_ZeroCeiling` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/spatial_audio_engine_config.json` | Unobstructed open-sky acoustics: 0.9999 sky absorption (zero overhead reflection), minimal 2-bounce ground/cliff slapback up to 220 m, 0.88 absorption & 0.05 wet mix, short 0.5 s dry IR, and wide-open free-field distance attenuation. | CPU: very low (2-bounce rays & 96-partition short IR); GPU: low (2,048 open-sky RT rays); Mem: very low (~2 MiB) |
| 8 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/ProceduralFoley_RainAndMetal` | L5 | `Audio/acoustic_propagation_config.json`<br>`Audio/dynamic_mix_and_music_config.json`<br>`Audio/procedural_foley_config.json`<br>`Audio/spatial_audio_engine_config.json` | Ultra-tactile physical foley synthesis: 64 Minnaert raindrop voices at 28 chirps/sec, high-Q (26.0) Strouhal blade-whistle aerodynamics, 1.85x metallic scrape asperity & boosted force gain, humid 0.85 storm propagation, and expanded 64-voice spatial headroom. | CPU: low-medium (64 Minnaert bubble/drop voices + aerodynamic blade synthesis); GPU: negligible; Mem: low |
| 9 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/SubwayTunnel_MetalResonance` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/audio_dsp_graph_config.json`<br>`Audio/spatial_audio_engine_config.json` | Long steel-and-concrete transit tunnel: 3,400 m^3 bore volume, 0.14 absorption, 7-bounce 180 m waveguide rays, 3.2 s resonant convolution IR (640 partitions), 24K DSP delay lines, and warm 1.85x metallic soft-clip harmonic saturation. | CPU: medium (640-partition convolution & 7-bounce propagation); GPU: medium (6,144 7-bounce RT rays); Mem: low-medium (~10 MiB IR & 24K delay buffers) |
| 10 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/TinyCloset_DryTight` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/spatial_audio_engine_config.json` | Claustrophobic 14 m^3 damped space: 0.78 wall absorption, 2 ms predelay, minimal 0.08 wet mix, tight 0.55 s max RT60, compact 0.35 s convolution IR (64 partitions), and crisp near-field binaural localization with zero wash. | CPU: very low (64-partition short convolution & 2-bounce propagation); GPU: very low (1,024 short-range RT rays); Mem: very low (< 2 MiB IR buffers) |
| 11 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/UndergroundCavern_HugeTail` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/audio_dsp_graph_config.json`<br>`Audio/spatial_audio_engine_config.json` | Vast damp limestone cavern: 24,000 m^3 chamber volume, 0.09 stone absorption, 48 ms predelay, 0.68 wet mix, 8-bounce 260 m rays, 92% cave humidity (rolling off brittle highs), 6.0 s convolution IR (1,152 partitions), and 32K DSP delay lines. | CPU: medium-high (1,152-partition convolution & 8-bounce rays); GPU: medium (8,192 8-bounce long-range RT rays); Mem: medium (~18 MiB IR & 32K delay buffers) |
| 12 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/Underwater_MuffledLowPass` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/dynamic_mix_and_music_config.json`<br>`Audio/hrtf_ambisonics_config.json`<br>`Audio/procedural_foley_config.json`<br>`Audio/spatial_audio_engine_config.json` | Submerged hydro-acoustic profile: elevated underwater propagation velocity (1,480 m/s in HW RT acoustics), 100% humidity HF absorption, attenuated HRTF pinna/head-shadow cues (matching reduced underwater ILD/ITD), 48 Minnaert bubble voices, and darker muffled mix. | CPU: low (48 procedural Minnaert bubble voices); GPU: low (2,048 RT rays); Mem: low (~4 MiB) |
| 13 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/WhisperQuiet_StealthMix` | L5 | `Audio/acoustic_propagation_config.json`<br>`Audio/dynamic_mix_and_music_config.json`<br>`Audio/hrtf_ambisonics_config.json`<br>`Audio/spatial_audio_engine_config.json` | Hyper-detailed stealth listening mix: lowered 42 dB HDR noise floor with 42 dB dynamic reach for faint rustles & breaths, crisp 6 dB masking margin, heightened 3rd-order HRTF pinna/front-back cues, and 6-hop diffraction portals to pinpoint footsteps around corners. | CPU: low-medium (3rd-order 64-tap HRTF & 6-hop diffraction portals); GPU: negligible; Mem: low |
| 14 | `Packs/GameplayAudioAndTech/AudioAcousticSpaces/WoodenTavern_WarmEarly` | L5 | `Audio/Frontier/hardware_rt_acoustics_config.json`<br>`Audio/Frontier/partitioned_convolution_and_vocal_synth_config.json`<br>`Audio/acoustic_propagation_config.json`<br>`Audio/spatial_audio_engine_config.json` | Inviting 320 m^3 timber-framed hall: warm 0.42 wood absorption, rich early reflection density (24 propagation taps, 95 ms RT early window), 12 ms predelay, intimate 1.15 s convolution tail, and natural vocal room presence. | CPU: low (224-partition FFT convolution); GPU: low (3,072 4-bounce RT rays); Mem: low (~4 MiB IR & tap state) |

### 5.3 AI, Senses & Tactical Coordination (12 Presets)

Scent/hearing predators, blind seismic stalkers, aggressive pack flankers, cowardly rout mobs, habit-learning duelists, 40-member battalions, 512-node MCTS, FP16 GRU policies, 20K gossip villages, and 4K-encounter CI arenas.

| # | Preset ID | Lyr | Modules | Summary | Resource Tradeoffs |
| ---: | --- | :---: | --- | --- | --- |
| 1 | `Packs/GameplayAudioAndTech/AiAndTactics/AcousticOnly_BlindStalker` | L5 | `AI/Senses/hearing_sense_config.json`<br>`AI/Senses/sensory_cortex_config.json`<br>`AI/Senses/sight_sense_config.json`<br>`AI/Senses/touch_sense_config.json`<br>`AI/influence_map_config.json` | Sightless subterranean hunter: vision floor-clamped (0.05 sight weight, 0.95 contrast threshold, 4 LOS rays/tick) while hearing (2.4x) and seismic/air-wake touch (2.0x) dominate — detecting 0.5 dB footsteps, 0.15 Pa air wakes, and distant floor vibrations. | CPU: very low (minimal sight LOS budget; fast hearing & touch loops); GPU: negligible; Mem: negligible |
| 2 | `Packs/GameplayAudioAndTech/AiAndTactics/AllSenses_ElevatedVigilance` | L5 | `AI/Senses/hearing_sense_config.json`<br>`AI/Senses/sensory_common_config.json`<br>`AI/Senses/sensory_cortex_config.json`<br>`AI/Senses/sight_sense_config.json`<br>`AI/perception_config.json` | Hair-trigger 5-sense security state: boosted sight/hearing/smell/touch/taste Bayesian fusion (1.85 cross-modal synergy), hair-trigger perception thresholds (0.08/0.24/0.48/0.78), 192 LOS probes/tick, 12 s searches, 45 m squad callouts, and 8,192 sensory observations/tick. | CPU: medium (192 LOS raycasts/tick & 8,192 sensory observations/tick); GPU: negligible; Mem: low (~6 MiB sensory observation rings) |
| 3 | `Packs/GameplayAudioAndTech/AiAndTactics/ArenaTournament_MaxThroughput` | L5 | `AI/HTN/trace_config.json`<br>`AI/HTN/world_state_config.json`<br>`AI/ai_arena_harness_config.json`<br>`AI/archetype_builder_config.json` | High-throughput AI balancing & CI regression bench: 4,096 encounters per batch, 1,200 ticks/encounter at 25 Hz fixed dt, 32 agents/encounter, immediate parallel fan-out, strict dogpile/oscillation/stall checks, and 4,096-entry HTN trace capture. | CPU: high (saturates all cores across 4,096 parallel headless encounters); GPU: negligible; Mem: medium (~24 MiB for 4,096-entry HTN trace & world-state tables) |
| 4 | `Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit` | L5 | `AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json`<br>`AI/squad_director_config.json`<br>`AI/tactical_lookahead_config.json`<br>`AI/utility_adaptive_ai_config.json` | Relentless learning rival boss: rapid 0.42 EMA habit tracking reaching full confidence in 5 observations, maximum 0.85 global adaptation cap, 0.72 feint / 0.68 delayed-swing / 0.75 guard-break & heal-punish counters, 6-ply MCTS lookahead, and campaign Thompson bandits. | CPU: low-medium (6-ply 80-iteration MCTS for boss actor); GPU: negligible; Mem: negligible |
| 5 | `Packs/GameplayAudioAndTech/AiAndTactics/CowardlyScavengers_FastFlee` | L5 | `AI/Character/personality_and_emotion_config.json`<br>`AI/Frontier/gpu_massive_crowd_sim_config.json`<br>`AI/social_memory_config.json`<br>`AI/squad_director_config.json` | Skittish looters & prey wildlife: brittle morale (0.52 rout / 0.78 rally thresholds, 0.55 fear rout), low 0.22 fear / 0.45 panic emotional stress triggers, explosive 8.5x crowd panic contagion with 2,200 threat-flee drive, and early 20% casualty squad retreat. | CPU: negligible; GPU: negligible; Mem: negligible |
| 6 | `Packs/GameplayAudioAndTech/AiAndTactics/DeepLookahead_512Node_MCTS` | L5 | `AI/HTN/world_state_config.json`<br>`AI/environmental_affordances_config.json`<br>`AI/tactical_lookahead_config.json`<br>`AI/tactical_query_config.json` | Grandmaster multi-step tactical tree search: 512 MCTS nodes per root across 32 parallel root trees, 6-ply depth, 120 rollouts/root, sharpened 1.18 UCB exploration, expanded 1,024-fact HTN world state, and heightened environmental hazard exploitation. | CPU: medium-high (+1.5 ms across parallel worker threads during tactical replanning); GPU: negligible; Mem: low (~8 MiB for 32x512 MCTS node arenas) |
| 7 | `Packs/GameplayAudioAndTech/AiAndTactics/DenseSquad_40Members` | L5 | `AI/crowd_steering_config.json`<br>`AI/influence_map_config.json`<br>`AI/squad_director_config.json`<br>`AI/tactical_query_config.json` | Large-formation tactical infantry: 40 members per squad with 40x40 Hungarian optimal role matching, 24 token holders per attack kind (6 melee / 6 ranged / 3 heavy), 2,048 crowd steering agents with 8 separation iterations, and 1,024 tactical cover queries. | CPU: medium (40x40 Hungarian assignment + 8-iter ORCA separation); GPU: negligible; Mem: low-medium (~6 MiB for 2,048 steering & 1,024 cover candidate buffers) |
| 8 | `Packs/GameplayAudioAndTech/AiAndTactics/DynamicPacing_HighTension` | L5 | `AI/Character/personality_and_emotion_config.json`<br>`AI/influence_map_config.json`<br>`AI/pacing_and_response_config.json`<br>`AI/squad_director_config.json` | Horror-action pressure curve: fast 2.2/s intensity climb, slow 0.14/s decay, earlier buildup (0.14) & peak (0.58) triggers, prolonged 6-18 s sustained peaks, brief 2.5-7 s breathers, aggressive 0.65 patrol pull, and 0.6x accelerated reinforcement cadence. | CPU: negligible; GPU: negligible; Mem: negligible |
| 9 | `Packs/GameplayAudioAndTech/AiAndTactics/GossipVillage_HighSocialMemory` | L5 | `AI/Character/personality_and_emotion_config.json`<br>`AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json`<br>`AI/smart_objects_config.json`<br>`AI/social_memory_config.json` | Living town social web: 20,000 tracked inhabitants, 512 detailed NPCs, 24 m rumor sharing radius across 8 hops with slow 0.002/s confidence decay, 32 episodic memories/NPC, 2,048 emergent dialogue rules (64 simultaneous conversations), and 4,096 smart objects. | CPU: medium (512 detailed tier-0 NPCs + 64 active emergent conversations); GPU: negligible; Mem: medium (~32 MiB for 20K inhabitant social & episodic records) |
| 10 | `Packs/GameplayAudioAndTech/AiAndTactics/HighCapacity_NeuralGRU` | L5 | `AI/archetype_builder_config.json`<br>`AI/tiny_neural_ai_config.json`<br>`AI/utility_adaptive_ai_config.json` | Expanded neural micro-tactics & locomotion control: 64 shared policies, 6 neural layers at 256 width, 64-dim recurrent GRU memory, 4,096-step replay buffer, Apple Silicon NEON FP16 weight preference, expressive footwork bounds, and 64 utility axes. | CPU: medium (wider 256-unit FP16 NEON matrix ops; batches at >= 16 agents); GPU: negligible; Mem: low-medium (~12 MiB for 64 policy weight banks & 4K replay ring) |
| 11 | `Packs/GameplayAudioAndTech/AiAndTactics/PackFlankers_AggressiveTokens` | L5 | `AI/squad_director_config.json`<br>`AI/tactical_lookahead_config.json`<br>`AI/tactical_query_config.json`<br>`AI/utility_adaptive_ai_config.json` | Coordinated wolfpack skirmishers: doubled melee/ranged/heavy attack tokens (4/4/2), rapid 0.65 s token cooldown & 0.15 s reissue delay, 1.45x squad difficulty, 0.75 flank utility bias, 0.65 MCTS flank weight, and 1,024-candidate tactical cover/flank queries. | CPU: low-medium (1,024 tactical query candidates & higher token turnover); GPU: negligible; Mem: low |
| 12 | `Packs/GameplayAudioAndTech/AiAndTactics/StealthPredator_SmellAndHearing` | L5 | `AI/Senses/hearing_sense_config.json`<br>`AI/Senses/sensory_cortex_config.json`<br>`AI/Senses/smell_sense_config.json`<br>`AI/influence_map_config.json`<br>`AI/perception_config.json` | Relentless nocturnal tracker: 4,096 lingering scent puffs (slow 0.025/s decay, 0.85 upwind anemotaxis), ultra-sensitive 0.5 dB hearing SNR, dominant smell (2.1x) & hearing (1.85x) Bayesian cortex fusion, extended 10 s search loops, and persistent acoustic influence maps. | CPU: low-medium (4,096 scent puffs & boosted cross-modal sensory fusion); GPU: negligible; Mem: low (~4 MiB for 4,096 scent puff slots) |

### 5.4 Navigation, Animation & Rigging (13 Presets)

Tight dungeon corridors, 256x256 open-plains HPA*, vertical rooftop parkour, zero-G 3D SVO, ballet demi-pointe & soft landings, heavy brute momentum, 30 ms combat animation, 96-AU hero faces, 60 fps lean crowds, 768-bone winged bosses, 2,048-actor batching, 12-weight QEM LODs, and Character Workbench.

| # | Preset ID | Lyr | Modules | Summary | Resource Tradeoffs |
| ---: | --- | :---: | --- | --- | --- |
| 1 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/BalletGrace_SoftLandings` | L5 | `Animation/Frontier/locomotion_warping_config.json`<br>`Animation/Frontier/procedural_animation_modifiers_config.json`<br>`Physics/IK/terrain_ik_config.json`<br>`Rigging/Frontier/anatomical_skeleton_rig_config.json`<br>`Rigging/full_body_ik_config.json` | Trained classical-dancer carriage and cushioned weight transfer: 82-deg demi-pointe & articulated foot arch windlass lift, crisp zero-skate foot locking, full spine counter-rotation, high-precision 24-iteration CoM full-body IK (0.02 cm tol), and soft terrain IK absorption. | CPU: low (+0.25 ms for 24-iteration full-body IK & anatomical foot/shoulder coupling); GPU: negligible; Mem: negligible |
| 2 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/Crowd60FPS_UltraLeanRig` | L5 | `Animation/Frontier/crowd_anim_batcher_config.json`<br>`Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`<br>`Rigging/full_body_ik_config.json`<br>`Rigging/rbf_correctives_config.json` | High-framerate background crowd skeletal efficiency: 4-bone skinning (128 max bones), self-contact & edge-strain wrinkles disabled, compact 6-iteration IK (2 FABRIK warmstart), 64-pose RBF tables, and aggressive 3-tier crowd LOD (24 hero / 12-bone mid / 12 Hz far). | CPU: very low (-65% IK & crowd skinning CPU overhead); GPU: low (4-weight vertex skinning slashes GPU memory bandwidth); Mem: very low (-70% RBF & skeletal matrix footprint) |
| 3 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/FacialPerformance_CloseUpHero` | L5 | `Cinematics/sequencer_config.json`<br>`Rigging/Frontier/facial_rig_system_config.json`<br>`Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`<br>`Rigging/Frontier/neural_tissue_deformer_config.json` | Feature-film hero close-up facial rig: 96 FACS action units & 128 corrective combo rules smoothed at 42 Hz, nuanced sticky-lip seal & physiological micro-saccades, 96-channel sequencer FACS, 12-bone DQS skinning with strain wrinkles, and 96-wide neural tissue deformer. | CPU: medium (96-AU combo graph + 96-wide neural tissue inference on hero face); GPU: low-medium (12-influence DQS + edge-strain micro-wrinkle normals); Mem: low (~4 MiB for 96-unit neural tissue weights & 96-channel FACS) |
| 4 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/FastPrototyping_CharacterWorkbench` | L4 | `Rigging/Frontier/auto_rig_builder_config.json`<br>`Tools/anatomical_wireframe_studio_config.json`<br>`Tools/animation_modeling_graph_config.json`<br>`Tools/character_workbench_config.json` | Artist-first animation blocking & rigging studio: 512-entry pose book, 1920x1080 6-panel orthographic/3/4 anatomical wireframe studio with 32K primitives & 512-sample motion arcs, strict foot-slide (0.3 cm) & waist-hinge linting, and 12-substep ROM sweep audits. | CPU: low (offline/viewport diagnostic rendering & ROM sweeps); GPU: low (1920x1080 6-panel wireframe studio); Mem: low (~12 MiB pose book & 32K studio primitives) |
| 5 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/HeavyBrute_GroundedWeight` | L5 | `Animation/Frontier/locomotion_warping_config.json`<br>`Animation/Frontier/procedural_animation_modifiers_config.json`<br>`Animation/animation_runtime_config.json`<br>`Physics/IK/terrain_ik_config.json`<br>`Rigging/Frontier/powered_animation_rig_config.json` | Imposing armored juggernaut / ogre locomotion: deliberate 0.28 s trajectory & 0.26 s facing inertia, planted 0.14 s foot-unlock weight, constrained 1.25x stride stretch, smooth 0.26 s inertialization, and heavy 3,200 N / 620 N*m powered stance motors. | CPU: negligible; GPU: negligible; Mem: negligible |
| 6 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/HighDetail_QemAutoLod_12Weights` | L5 | `Cooker/asset_validator_config.json`<br>`Geometry/collider_fitter_config.json`<br>`Geometry/mesh_processor_config.json`<br>`Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` | Hero mesh cooking & LOD preservation: 12 bone influences synchronized across MeshProcessor, GPU Skinning, and AssetValidator; elevated QEM boundary (2,500), UV seam (800), material seam (1,200), and skin discontinuity (60) penalties; tighter 0.45 normal-flip guard & 48-vert hulls. | CPU: medium during offline/cooker mesh LOD generation; low at runtime; GPU: low-medium (12-influence hero skinning); Mem: low (~+50% skin weight attribute stream on 12-weight hero meshes) |
| 7 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/HyperSnappy_CombatAnim` | L5 | `Animation/Frontier/anim_graph_compiler_config.json`<br>`Animation/Frontier/locomotion_warping_config.json`<br>`Animation/Frontier/procedural_animation_modifiers_config.json`<br>`Animation/Frontier/synced_interaction_warp_config.json`<br>`Animation/animation_runtime_config.json` | Zero-sluggishness melee responsiveness: 30 ms motion-matching re-query cadence, crisp 90 ms inertialization, 120 Hz clip evaluation, 80 ms anim-graph transitions, fast 70-80 ms facing/trajectory response, and immediate 40 ms interaction contact IK lead-in. | CPU: low (+0.2 ms for 120 Hz clip sampling & frequent motion-matching queries); GPU: negligible; Mem: negligible |
| 8 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/MassiveCrowd_2048AnimBatch` | L5 | `Animation/Frontier/crowd_anim_batcher_config.json`<br>`Animation/Frontier/learned_motion_matching_config.json`<br>`Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` | Army-scale skeletal animation batching: 2,048 active animated agents (96 hero tier-0 / 512 mid tier-1 slots), extended 18/48/140 m LOD shells, 32-agent parallel SIMD chunks, lean 20-bone neural motion-matching latent stepper, and 4-weight GPU skinning. | CPU: medium (parallel 32-agent chunks across all cores for 2,048 actors); GPU: medium (2,048 batched 4-weight skinned meshes); Mem: medium (~36 MiB batched pose & matrix buffers) |
| 9 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/OpenPlains_LongRangeHPA` | L5 | `Navigation/Frontier/moving_platform_and_flow_field_config.json`<br>`Navigation/Frontier/multi_radius_hpa_nav_config.json`<br>`Navigation/dynamic_nav_mesh_config.json` | Expansive open-world pathfinding: 256x256 HPA* tile grid at 128 m extent (8x8 clusters), 512 resident tiles, 384 m direct detailed planning, 4,096 corridor capacity, wide 32 m dynamic nav tiles for high-speed travel, and 128x128 macro 2.0 m flow fields. | CPU: low (hierarchical 8x8 clusters slash long-distance A* expansions); GPU: negligible; Mem: low-medium (~16 MiB for 512 resident HPA tiles & 128x128 flow grid) |
| 10 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/QuadrupedBoss_WingedRig` | L5 | `Rigging/Frontier/auto_rig_builder_config.json`<br>`Rigging/Frontier/powered_animation_rig_config.json`<br>`Rigging/control_rig_config.json`<br>`Rigging/full_body_ik_config.json`<br>`Rigging/retargeter_config.json` | Multi-limb creature & dragon rigging envelope: 768 bones & 128 physics motors in AutoRig, 64 IK effectors / 256 task rows / 768 active DoFs (96-link tail & wing chains), 128 retarget chains up to 4.5x stride scale, 128 spring slots, and 4,500 N powered motors. | CPU: medium (multi-chain 64-effector IK & 128-link powered Featherstone rig); GPU: low; Mem: low-medium (~8 MiB for expanded 768-bone & 128-chain rig workspaces) |
| 11 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/TightDungeon_NarrowCorridors` | L5 | `AI/crowd_steering_config.json`<br>`Navigation/Frontier/moving_platform_and_flow_field_config.json`<br>`Navigation/Frontier/multi_radius_hpa_nav_config.json`<br>`Navigation/dynamic_nav_mesh_config.json` | Claustrophobic dungeon & catacomb navigation: fine 8 m dynamic nav tiles, slim 0.28 m agent radius, 1.5 m ORCA cells, 512 polygons per 32 m HPA tile with tight 150 cm border clearance, crisp 0.5 m flow-field cells, and 8-iteration single-file doorway separation. | CPU: low-medium (finer 0.5 m flow grid & 8-iter separation in bottlenecks); GPU: negligible; Mem: low (~4 MiB for 512-poly tiles) |
| 12 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/VerticalMetropolis_ParkourLinks` | L5 | `Animation/Frontier/locomotion_warping_config.json`<br>`Animation/Frontier/synced_interaction_warp_config.json`<br>`Navigation/Frontier/multi_radius_hpa_nav_config.json` | High-verticality rooftop & scaffolding traversal: tall 1.65 m vaults, 3.1 m mantles, 6.5 m ledge drops, 24 m ladders, 5.5 m roof gaps, narrow 0.10 m balance beams, 240 cm synced vault/climb obstacle warping (16 anchors), and agile 78-deg orientation warping. | CPU: low (+0.2 ms for richer off-mesh parkour link queries & interaction warp); GPU: negligible; Mem: low |
| 13 | `Packs/GameplayAudioAndTech/NavAnimAndRigging/ZeroG_3D_SpaceStation_SVO` | L5 | `Navigation/Frontier/volumetric_nav_octree_config.json`<br>`Rigging/Frontier/powered_animation_rig_config.json`<br>`Rigging/control_rig_config.json` | Full 6-DoF 3D volumetric navigation for zero-G stations, drones, and aerial interiors: 128 m depth-8 Sparse Voxel Octree (262,144 nodes), symmetric 1.0 climb/dive cost across 89-deg pitch, 3-pass string-pull smoothing, 1,024 LOS steps, and zero-gravity rig springs. | CPU: medium (depth-8 octree & 3-pass 3D string-pull path smoothing); GPU: negligible; Mem: medium (~20 MiB for 262K SVO octree nodes) |

### 5.5 Core, Streaming, Networking, VFX, Tooling & Accessibility (14 Presets)

Cold 8 TB NVMe ORGT streaming, ultra-lean ASTC/NTC VRAM, M5 Max 18-core zero-spin jobs, 60 Hz competitive server replication, low-delay GGPO co-op, frame-exact speedrun bisection, Ironman HMAC journaling, High-Contrast / One-Handed / Deuteranopia accessibility, 8 kHz esports input, 512K VFX, live node-graph debugging, and warm PSO archives.

| # | Preset ID | Lyr | Modules | Summary | Resource Tradeoffs |
| ---: | --- | :---: | --- | --- | --- |
| 1 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_Deuteranopia_UI` | L5 | `Tools/anatomical_wireframe_studio_config.json`<br>`UI/Frontier/vector_sdf_and_bidi_ui_config.json`<br>`UI/ui_engine_config.json` | Okabe-Ito calibrated red-green colorblind-safe interface & diagnostics: high-separation sky-blue / vivid-gold borders and focus cues on deep slate backgrounds, 1.65x vector SDF contrast gain, 115% text scaling, and blue/amber anatomical wireframe studio channels. | CPU: negligible; GPU: negligible; Mem: negligible |
| 2 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_HighContrast_LargeUI` | L5 | `Audio/dynamic_mix_and_music_config.json`<br>`UI/Frontier/vector_sdf_and_bidi_ui_config.json`<br>`UI/ui_engine_config.json` | Low-vision readability preset: 150% default UI scale (up to 250%), 30 px bold typography, 2.2x vector SDF contrast gain, high-opacity obsidian fills with 5 px vivid yellow focus rings, expanded 128-slot / 384-byte screen-reader announcement ring, and clear dialogue mix. | CPU: negligible; GPU: negligible (larger 2048x1024 MSDF/vector glyph atlas stays < 8 MiB); Mem: very low (~6 MiB for expanded crisp MSDF glyph cache) |
| 3 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_OneHanded_HoldToggle` | L5 | `Combat/action_timeline_config.json`<br>`Input/Frontier/adaptive_haptics_and_subframe_input_config.json`<br>`Input/input_action_system_config.json` | Motor-accessibility control ergonomics: 85 ms hold-to-toggle debounce, gentle 6 Hz rapid-tap assist, reduced 5 N adaptive trigger resistance, 32 remap profiles / 256 bindings, forgiving 0.18 stick dead zone with quadratic ramp, and extended 280 ms combat input buffering. | CPU: negligible; GPU: negligible; Mem: negligible |
| 4 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Astc4x4_UltraLeanVram` | L1 | `Core/memory_config.json`<br>`Render/Neural/neural_texture_compression_config.json`<br>`Streaming/resource_stream_engine_config.json`<br>`Streaming/texture_stream_pool_config.json` | Tight UMA memory discipline for 8-16 GiB machines: 64 MiB high-mip pool, compact 32 px mip tails (16 MiB), 8 MiB/frame texture I/O pacing, 32 MiB asset & 16 MiB relocatable heaps, plus compact 256x256 QAT Neural Texture Compression targeting 30 dB PSNR. | CPU: low (throttled 4-load/frame streaming cadence); GPU: low (compact compressed texture residency reduces cache misses); Mem: very low (~112 MiB total texture + asset streaming budget) |
| 5 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Cold8TB_NvmeDirect_ORGT` | L1 | `Core/memory_config.json`<br>`Core/static_tile_blob_config.json`<br>`Persistence/Frontier/streaming_world_delta_store_config.json`<br>`Streaming/resource_stream_engine_config.json`<br>`Streaming/texture_stream_pool_config.json` | Massive multi-terabyte cold-disk streaming pipeline: 256 MiB/frame texture I/O, 64 MiB/frame asset mounts, 512 MiB asset heap & 1 GiB high-mip texture pool, 2.0 s lookahead prediction, wide ORGT static tile rings (2/5/9) at 16 commits/frame, and multi-threaded LZ4 world deltas. | CPU: medium (multi-threaded LZ4/asset decompression & 16 tile commits/frame); GPU: low (rapid high-mip residency prevents blurry textures on fast camera pans); Mem: high (~1.75 GiB combined asset, texture & relocatable streaming heaps) |
| 6 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/CoopLan_LowDelay_GGPO` | L5 | `Gameplay/deterministic_net_sync_config.json`<br>`Network/Frontier/encrypted_delta_replication_config.json`<br>`Persistence/save_replay_system_config.json` | Ultra-responsive 4-player co-op & LAN peer-to-peer rollback: 1-frame input delay, 12-frame GGPO rollback horizon, 20-bit position / 12-bit rotation quantization, low 15 ms LAN RTT tuning with 8 KB/tick bursts, and 16,384-frame rollback input ring. | CPU: low-medium (up to 12-frame deterministic resimulation bursts on packet jitter); GPU: negligible; Mem: low (~6 MiB for 16K input ring & rollback snapshots) |
| 7 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ExplosiveVfx_512K_Particles` | L5 | `Core/memory_config.json`<br>`VFX/Frontier/coupled_oit_gpu_vfx_config.json`<br>`VFX/gpu_vfx_config.json` | Blockbuster particle & volumetric smoke spectacle: 524,288 GPU particles across 256 coupled emitters, 1,024 ribbon points & decals, 512 aero vortices, 64 shockwaves, 2,048 fluid-feedback bricks, 1920x1080 WBOIT, 512x512 Deep Opacity Maps, and 3 RT bounces. | CPU: low (GPU-driven simulation; slightly higher emitter command packing); GPU: high (524K simulated particles + 1080p WBOIT + 512 DOM shadow slices); Mem: medium-high (~96 MiB GPU particle, WBOIT, DOM & feedback buffers) |
| 8 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Ironman_StrictHmac_AntiTamper` | L5 | `Cooker/asset_cooker_config.json`<br>`Persistence/Frontier/atomic_save_journal_config.json`<br>`Persistence/Frontier/streaming_world_delta_store_config.json`<br>`Persistence/save_replay_system_config.json` | Tamper-resistant single-slot hardcore persistence: mandatory hardware SHA-256 HMAC verification, full fsync barrier on every commit, 3-deep verified rotating backups, unauthenticated legacy saves rejected, LZFSE world deltas, and asset cooker checksum enforcement. | CPU: very low (Apple Silicon ARMv8 Crypto hardware SHA-256 acceleration); GPU: negligible; Mem: low |
| 9 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/M5Max_18Core_ZeroSpin` | L1 | `Core/all_core_runtime_config.json`<br>`Core/jobs_config.json`<br>`Core/system_scheduler_config.json`<br>`Telemetry/profiler_config.json` | Calibrated for Apple M5 Max (6 Super + 12 Performance cores): all-cores execution tier pinned to 18 threads, 0 us busy-spin (instant futex park eliminating idle thermal burn), 6x SuperCluster slice weighting, 120 Hz parallel scheduler, and M5 Max roofline telemetry. | CPU: optimal (full 18-core burst fan-out with zero idle busy-wait burn); GPU: negligible (frees thermal headroom for sustained GPU clocks); Mem: low (~4 MiB for enlarged 2K/8K work-stealing queues) |
| 10 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/NodeGraph_LiveDebugger_Attached` | L4 | `Graph/Frontier/node_graph_debugger_and_gpu_backend_config.json`<br>`Remote/server_config.json`<br>`Telemetry/console_config.json`<br>`Telemetry/profiler_config.json` | Live shader/behavior graph inspection workbench: 8,192 IR nodes & 16,384 edges, readable Metal codegen debug comments with mandatory OSL rejection, 8,192-entry trace ring, 256 breakpoints, 32-client remote server (6 ms pump), 1,024 console history, and 32K profiler samples. | CPU: low-medium (+0.5-1.5 ms when actively stepping breakpoints & pumping remote JSON-RPC); GPU: negligible (OSL script nodes remain strictly rejected for native Metal); Mem: low-medium (~20 MiB for 8K graph trace, 32K profiler samples & remote buffers) |
| 11 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ProEsports_8kHz_ZeroDeadzone` | L5 | `Core/system_scheduler_config.json`<br>`Input/Frontier/adaptive_haptics_and_subframe_input_config.json`<br>`Input/input_action_system_config.json` | Tournament-grade input immediacy: 8,000 Hz subframe polling with 8,192-event queue, ultra-tight 4 ms Kalman prediction horizon, 0.00-0.02 zero-slop raw linear stick & trigger dead zones, 10 ms toggle debounce, and 240 Hz input/combat scheduling. | CPU: low (+0.2 ms for 8 kHz event drain & 240 Hz input sampling); GPU: negligible; Mem: negligible |
| 12 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ServerAuthoritative_Competitive60Hz` | L5 | `Core/system_scheduler_config.json`<br>`Gameplay/deterministic_net_sync_config.json`<br>`Network/Frontier/encrypted_delta_replication_config.json` | Dedicated-server competitive multiplayer profile: 60 Hz lag-compensation rewind (128-tick history, 180 ms max rewind, 128 tracked actors), 20-bit position / 14-bit velocity / 12-bit quaternion quantization, 4 KB/tick bandwidth budget, and fast 2-gap retransmission. | CPU: low-medium (128-actor capsule rewind history & 20-bit delta packing); GPU: negligible; Mem: low (~8 MiB for 128-tick lag-compensation & baseline history rings) |
| 13 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Speedrun_FrameExactReplay` | L4 | `Core/event_bus_config.json`<br>`Core/system_scheduler_config.json`<br>`Persistence/Frontier/long_replay_desync_bisector_config.json`<br>`Persistence/save_replay_system_config.json` | Competition-grade speedrun verification: 131,072-frame input ring (~36 min @ 60 Hz), 30 s LZFSE-compressed keyframes with per-subsystem SHA/digest verification, 64-probe automated desync bisector, strict-fail EventBus, and single-step deterministic scheduling. | CPU: low (+0.2 ms for per-subsystem digest hashing & LZFSE chunk compression); GPU: negligible; Mem: low-medium (~16 MiB for 131K input ring & 256 keyframes) |
| 14 | `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/ZeroStall_WarmPsoArchive` | L1 | `Core/memory_config.json`<br>`Core/static_tile_blob_config.json`<br>`Streaming/resource_stream_engine_config.json`<br>`Streaming/shader_pipeline_streamer_config.json` | Eliminates first-encounter shader compilation hitches: 32 concurrent Metal PSO compilers, 32 submits/tick, mandatory binary archive auto-population, sticky 180-frame zone residency, 16 static tile commits/frame, and 128 MiB warmed relocatable streaming memory. | CPU: medium during initial warm-up burst; near-zero once binary PSO archive is hot; GPU: negligible (eliminates runtime pipeline compile stalls); Mem: low-medium (~144 MiB warmed streaming & PSO residency footprint) |
