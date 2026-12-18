# OrraMetal Mega-Preset Catalog Overview & Studio Stacking Guide

> **Scope:** Master visual guide, taxonomy atlas, CLI cookbook, and C++20 stacking handbook for the **OrraMetal 4-Tier Preset Architecture** (`OrraMetal/Engine/Presets/**`), unifying **322 directory-based presets** (Core Cross-Cutting, Per-Subsystem, and Curated Packs) with **12 compact `.preset_catalog.json` mega-catalog bundles** totaling **3,318 catalog presets** — **3,640 strictly schema-validated presets** spanning **194 live `OrraMetal/Engine/Config/**` modules** and **63,222 validated catalog leaf overrides**.
>
> **Zero-Fuss Studio Integration:** Every preset — whether a directory overlay or a compact catalog entry — resolves uniformly through `engine::core::PresetLibrary::applyStack({...})` in C++20 (zero-copy `shared_ptr` catalog backing, atomic rollback on error) and `Tools/orra presets` on the command line (instant discovery, conflict auditing, multi-axis recipe composition, and `--export-dir` materialization for `ORRA_CONFIG_OVERRIDES`).
>
> **Strict Ground-Truth Guarantee:** Zero missing base files, zero unknown keys, strict RFC 8259 JSON (duplicate-key and non-finite rejection), strict JSON value-kind parity (`bool` distinct from `int` distinct from `float`), zero duplicate IDs or duplicate override fingerprints, live C++20 `T::fromConfig()` numeric-bound and cross-field invariant compliance, and zero game-symbol leaks into `Engine/`.

---

## Table of Contents

1. [Multi-Tier Mega-Catalog Architecture (Mermaid)](#1-multi-tier-mega-catalog-architecture-mermaid)
2. [Master 12-Bundle Mega-Catalog Atlas (3,318 Catalog Presets)](#2-master-12-bundle-mega-catalog-atlas-3318-catalog-presets)
3. [Interactive Studio Selection Decision Trees (Mermaid)](#3-interactive-studio-selection-decision-trees-mermaid)
   - [3.1 Master 5-Layer Stack Assembler](#31-master-5-layer-stack-assembler)
   - [3.2 AI Behavior, Senses, Tactics, A-Life & Navigation (`AiBehaviorSensesAndNav`)](#32-ai-behavior-senses-tactics-a-life--navigation-aibehaviorsensesandnav)
   - [3.3 Architectural Acoustics, Spatialization, Mix & Foley (`AudioAcousticsFoleyAndMix`)](#33-architectural-acoustics-spatialization-mix--foley-audioacousticsfoleyandmix)
   - [3.4 Animation, Skinning, Facial, Biomechanics & Wireframe (`AnimationRiggingAndBio`)](#34-animation-skinning-facial-biomechanics--wireframe-animationriggingandbio)
   - [3.5 Apple Silicon Hardware, Streaming, Netcode, VFX & Accessibility (`HardwareStreamingNetAndAccessibility`)](#35-apple-silicon-hardware-streaming-netcode-vfx--accessibility-hardwarestreamingnetandaccessibility)
4. [Deep-Dive Taxonomy Tables: AI, Audio, Animation/Bio & Hardware/Tech (1,020 Presets)](#4-deep-dive-taxonomy-tables-ai-audio-animationbio--hardwaretech-1020-presets)
   - [4.1 `AiBehaviorSensesAndNav` (280 Presets, 36 Base Modules, 5,545 Leaf Keys)](#41-aibehaviorsensesandnav-280-presets-36-base-modules-5545-leaf-keys)
   - [4.2 `AudioAcousticsFoleyAndMix` (256 Presets, 9 Base Modules, 7,196 Leaf Keys)](#42-audioacousticsfoleyandmix-256-presets-9-base-modules-7196-leaf-keys)
   - [4.3 `AnimationRiggingAndBio` (240 Presets, 27 Base Modules, 2,374 Leaf Keys)](#43-animationriggingandbio-240-presets-27-base-modules-2374-leaf-keys)
   - [4.4 `HardwareStreamingNetAndAccessibility` (244 Presets, 43 Base Modules, 3,351 Leaf Keys)](#44-hardwarestreamingnetandaccessibility-244-presets-43-base-modules-3351-leaf-keys)
5. [`Tools/orra-presets.py` Studio Search, Compose & Stack Cookbook](#5-toolsorra-presetspy-studio-search-compose--stack-cookbook)
6. [10 Production-Ready `PresetLibrary::applyStack` C++20 Recipes](#6-10-production-ready-presetlibraryapplystack-c20-recipes)
7. [Compact `.preset_catalog.json` Schema Contract & Precedence Rules](#7-compact-preset_catalogjson-schema-contract--precedence-rules)
8. [Verification & CI Validation Playbook](#8-verification--ci-validation-playbook)

---

## 1. Multi-Tier Mega-Catalog Architecture (Mermaid)

OrraMetal organizes its **3,640 presets** into four complementary authoring tiers that all resolve through a single unified ID namespace, precedence ladder, and transactional hot-reload pipeline:

```mermaid
flowchart TD
    Root["OrraMetal/Engine/Presets/ (3,640 Verified Presets)"] --> T1["Tier 1: Core Cross-Cutting Profiles (20 Directory Presets)"]
    Root --> T2["Tier 2: Per-Subsystem Profiles (107 Directory Presets)"]
    Root --> T3["Tier 3: Curated Multi-Domain Packs (195 Directory Presets)"]
    Root --> T4["Tier 4: Compact Mega-Catalog Bundles (3,318 Presets in 12 .preset_catalog.json Files)"]

    T1 --> T1List["Performance (5) | Genre (5) | LookDev (6) | Authoring (4)"]
    T2 --> T2List["Subsystems/** (103) + Biomechanics/ (4)"]
    T3 --> T3List["VisualsAndCinema (65) | WorldMaterialsAndPhysics (65) | GameplayAudioAndTech (65)"]

    T4 --> CVisual["Visuals & Optics (948): CinemaLensesAndGates (336) | FilmStocksFiltersAndColor (316) | LightingSkyAndAtmosphere (296)"]
    T4 --> CWorld["World, Physics & Combat (1,350): WorldBiomesTerrainAndWeather (276) | MaterialsWeatheringAndThermo (274) | PhysicsRigidCollisionAndRagdoll (280) | FluidsOceanContinuumAndDeform (260) | CombatAbilitiesAndArchetypes (260)"]
    T4 --> CCore["AI, Audio, Anim & Tech (1,020): AiBehaviorSensesAndNav (280) | AudioAcousticsFoleyAndMix (256) | AnimationRiggingAndBio (240) | HardwareStreamingNetAndAccessibility (244)"]

    T1List --> Resolver["Unified Discovery & Resolution (PresetLibrary.hpp + Tools/orra presets)"]
    T2List --> Resolver
    T3List --> Resolver
    CVisual --> Resolver
    CWorld --> Resolver
    CCore --> Resolver

    Resolver --> StackOrder["5-Layer Ascending Precedence Stack (L1 Hardware -> L2 Genre/Combat/AI -> L3 LookDev/Optics/World -> L4 Authoring -> L5 Subsystem/Audio/Net/A11y)"]
    StackOrder --> Audit["Pre-Apply Strict Schema Audit (RFC 8259 + Base Key Subset + Exact Type Parity)"]
    Audit -->|"Any Invalid Key / Range / Type"| Rollback["Atomic Rollback: Prior ConfigRegistry State Preserved"]
    Audit -->|"0 Errors"| Merge["Recursive Deep-JSON Merge onto Live Engine/Config/** Base Schemas"]
    Merge --> FromConfig["Live C++20 T::fromConfig() Range, Enum, Pow2 & Cross-Field Invariants"]
    FromConfig -->|"All Subsystems Pass"| Swap["Atomic alignas(128) POD Pointer Swap + Hot-Reload Generation Increment"]
    FromConfig -->|"Any Invariant Fails"| Rollback
```

### Why 12 Compact `.preset_catalog.json` Bundles Complement Directory Presets

| Property | Directory Presets (Tiers 1–3: 322 Presets) | Compact `.preset_catalog.json` Bundles (Tier 4: 3,318 Presets) |
| --- | --- | --- |
| **On-Disk Layout** | 1 folder + `preset_manifest.json` + N `*_config.json` files per preset | 1 self-contained JSON bundle per domain (240–336 presets per file) |
| **Filesystem Overhead** | Ideal for small hero packs & direct `ORRA_CONFIG_OVERRIDES` paths | Eliminates 15,000+ tiny files; loads all 3,318 catalog presets in `< 280 ms` |
| **Runtime Memory** | Disk overlay search roots in `ConfigRegistry` | Zero-copy `std::shared_ptr<const CatalogOverrideList>` merged in exact stack order |
| **CLI / Env Materialization** | Direct path in `ORRA_CONFIG_OVERRIDES` | `Tools/orra presets stack ... --export-dir <OUT>` materializes any mixed stack |
| **Schema Safety** | Identical strict `auditDirectorySchema` & `T::fromConfig()` gate | Identical strict `parseCatalogFile` + `auditCatalogManifestWithCache` + `T::fromConfig()` gate |

---

## 2. Master 12-Bundle Mega-Catalog Atlas (3,318 Catalog Presets)

All 12 compact bundles live under `OrraMetal/Engine/Presets/Catalogs/` and share the canonical ID prefix `Catalog/<CatalogId>/<PresetName>`:

| Catalog Bundle (`Catalogs/<Id>.preset_catalog.json`) | Presets | Primary Layer(s) | Live Modules | Domain Focus |
| --- | ---: | --- | ---: | --- |
| `CinemaLensesAndGates` | **336** | L3 | 6 | Classic/modern cinema primes (Master Prime, Primo 70, Cooke S4/i, Panchro, Anamorphic), zooms, gates, shutters & motion-control rigs |
| `FilmStocksFiltersAndColor` | **316** | L3 | 7 | Kodak Vision3 / Double-X / Fuji print stacks, digital cinema sensors, Pro-Mist/diffusion filters, ACES 2.0/AgX grades & HDR mastering |
| `LightingSkyAndAtmosphere` | **296** | L3 | 11 | Physical Nishita skies, gaffer light shaping, ICVFX LED volumes, spectral caustics, volumetric fog, ReSTIR/RC GI, VSM shadows & polarized glints |
| `AiBehaviorSensesAndNav` | **280** | L1, L2, L4, L5 | 36 | 12 sensory compositions x 6 stealth tiers, 12 tactical doctrines x 6 scales, 1K–100K A-Life towns, pacing, CI arena, 10 nav agent classes, 3D octree, rolling decks & flow-fields |
| `PhysicsRigidCollisionAndRagdoll` | **280** | L1, L5 | 16 | Planetary gravity tiers, Featherstone high-mass-ratio articulations, active/crowd ragdolls, GPU debris, screw CCD, SDF buoyancy & terrain IK |
| `WorldBiomesTerrainAndWeather` | **276** | L3 | 10 | 20+ world biomes x weather states, Nubis 3 storm/cloud formations, Beaufort ocean sea states, volumetric SDF terrain & microclimates |
| `MaterialsWeatheringAndThermo` | **274** | L1, L3, L4, L5 | 11 | Metals, stone, timber, textiles, patina/weathering stages, cryo/ice phase changes, forge incandescence, micro-glints, thin-film optics & BRDF fitting |
| `CombatAbilitiesAndArchetypes` | **260** | L1, L2, L4, L5 | 8 | Weapon archetypes x difficulty/lethality curves, ability synergies, multi-part boss breaks, footing/posture combat, hitbox inspectors & net sync |
| `FluidsOceanContinuumAndDeform` | **260** | L5 | 11 | Hero liquids, sparse VDB fire/smoke, Beaufort oceans, MPM snow/mud/sand, XPBD cloth/cables, clipmap tracks & ballistic surface denting |
| `AudioAcousticsFoleyAndMix` | **256** | L5 | 9 | 20 architectural acoustic spaces x 6 spatial/HW-RT/convolution formats, 48 mix dynamics & adaptive music presets, 44 foley physics & 44 vocal formant profiles |
| `HardwareStreamingNetAndAccessibility` | **244** | L1, L3, L4, L5 | 43 | 80 Apple Silicon M1–M5 SKUs (8–128 GiB, 1080p–5K, 30–240 Hz), 40 streaming/pool/cooker, 44 GGPO/lag-comp/persistence/replay, 48 accessibility/input & 32 VFX/devtools |
| `AnimationRiggingAndBio` | **240** | L1, L4, L5 | 27 | 4/8/12/16-weight skinning, 48–128-AU facial rigs, neural tissue deformers, learned motion matching, parkour warps, 256–4K crowd LODs, biomechanics & wireframe blocking |
| **Total Tier 4 Mega-Catalogs** | **3,318** | **L1–L5** | **188+** | **63,222 validated leaf overrides across 12 bundles** |
| **+ Tiers 1–3 Directory Presets** | **322** | **L1–L5** | **150+** | **Core (20) + Subsystems/Biomechanics (107) + Curated Packs (195)** |
| **Grand Studio Total** | **3,640** | **L1–L5** | **194** | **Complete zero-fuss OrraMetal preset ecosystem** |

### Distribution by Stack Layer (Full 3,640-Preset Library)

| Stack Layer | Role | Precedence | Total Presets |
| --- | --- | --- | ---: |
| **Layer 1** | Performance / Hardware / Streaming Pools | Lowest (Foundation) | 175 |
| **Layer 2** | Genre / Gameplay / Combat / Tactical AI | Overrides L1 gameplay ticks | 247 |
| **Layer 3** | LookDev / Camera / Color / Lighting / World / Materials | Overrides L1–L2 visual art direction | 1,562 |
| **Layer 4** | Authoring / Wireframe Studio / CI / Profilers / Inspectors | Overrides L1–L3 for dev/QA tooling | 131 |
| **Layer 5** | Subsystem Overrides (Audio, Senses, Nav, Anim, Physics, Net, A11y) | Highest preset layer (drop-in modifiers) | 1,525 |

---

## 3. Interactive Studio Selection Decision Trees (Mermaid)

### 3.1 Master 5-Layer Stack Assembler

```mermaid
flowchart TD
    Start["Assemble a Custom OrraMetal Preset Stack"] --> L1{"Layer 1: Target Hardware & Streaming Pool?"}
    L1 -->|"M1/M2 8-16 GiB Lean"| L1A["Catalog/HardwareStreamingNetAndAccessibility/HW_M1_Base_8GiB_1080p_60Hz_Battery"]
    L1 -->|"M3/M4 Pro 120 Hz"| L1B["Catalog/HardwareStreamingNetAndAccessibility/HW_M4_Pro_24GiB_1440p_120Hz_ProMotion"]
    L1 -->|"M5 Max 4K60 Ultra"| L1C["Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality"]
    L1 -->|"M5 Ultra 5K30 Capture"| L1D["Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Ultra_128GiB_5K_30Hz_StudioMaster"]

    L1A --> L2{"Layer 2: Combat & Tactical AI Doctrine?"}
    L1B --> L2
    L1C --> L2
    L1D --> L2

    L2 -->|"Swordplay & Adaptive Boss"| L2A["CombatAbilitiesAndArchetypes + AiBehaviorSensesAndNav/Doctrine_AdaptiveMctsBoss_*"]
    L2 -->|"Stealth Infiltration"| L2B["AiBehaviorSensesAndNav/Senses_* + Doctrine_ShadowAmbushGuild_*"]
    L2 -->|"Living 20K-50K Town"| L2C["AiBehaviorSensesAndNav/ALife_CapitalCity_20K_Layered or ALife_Metropolis_50K_Massive"]
    L2 -->|"Skip Gameplay (Pure LookDev)"| L3{"Layer 3: Optics, Film Stock, Sky & Biome?"}

    L2A --> L3
    L2B --> L3
    L2C --> L3

    L3 -->|"Noir / Rain / Anamorphic"| L3A["CinemaLensesAndGates + FilmStocksFiltersAndColor + WorldBiomesTerrainAndWeather"]
    L3 -->|"Cathedral / Caustics / Glints"| L3B["LightingSkyAndAtmosphere + MaterialsWeatheringAndThermo"]
    L3 -->|"Clean Studio Neutral"| L3C["LookDev/StudioPortrait_Softbox_XDR"]

    L3A --> L4{"Layer 4: Authoring / Profiling / CI Needed?"}
    L3B --> L4
    L3C --> L4

    L4 -->|"Animation Blocking Review"| L4A["AnimationRiggingAndBio/Wireframe_TrueSideOrtho_1080p + AnimGraphModel_StrictZeroSlide"]
    L4 -->|"Live Profiling / Graph Debug"| L4B["HardwareStreamingNetAndAccessibility/Telemetry_StudioFull_256KSamples + Graph_LiveDebugger_256BP"]
    L4 -->|"Shipping Runtime (Skip L4)"| L5{"Layer 5: Drop-In Modifiers?"}

    L4A --> L5
    L4B --> L5

    L5 -->|"Acoustic Space + Foley"| L5A["AudioAcousticsFoleyAndMix/Space_* + Mix_* + Foley_*"]
    L5 -->|"Hero Rig / Bio / Crowd LOD"| L5B["AnimationRiggingAndBio/Skin_* + Face_* + Bio_* + CrowdAnim_*"]
    L5 -->|"Multiplayer Net / Save / A11y"| L5C["HardwareStreamingNetAndAccessibility/Net_* + Save_* + A11y_*"]
    L5 -->|"Apply Stack"| Apply["PresetLibrary::applyStack({...}) or orra-presets.py stack --export-dir"]
    L5A --> Apply
    L5B --> Apply
    L5C --> Apply
```

### 3.2 AI Behavior, Senses, Tactics, A-Life & Navigation (`AiBehaviorSensesAndNav`)

```mermaid
flowchart TD
    AIStart["Catalog: AiBehaviorSensesAndNav (280 Presets)"] --> AIQ{"Which AI or Navigation Axis?"}

    AIQ -->|"Sensory Composition x Vigilance (72)"| S1{"Dominant Sensor Modality?"}
    S1 -->|"100 B Ultra-Lean Tripwire"| S1A["Senses_Tripwire100B_Sentinel_<Vigilance>"]
    S1 -->|"Sightless Acoustic & Seismic"| S1B["Senses_EcholocationStalker_Blind_<Vigilance>"]
    S1 -->|"Olfactory Scent Plumes"| S1C["Senses_BloodhoundScentTracker_<Vigilance>"]
    S1 -->|"Infrared Thermal / Storm"| S1D["Senses_ThermalStalker_Infrared_<Vigilance> or StormHunter"]
    S1 -->|"Raptor Sight / Full 5-Sense"| S1E["Senses_EagleEyeSniper_Optics_<Vigilance> or ApexFiveSense_Predator"]

    AIQ -->|"Tactical Doctrine x Scale (72)"| D1{"Combat Philosophy?"}
    D1 -->|"Formation & Discipline"| D1A["Doctrine_PhalanxShieldwall_* or DisciplinedMilitia_*"]
    D1 -->|"Flanking / Ambush / Hazard"| D1B["Doctrine_WolfPackEnvelopment_* or ShadowAmbushGuild_* or TrapwrightHazard_*"]
    D1 -->|"Morale Extreme (Flee vs Frenzy)"| D1C["Doctrine_ScavengerMob_* or BerserkerShock_*"]
    D1 -->|"Adaptive Boss / Neural Duelist"| D1D["Doctrine_AdaptiveMctsBoss_* or NeuralDuelistGRU_* or NemesisWarlord_*"]

    AIQ -->|"Living World, Pacing & CI (46)"| W1{"Scale or Tool?"}
    W1 -->|"1K to 100K A-Life Towns"| W1A["ALife_Hamlet_1K_Intimate .. ALife_Megacity_100K_GpuCrowd"]
    W1 -->|"Tension & Beat Triggers"| W1B["Pacing_SlowBurnHorror_Dread .. Pacing_BeatSynced_RhythmTrigger"]
    W1 -->|"Headless CI Arena & HTN"| W1C["Arena_SmokeCI_64Encounters .. Arena_UltraScale_16K_Stress"]

    AIQ -->|"Navigation Topology & Agent Class (90)"| N1{"Surface, Volume or Moving Deck?"}
    N1 -->|"Multi-Radius Ground (8 cm..250 cm)"| N1A["Nav_<Critter8cm|Human30cm|Parkour32cm|Knight55cm|Cavalry110cm|Colossus250cm>_<Topology>"]
    N1 -->|"3D Aerial / Subsea / Zero-G Octree"| N1B["Nav3D_SongbirdFlock_FineOctree .. Nav3D_AsteroidField_Massive"]
    N1 -->|"Rolling Ship Decks & Gangplanks"| N1C["MovingDeck_GaleGalleon_HeavyRoll .. MovingDeck_ArmoredTrain_HighSpeed"]
    N1 -->|"Swarm Flow-Fields (64..512 Grid)"| N1D["FlowField_MicroArena_64x64 .. FlowField_100K_GpuCrowd_Coupled"]
```

### 3.3 Architectural Acoustics, Spatialization, Mix & Foley (`AudioAcousticsFoleyAndMix`)

```mermaid
flowchart TD
    AUStart["Catalog: AudioAcousticsFoleyAndMix (256 Presets)"] --> AUQ{"Acoustic Need?"}

    AUQ -->|"Physical Space x Spatial Format (120)"| AUS{"Environment Scale?"}
    AUS -->|"Intimate / Enclosed"| AUS1["Space_Closet_DryWardrobe_* | Bedroom_* | SteelHelmet_VisorChamber_*"]
    AUS -->|"Timber / Masonry Interiors"| AUS2["Space_Tavern_TimberHearth_* | Barn_* | Library_* | Garage_* | Stairwell_*"]
    AUS -->|"Subterranean & Monumental"| AUS3["Space_Subway_* | Cistern_* | Sewer_* | GothicCathedral_* | MarbleOperaHall_* | LimestoneCavern_*"]
    AUS -->|"Outdoor & Submerged"| AUS4["Space_Forest_* | Canyon_* | CityAlley_* | OpenMeadow_* | CoastalBeach_* | Underwater_*"]
    AUS1 --> AUF["Select Spatial Suffix: KemarBinaural_HRTF | Hoa1stOrder_Lean64p | Hoa2ndOrder_Balanced192p | Hoa3rdOrder_Cinema256p | HwRt16K_384p_High | HwRt32K_512p_Ultra"]
    AUS2 --> AUF
    AUS3 --> AUF
    AUS4 --> AUF

    AUQ -->|"Mix Dynamics & Music Stems (48)"| AUM{"Listening Context?"}
    AUM -->|"Wide Theatrical / Broadcast"| AUM1["Mix_CinemaWide_Minus24LUFS_* or BroadcastEBU_Minus23LUFS_*"]
    AUM -->|"Late-Night / Dialogue A11y"| AUM2["Mix_LateNight_Compressed_* or AccessibilityDialogueFirst_*"]
    AUM -->|"Stealth Micro-Detail / Punch"| AUM3["Mix_StealthHyperDetail_Footsteps_* or CombatImpact_Punchy_*"]

    AUQ -->|"Procedural Foley Physics (44)"| AUFol{"Physical Mechanism?"}
    AUFol -->|"Blade & Projectile Whistle"| AUFol1["Foley_Blade_ThinRapier .. Foley_Weapon_HalberdSweep"]
    AUFol -->|"Surface Asperity Scrape"| AUFol2["Foley_Scrape_SteelParrySpark .. Foley_Scrape_StonePortcullis"]
    AUFol -->|"Rain & Minnaert Bubbles"| AUFol3["Foley_Fluid_FineDrizzleMist .. Foley_Fluid_DeepSeaCavitation"]
    AUFol -->|"Composite Scene Kits"| AUFol4["FoleyKit_StormyRoof_SwordDuel .. FoleyKit_RainForest_StealthStalk"]

    AUQ -->|"Vocal Formant Synth (44)"| AUV{"Archetype x Delivery?"}
    AUV -->|"Human Voices (Soprano..Bass)"| AUV1["Vocal_<SopranoHero|TenorDuelist|BaritoneGuard|BassCommander>_<CalmDialogue|CombatExertion|ExhaustedGasping|HelmOrReverbChamber>"]
    AUV -->|"Creatures & Spectral"| AUV2["Vocal_<ColossusTitan|FeralBeast|InsectoidChitter|EtherealChoir>_<State>"]
```

### 3.4 Animation, Skinning, Facial, Biomechanics & Wireframe (`AnimationRiggingAndBio`)

```mermaid
flowchart TD
    ANStart["Catalog: AnimationRiggingAndBio (240 Presets)"] --> ANQ{"Character Pipeline Stage?"}

    ANQ -->|"Skinning & Correctives (32)"| ANS["Skin_<4Weight_Crowd|8Weight_Standard|12Weight_Hero|16Weight_Cinema>_<RigProfile>"]
    ANQ -->|"Facial Rig & Sequencer (36)"| ANF{"Face vs Cutscene?"}
    ANF -->|"48..128-AU FACS Solver"| ANF1["Face_<48AU|64AU|96AU|128AU>_<NaturalResting|EmotionalCloseUp|CombatFocus|AudioLipSync>"]
    ANF -->|"Cutscene / Bark Timebase"| ANF2["Seq_24fpsFilm_CinemaCutscene | Seq_60fpsGameplay_Seamless | Seq_CombatBark_InstantBlend"]

    ANQ -->|"Neural Tissue & Biomechanics (60)"| ANB{"Surface vs Physiology?"}
    ANB -->|"MLP/PCA Tissue Deformer (28)"| ANB1["NeuralTissue_<Micro64KiB|Standard256KiB|Hero1MiB|Cinema4MiB>_<TissueProfile>"]
    ANB -->|"Hill Muscle + Cardio + Skeleton (32)"| ANB2["Bio_<ClassicalBallet_54kg|OlympicSprinter_72kg|HeavyPlateKnight_118kg|ExhaustedFatigued|StylizedHeroic>_<Climate/Hz>"]

    ANQ -->|"Locomotion, Parkour, IK & Crowds (84)"| ANL{"Motion System?"}
    ANL -->|"Learned Motion Matching & Warp"| ANL1["LMM_* (16) + Warp_* (16)"]
    ANL -->|"Parkour Reach, FBIK, Powered Rig"| ANL2["Parkour_* (12) + FBIK_* (5) + PoweredRig_* (5) + Retarget_* (5) + ControlRig_* (5)"]
    ANL -->|"4-Tier Crowd Anim LOD (256..4K)"| ANL3["CrowdAnim_<256|512|1024|2048|4096>Agents_<HeroWide|BalancedStreet|AggressiveLean|ProMotion>"]

    ANQ -->|"Wireframe Blocking & QA Tools (28)"| ANT["Layer 4: Wireframe_TrueSideOrtho_1080p | Wireframe_6PanelMultiAngle_4K | AnimGraphModel_StrictZeroSlide | Workbench_Hero8Head_Ruler"]
```

### 3.5 Apple Silicon Hardware, Streaming, Netcode, VFX & Accessibility (`HardwareStreamingNetAndAccessibility`)

```mermaid
flowchart TD
    HWStart["Catalog: HardwareStreamingNetAndAccessibility (244 Presets)"] --> HWQ{"Platform or System Axis?"}

    HWQ -->|"Apple Silicon Hardware Tiers (80)"| HWS{"Chip Generation & Tier?"}
    HWS -->|"M1 / M2 (SSR-Only, 8..128 GiB)"| HWS1["HW_<M1|M2>_<Base|Pro|Max|Ultra>_<RAM>_<1080p_60Hz|1440p_120Hz|4K_60Hz|240Hz/5K>"]
    HWS -->|"M3 / M4 / M5 (Metal HW RT, 8..128 GiB)"| HWS2["HW_<M3|M4|M5>_<Base|Pro|Max|Ultra>_<RAM>_<1080p_60Hz|1440p_120Hz|4K_60Hz|240Hz/5K>"]

    HWQ -->|"Streaming, Pools, PSO & Cooker (40)"| HWM{"Storage / Memory Focus?"}
    HWM -->|"Cold NVMe / .orgt 40C / Warm UMA"| HWM1["Stream_ColdNvme_40C_ORGT_4K | Stream_WarmUma_InstantMount"]
    HWM -->|"64..1024 MiB Pools, ASTC 4x4, NTC"| HWM2["Pool_64MiB_UltraLean_8GiB .. Pool_1024MiB_HeroCinematics | ASTC4x4_* | NTC_*"]
    HWM -->|"Metal PSOs, WorldPartition, Cooker"| HWM3["PSO_WarmArchive_ZeroStall | WorldPart_* | Cooker_StrictShipping_64BAlign"]

    HWQ -->|"Netcode & Persistence (44)"| HWN{"Multiplayer or Saves?"}
    HWN -->|"GGPO 1f..8f Rollback"| HWN1["Net_GGPO_1f_Rollback .. Net_GGPO_8f_Rollback + 4Peer/8Peer"]
    HWN -->|"Esports 60/120/240 Hz Lag-Comp"| HWN2["Net_Esports_60Hz_Tight100ms | Net_Esports_120Hz_ProLan60ms | Net_MMO_*"]
    HWN -->|"Ironman HMAC, CoW Delta & Replays"| HWN3["Save_Ironman_StrictHMAC_0Backup | WorldDelta_OpenWorldCoW_LZ4 | Replay_Tournament_120Hz_Esports"]

    HWQ -->|"Accessibility & Precision Input (48)"| HWA{"Player Need?"}
    HWA -->|"Colorblindness & High Contrast"| HWA1["A11y_Deuteranopia_* | Protanopia_* | Tritanopia_* | HighContrast_*"]
    HWA -->|"125..250% UI Scale & BiDi RTL"| HWA2["A11y_Scale125_CrispMSDF .. A11y_Scale250_LowVisionUltra | A11y_BidiRTL_*"]
    HWA -->|"One-Handed, Hold-Toggle, 1..8 kHz"| HWA3["A11y_OneHanded_HoldToggle | A11y_RapidTapAssist_* | Input_8kHz_EsportsZeroDeadzone"]
    HWA -->|"Reduced Motion & Photosensitivity"| HWA4["A11y_ReducedMotion_CleanOptics | A11y_Photosensitivity_SoftSDRClamp | A11y_FullComfortBundle"]

    HWQ -->|"GPU VFX (64K..1M) & DevTools (32)"| HWV["VFX_64K_Lean540pWBOIT .. VFX_1M_Cinema4K_UltraDOM | Graph_LiveDebugger_256BP | Telemetry_* | Remote_*"]
```

---

## 4. Deep-Dive Taxonomy Tables: AI, Audio, Animation/Bio & Hardware/Tech (1,020 Presets)

All 1,020 presets across these 4 catalogs have been independently verified against **112 unique live C++20 `T::fromConfig()` structs** across **3,386 merged module validations** with **0 failures**.

### 4.1 `AiBehaviorSensesAndNav` (280 Presets, 36 Base Modules, 5,545 Leaf Keys)

| Family | Count | Stack Layer | Axes & Coverage | Representative IDs |
| --- | ---: | --- | --- | --- |
| **Sensory Compositions x Vigilance** | 72 | L5 | 12 sensor profiles (`Tripwire100B`, `EcholocationStalker_Blind`, `BloodhoundScentTracker`, `EagleEyeSniper`, `ThermalStalker`, `SeismicBurrower`, `PoisonTaster`, `ApexFiveSense`, `NocturnalOwl`, `StormHunter`, `CrowdSentinel`, `FlashFragile`) x 6 alertness tiers (`StoryPermissive` .. `ApexLockdown`) | `Catalog/AiBehaviorSensesAndNav/Senses_BloodhoundScentTracker_HardcoreInfiltration` |
| **Tactical Doctrines x Scale** | 72 | L2 | 12 doctrines (`PhalanxShieldwall`, `WolfPackEnvelopment`, `ShadowAmbushGuild`, `ScavengerMob`, `BerserkerShock`, `DisciplinedMilitia`, `AdaptiveMctsBoss`, `NeuralDuelistGRU`, `GuerrillaSkirmisher`, `TrapwrightHazard`, `NemesisWarlord`, `SiegeMarksmen`) x 6 encounter scales (`Skirmish_1to4` .. `Battalion_40Plus`, `MercifulTutorial`, `LethalMaster`) | `Catalog/AiBehaviorSensesAndNav/Doctrine_AdaptiveMctsBoss_LethalMaster` |
| **A-Life Towns & Living Worlds** | 16 | L2 | 1K Hamlet, 5K Market Town, 20K Capital, 50K Metropolis, 100K GPU Megacity, Storm Shelter, Arctic Warmth, Quarantine Proxemics, Festival Plaza, 10-Hop Police State Rumors, Skeptical Guilds, Underworld, Refugee Panic, Stoic Monastery, Tavern Banter, Silent Cathedral | `Catalog/AiBehaviorSensesAndNav/ALife_Metropolis_50K_Massive` |
| **Dynamic Pacing & Triggers** | 12 | L2 | Slow-Burn Horror, Relentless Survival, Cinema Rollercoaster, Cozy Exploration, Horde Gauntlet, Boss Dramaturgy, Stealth Cat-and-Mouse, Anti-Frustration Mercy, Esports Neutral, 128 BPM Beat-Synced Triggers, Open-World & Dense Setpiece Triggers | `Catalog/AiBehaviorSensesAndNav/Pacing_BeatSynced_RhythmTrigger` |
| **CI Arena, HTN, Steering & Presence** | 18 | L1, L4, L5 | 64..16K encounter arena benches, strict anti-dogpile/anti-stuck audits, 4K-fact HTN vs zero-trace shipping, corridor lanes/stampede steering, bodyguard/shy/weary micro-presence | `Catalog/AiBehaviorSensesAndNav/Arena_Tournament_4K_Sweep` |
| **Multi-Radius Ground Nav** | 60 | L5 | 10 agent classes (`Critter8cm`, `Hound18cm`, `Human30cm`, `Parkour32cm`, `Knight55cm`, `Cavalry110cm`, `SiegeBeast165cm`, `Colossus250cm`, `ConvoyCart90cm`, `Infiltrator28cm`) x 6 world topologies (`TightCatacombs`, `UrbanMultiLevel`, `OpenFrontierHPA`, `FloodedCanals`, `FrozenGlacierIce`, `BurningSiegeOil`) | `Catalog/AiBehaviorSensesAndNav/Nav_Colossus250cm_Titan_BurningSiegeOil` |
| **3D Octree, Moving Decks & Flow-Fields** | 30 | L5 | 12 volumetric 3D octrees (songbirds, raptors, dragons, insects, drones, gliders, subsea, zero-G, 2 km asteroid field), 10 rolling ship decks/trains/elevators/pontoons, 8 swarm flow-fields (64x64..512x512, 8-layer tower, 100K coupled crowd) | `Catalog/AiBehaviorSensesAndNav/MovingDeck_GaleGalleon_HeavyRoll` |

### 4.2 `AudioAcousticsFoleyAndMix` (256 Presets, 9 Base Modules, 7,196 Leaf Keys)

| Family | Count | Stack Layer | Axes & Coverage | Representative IDs |
| --- | ---: | --- | --- | --- |
| **Architectural Spaces x Spatial Formats** | 120 | L5 | 20 real-world spaces (`Closet`, `Bedroom`, `Tavern`, `Barn`, `Library`, `Garage`, `Stairwell`, `Subway`, `Cistern`, `Sewer`, `GothicCathedral`, `MarbleOperaHall`, `LimestoneCavern`, `Forest`, `Canyon`, `CityAlley`, `OpenMeadow`, `CoastalBeach`, `Underwater`, `SteelHelmet`) x 6 formats (`KemarBinaural_HRTF`, `Hoa1stOrder_Lean64p`, `Hoa2ndOrder_Balanced192p`, `Hoa3rdOrder_Cinema256p`, `HwRt16K_384p_High`, `HwRt32K_512p_Ultra`) | `Catalog/AudioAcousticsFoleyAndMix/Space_GothicCathedral_Nave_HwRt32K_512p_Ultra` |
| **Mix Dynamics x Music & Codec Tiers** | 48 | L5 | 8 mastering curves (`CinemaWide -24 LUFS`, `BroadcastEBU -23 LUFS`, `HomeTheater -18 LUFS`, `Streaming -14 LUFS`, `LateNight Compressed`, `StealthHyperDetail`, `CombatImpact`, `AccessibilityDialogueFirst`) x 6 sample-rate/BPM/codec tiers (`96 kHz IMA 4-bit`, `48 kHz Duel`, `Boss 3/4`, `Ambient 60 BPM`, `Chase 174 BPM 3-bit`, `44.1 kHz Lean Laptop`) | `Catalog/AudioAcousticsFoleyAndMix/Mix_StealthHyperDetail_Footsteps_TacticalDuel_48kHz_Snappy` |
| **Procedural Foley Physics** | 44 | L5 | 12 Strouhal blade/projectile whistles (`ThinRapier` .. `HalberdSweep`), 12 surface asperity scrapes (`SteelParrySpark` .. `StonePortcullis`), 12 rain & Minnaert bubble physics (`FineDrizzle` .. `DeepSeaCavitation`, `HotOilSizzle`), 8 composite scene kits (`StormyRoof_SwordDuel`, `ShipyardGale_Rigging`, etc.) | `Catalog/AudioAcousticsFoleyAndMix/FoleyKit_StormyRoof_SwordDuel` |
| **Vocal Tract Formant Synthesis** | 44 | L5 | 11 vocal archetypes (`SopranoHero`, `AltoScout`, `TenorDuelist`, `BaritoneGuard`, `BassCommander`, `ElderScholar`, `YouthMessenger`, `ColossusTitan`, `FeralBeast`, `InsectoidChitter`, `EtherealChoir`) x 4 delivery states (`CalmDialogue`, `CombatExertion`, `ExhaustedGasping`, `HelmOrReverbChamber`) | `Catalog/AudioAcousticsFoleyAndMix/Vocal_ColossusTitan_CombatExertion` |

### 4.3 `AnimationRiggingAndBio` (240 Presets, 27 Base Modules, 2,374 Leaf Keys)

| Family | Count | Stack Layer | Axes & Coverage | Representative IDs |
| --- | ---: | --- | --- | --- |
| **Skinning Weight Tiers x Rig Profiles** | 32 | L4, L5 | 4 weight/bone tiers (`4Weight_Crowd`, `8Weight_Standard`, `12Weight_Hero`, `16Weight_Cinema`) x 8 deformation profiles (`PureDqs`, `HybridLbsDqs`, `AnatomicalSelfContact_RBF`, `QuadrupedBeast`, `WingedBoss`, `ArmoredPlate`, `QemAutoLod_SeamLocked`, `StrictRomAudit_ZeroPop`) | `Catalog/AnimationRiggingAndBio/Skin_12Weight_Hero_AnatomicalSelfContact_RBF` |
| **Facial Rig (48–128 AU) & Sequencer** | 36 | L5 | 4 FACS tiers (`48AU`, `64AU`, `96AU`, `128AU`) x 6 performance styles (24) + 12 Sequencer configs (24/30/60/120 fps, combat barks, 64-actor chatter, 0.02x slow-mo, 16x timelapse, close-up monologue) | `Catalog/AnimationRiggingAndBio/Face_96AU_CinemaCloseUp_EmotionalCloseUp_StickyLips` |
| **Neural Tissue Deformer Quality Tiers** | 28 | L5 | 4 MLP/PCA memory tiers (`Micro64KiB_16H`, `Standard256KiB_48H`, `Hero1MiB_96H`, `Cinema4MiB_160H`) x 7 tissue physics profiles (`LeanAthlete`, `BalletGrace`, `HeavyMuscular`, `SoftTissue`, `AgedSkin`, `PeakExertion`, `RapidTrain`) | `Catalog/AnimationRiggingAndBio/NeuralTissue_Hero1MiB_96H_BalletGrace_SubtleFascia` |
| **Learned Motion Matching & Warping** | 32 | L5 | 16 LMM/AnimGraph presets (2f..12f reproject, 32 KiB..1 MiB latent, 24/60/120 Hz clips, 64..1K bytecode) + 16 Locomotion Warp & Procedural Spine/Breath modifiers | `Catalog/AnimationRiggingAndBio/LMM_CombatFootwork_ZeroSlide` |
| **Parkour Reach, FBIK, Powered Rig & Retarget** | 32 | L5 | 12 parkour/synced multi-actor warps (60..270 cm obstacles, 2–8 actors), 5 Full-Body IK solvers, 5 Euphoria/RK4 powered active ragdolls, 5 retargeters, 5 ControlRig spring VMs | `Catalog/AnimationRiggingAndBio/Parkour_Freerunner_270cm` |
| **4-Tier Crowd Anim LODs (256..4,096)** | 20 | L1, L5 | 5 crowd capacities (`256`, `512`, `1024`, `2048`, `4096`) x 4 LOD policies (`HeroWide`, `BalancedStreet`, `AggressiveLean 30/15/10 Hz`, `ProMotion 120/60/30 Hz`) | `Catalog/AnimationRiggingAndBio/CrowdAnim_2048Agents_BalancedStreet_60_30_15Hz` |
| **Biomechanics & Physiology Archetypes** | 32 | L5 | 8 calibrated bodies (`ClassicalBallet_54kg`, `OlympicSprinter_72kg`, `EnduranceRunner_60kg`, `HeavyPlateKnight_118kg`, `ExhaustedFatigued`, `StylizedHeroic`, `LightAcrobat_48kg`, `ColossusBrute_260kg`) x 4 thermal/Hz regimes (`Temperate 20 C`, `Arctic -15 C`, `Desert 42 C`, `480 Hz Research`) | `Catalog/AnimationRiggingAndBio/Bio_ClassicalBallet_54kg_Temperate20C_240Hz` |
| **Wireframe Blocking & Modeling Studio** | 28 | L4 | 12 Anatomical Wireframe Studio setups (true-side ortho, 6-panel 4K, silhouette, GRF contacts, Okabe-Ito colorblind, light print), 10 Animation Modeling Graph QA gates, 6 Character Workbench proportion rulers | `Catalog/AnimationRiggingAndBio/Wireframe_6PanelMultiAngle_4K` |

### 4.4 `HardwareStreamingNetAndAccessibility` (244 Presets, 43 Base Modules, 3,351 Leaf Keys)

| Family | Count | Stack Layer | Axes & Coverage | Representative IDs |
| --- | ---: | --- | --- | --- |
| **Apple Silicon Hardware Tiers** | 80 | L1 | All 20 Apple Silicon SKUs (`M1`/`M2`/`M3`/`M4`/`M5` x `Base`/`Pro`/`Max`/`Ultra`, `8..128 GiB` UMA, accurate HW-RT capability gating) x 4 targets (`1080p 60 Hz Battery`, `1440p 120 Hz ProMotion`, `4K 60 Hz Quality`, `1080p 240 Hz Esports` or `5K 30 Hz StudioMaster`) | `Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality` |
| **Streaming, Pools, ASTC, NTC & Cooker** | 40 | L1, L4 | Cold NVMe `.orgt` 40C, Warm UMA instant mount, 64 MiB..1 GiB texture pools, ASTC 4x4 mip-tail tiers, Neural Texture Compression (256..1024 px), Metal PSO warm/cold archives, Static Tile rings, WorldPartition 128 m..2 km & strict Asset Cooker/Validator | `Catalog/HardwareStreamingNetAndAccessibility/Stream_ColdNvme_40C_ORGT_4K` |
| **Netcode, GGPO & Persistence/Replays** | 44 | L4, L5 | GGPO 1–8f rollback (+ 4/8-peer, 14/22-bit quantization), Esports 60/120/240 Hz lag-comp & 100-player battle-royale rewind, Ironman SHA-256 HMAC save journals, Open-World CoW LZ4/LZFSE delta stores & 60/120 Hz tournament desync-bisector replays | `Catalog/HardwareStreamingNetAndAccessibility/Net_Esports_120Hz_ProLan60ms` |
| **Accessibility & 1–8 kHz Input Suite** | 48 | L5 | Deuteranopia/Protanopia/Tritanopia/Achromatopsia & WCAG AAA high-contrast UI, 125–250% UI scale & BiDi RTL, one-handed/hold-toggle/rapid-tap 4–16 Hz/tremor filter/audio-to-haptics, 1/2/4/8 kHz polling & gyro Kalman, reduced-motion & photosensitivity comfort bundles | `Catalog/HardwareStreamingNetAndAccessibility/A11y_Deuteranopia_HighContrastBold` |
| **GPU VFX (64K–1M) & Live DevTools** | 32 | L1, L3, L4, L5 | 64K..1M particle budgets (540p..4K WBOIT, 128..1024 DOM, 8-bounce RT sparks, 4K VDB bricks), Metal 3.2/4.0 Node-Graph debugger (strict OSL ban), 256K-sample profiler/240 Hz roofline & 32-client Remote server | `Catalog/HardwareStreamingNetAndAccessibility/VFX_1M_ApexShowcase1440p` |

---

## 5. `Tools/orra-presets.py` Studio Search, Compose & Stack Cookbook

`Tools/orra presets` is a zero-dependency Python 3 CLI that searches, inspects, merges, composes, materializes, and strictly validates all **3,640** directory and catalog presets.

### Discover, Filter & Search Across 3,640 Presets

```bash
# 1. Print full multi-tier statistics and catalog counts
Tools/orra presets stats

# 2. Browse a single catalog bundle (with optional --limit)
Tools/orra presets list --catalog AiBehaviorSensesAndNav --limit 25

# 3. Cross-catalog tag search (e.g., all accessibility, ballet, or cathedral presets)
Tools/orra presets list --tag deuteranopia
Tools/orra presets list --tag kemar --limit 20
Tools/orra presets list --tag m5 --limit 20

# 4. Full-text search across IDs, titles, summaries, tags, and overridden modules
Tools/orra presets list --search "ggpo"
Tools/orra presets list --search "wireframe"
Tools/orra presets list --search "12-weight"
```

### Inspect Exact Base-to-Preset Diffs

```bash
# Accepts either full ID or unique trailing preset name
Tools/orra presets inspect Catalog/AudioAcousticsFoleyAndMix/Space_GothicCathedral_Nave_HwRt32K_512p_Ultra
Tools/orra presets inspect HW_M5_Max_64GiB_4K_60Hz_Quality
Tools/orra presets inspect Bio_ClassicalBallet_54kg_Temperate20C_240Hz --json
```

### Stack, Detect Multi-Layer Conflicts & Export to C++ or `ORRA_CONFIG_OVERRIDES`

```bash
# Audit conflicts across a 5-layer mixed stack and print both C++ & CLI exports
Tools/orra presets stack \
  Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality \
  Catalog/AiBehaviorSensesAndNav/Doctrine_AdaptiveMctsBoss_LethalMaster \
  Catalog/LightingSkyAndAtmosphere/Gaffer_CathedralGodRays_Atmospheric_FullScrim \
  Catalog/AudioAcousticsFoleyAndMix/Space_GothicCathedral_Nave_HwRt16K_384p_High \
  Catalog/AnimationRiggingAndBio/Bio_ClassicalBallet_54kg_Temperate20C_240Hz \
  --check-conflicts

# Materialize ANY catalog stack into a flat ORRA_CONFIG_OVERRIDES folder (zero C++ code!)
Tools/orra presets stack \
  Catalog/HardwareStreamingNetAndAccessibility/HW_M4_Pro_24GiB_1440p_120Hz_ProMotion \
  Catalog/HardwareStreamingNetAndAccessibility/A11y_Deuteranopia_HighContrastBold \
  Catalog/HardwareStreamingNetAndAccessibility/A11y_ReducedMotion_CleanOptics \
  --export-dir Saved/OrraMetal/MaterializedStack
ORRA_CONFIG_OVERRIDES=Saved/OrraMetal/MaterializedStack ./Saved/OrraMetal/YourApp
```

### Multi-Axis Procedural Recipe Explorer (`compose`)

```bash
# Generate 5 deterministic cross-axis recipes combining Performance x Genre x Camera x Color x Lighting x World
Tools/orra presets compose \
  --perf M5_Max \
  --genre Swordplay \
  --camera Anamorphic \
  --color Vision3 \
  --lighting Cathedral \
  --count 5 --seed 42 --export-cpp
```

---

## 6. 10 Production-Ready `PresetLibrary::applyStack` C++20 Recipes

Every preset ID below is a live, schema-verified entry in `OrraMetal/Engine/Presets/`. Later entries win cleanly on overlapping keys via recursive deep-JSON merging, with atomic rollback if any module fails validation.

### Recipe 1: M5 Max 4K60 Rainy Noir Swordplay + Cathedral Acoustics + Classical Ballet Bio

```cpp
#include "Engine/Core/PresetLibrary.hpp"

auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality",
    "Catalog/CombatAbilitiesAndArchetypes/Archetype_RapierFencing_StoryAccessible",
    "Catalog/AiBehaviorSensesAndNav/Doctrine_AdaptiveMctsBoss_LethalMaster",
    "Catalog/CinemaLensesAndGates/PanavisionPrimo70_24mm_T1_8_Alexa65_WideOpen",
    "Catalog/FilmStocksFiltersAndColor/Film_KodakVision3_500T_StandardDev",
    "Catalog/LightingSkyAndAtmosphere/Gaffer_CathedralGodRays_Atmospheric_FullScrim",
    "Catalog/AudioAcousticsFoleyAndMix/Space_GothicCathedral_Nave_HwRt16K_384p_High",
    "Catalog/AudioAcousticsFoleyAndMix/FoleyKit_StormyRoof_SwordDuel",
    "Catalog/AnimationRiggingAndBio/Bio_ClassicalBallet_54kg_Temperate20C_240Hz",
});
```

### Recipe 2: M1 Base 8 GiB Battery-Lean Open-World Exploration

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M1_Base_8GiB_1080p_60Hz_Battery",
    "Catalog/HardwareStreamingNetAndAccessibility/Pool_64MiB_UltraLean_8GiB",
    "Catalog/HardwareStreamingNetAndAccessibility/VFX_64K_Lean540pWBOIT",
    "Catalog/WorldBiomesTerrainAndWeather/Biome_ScottishHighlands_ClearDry",
    "Catalog/AudioAcousticsFoleyAndMix/Space_OpenMeadow_ZeroCeiling_Hoa1stOrder_Lean64p",
    "Catalog/AnimationRiggingAndBio/CrowdAnim_512Agents_AggressiveLean_30_15_10Hz",
});
```

### Recipe 3: M5 Ultra 128 GiB 5K Offline Film Capture Showcase

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Ultra_128GiB_5K_30Hz_StudioMaster",
    "Catalog/HardwareStreamingNetAndAccessibility/Stream_WarmUma_Cinema2GiB",
    "Catalog/CinemaLensesAndGates/ArriMasterPrime_18mm_T1_3_Super35_WideOpen",
    "Catalog/FilmStocksFiltersAndColor/Print_Vision3_500T_On_Fuji3513_FullFrame_Vista",
    "Catalog/AudioAcousticsFoleyAndMix/Space_MarbleOperaHall_Concert_HwRt32K_512p_Ultra",
    "Catalog/AudioAcousticsFoleyAndMix/Mix_CinemaWide_Minus24LUFS_Orchestral96kHz_Ima4Bit",
    "Catalog/AnimationRiggingAndBio/Skin_16Weight_Cinema_AnatomicalSelfContact_RBF",
    "Catalog/AnimationRiggingAndBio/Face_128AU_MacroPerf_EmotionalCloseUp_StickyLips",
    "Catalog/AnimationRiggingAndBio/Seq_24fpsFilm_CinemaCutscene",
});
```

### Recipe 4: Competitive Esports 120 Hz LAN Arena (8 kHz Input + 2f GGPO)

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M4_Pro_24GiB_1440p_120Hz_ProMotion",
    "Catalog/HardwareStreamingNetAndAccessibility/Input_8kHz_EsportsZeroDeadzone",
    "Catalog/HardwareStreamingNetAndAccessibility/Net_Esports_120Hz_ProLan60ms",
    "Catalog/HardwareStreamingNetAndAccessibility/Net_GGPO_2f_Rollback",
    "Catalog/HardwareStreamingNetAndAccessibility/Replay_Tournament_120Hz_Esports",
    "Catalog/HardwareStreamingNetAndAccessibility/Telemetry_120HzRoofline_ProMotion",
    "Catalog/AnimationRiggingAndBio/LMM_UltraResponsive_2Frame",
});
```

### Recipe 5: Hardcore Subterranean Stealth Infiltration

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M4_Max_64GiB_4K_60Hz_Quality",
    "Catalog/AiBehaviorSensesAndNav/Senses_EcholocationStalker_Blind_HardcoreInfiltration",
    "Catalog/AiBehaviorSensesAndNav/Pacing_SlowBurnHorror_Dread",
    "Catalog/AiBehaviorSensesAndNav/Nav_Infiltrator28cm_Crawl_TightCatacombs",
    "Catalog/AudioAcousticsFoleyAndMix/Space_Cistern_VaultedWater_KemarBinaural_HRTF",
    "Catalog/AudioAcousticsFoleyAndMix/Mix_StealthHyperDetail_Footsteps_TacticalDuel_48kHz_Snappy",
    "Catalog/AnimationRiggingAndBio/Warp_StealthCrouch_DeepDrop",
});
```

### Recipe 6: Massive 50K A-Life Metropolis & 100K GPU Crowd Simulation

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality",
    "Catalog/HardwareStreamingNetAndAccessibility/Stream_ColdNvme_40C_ORGT_4K",
    "Catalog/AiBehaviorSensesAndNav/ALife_Metropolis_50K_Massive",
    "Catalog/AiBehaviorSensesAndNav/FlowField_100K_GpuCrowd_Coupled",
    "Catalog/AnimationRiggingAndBio/Skin_4Weight_Crowd_PureDqs_ZeroContact",
    "Catalog/AnimationRiggingAndBio/CrowdAnim_4096Agents_BalancedStreet_60_30_15Hz",
});
```

### Recipe 7: Drop-In Full Accessibility Comfort Stack (Vision + Motor + Motion + Speech)

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M4_Base_16GiB_1080p_60Hz_Battery",
    "Catalog/HardwareStreamingNetAndAccessibility/A11y_Deuteranopia_HighContrastBold",
    "Catalog/HardwareStreamingNetAndAccessibility/A11y_Scale175_CouchDistance",
    "Catalog/HardwareStreamingNetAndAccessibility/A11y_OneHanded_HoldToggle",
    "Catalog/HardwareStreamingNetAndAccessibility/A11y_ReducedMotion_CleanOptics",
    "Catalog/AudioAcousticsFoleyAndMix/Mix_AccessibilityDialogueFirst_TacticalDuel_48kHz_Snappy",
});
```

### Recipe 8: Storm-Tossed Naval Galleon Boarding Battle

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality",
    "Catalog/FluidsOceanContinuumAndDeform/Ocean_B10_Storm_DeepPelagic_500m",
    "Catalog/AiBehaviorSensesAndNav/MovingDeck_GaleGalleon_HeavyRoll",
    "Catalog/AiBehaviorSensesAndNav/Senses_StormHunter_WeatherProof_AlertGarrison",
    "Catalog/AudioAcousticsFoleyAndMix/Space_CoastalBeach_SurfOpen_Hoa3rdOrder_Cinema256p",
    "Catalog/AudioAcousticsFoleyAndMix/FoleyKit_ShipyardGale_Rigging",
    "Catalog/HardwareStreamingNetAndAccessibility/VFX_512K_Battlefield1080p",
});
```

### Recipe 9: Character Animation Blocking & Anatomical QA Workstation

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/HW_M5_Max_64GiB_4K_60Hz_Quality",
    "Catalog/AnimationRiggingAndBio/Skin_12Weight_Hero_StrictRomAudit_ZeroPop",
    "Catalog/AnimationRiggingAndBio/Bio_ClassicalBallet_54kg_HighPrecision_480Hz",
    "Catalog/AnimationRiggingAndBio/Wireframe_6PanelMultiAngle_4K",
    "Catalog/AnimationRiggingAndBio/AnimGraphModel_StrictZeroSlide",
    "Catalog/AnimationRiggingAndBio/Workbench_Hero8Head_Ruler",
    "Catalog/HardwareStreamingNetAndAccessibility/Remote_MultiArtistStudio_32Clients",
});
```

### Recipe 10: Deterministic CI & Headless AI Regression Matrix

```cpp
auto res = engine::core::PresetLibrary::applyStack({
    "Catalog/HardwareStreamingNetAndAccessibility/Save_Ironman_StrictHMAC_0Backup",
    "Catalog/HardwareStreamingNetAndAccessibility/Replay_CI_Determinism_1SecKeys",
    "Catalog/HardwareStreamingNetAndAccessibility/Cooker_StrictShipping_64BAlign",
    "Catalog/HardwareStreamingNetAndAccessibility/Remote_CiHeadless_FastPoll",
    "Catalog/AiBehaviorSensesAndNav/Arena_Tournament_4K_Sweep",
    "Catalog/AiBehaviorSensesAndNav/HTN_DeepPlanning_4KFacts",
});
```

---

## 7. Compact `.preset_catalog.json` Schema Contract & Precedence Rules

Every bundle under `OrraMetal/Engine/Presets/Catalogs/*.preset_catalog.json` conforms verbatim to `PresetLibrary.hpp::parseCatalogFile` and `Tools/orra presets`:

```json
{
  "schema_version": 1,
  "catalog_id": "AiBehaviorSensesAndNav",
  "category": "Catalog",
  "domain": "AiBehaviorSensesAndNav",
  "description": "Concise human-readable bundle scope.",
  "presets": [
    {
      "id": "Catalog/AiBehaviorSensesAndNav/UniquePresetName",
      "title": "Human-Readable Studio Title",
      "summary": "One-sentence technical summary of calibrated physical/behavioral behavior.",
      "recommended_stack_layer": 5,
      "tags": ["ai", "senses", "stealth"],
      "tradeoffs": {
        "cpu_impact": "low",
        "gpu_impact": "negligible",
        "memory_impact": "low",
        "notes": "Operational guidance for stacking."
      },
      "overrides": {
        "AI/Senses/sight_sense_config.json": {
          "detection_contrast_threshold": 0.14
        }
      }
    }
  ]
}
```

### Schema & Precedence Invariants

1. **Partial Deep-JSON Overlays Only:** Include only targeted leaf keys under each module path (`<Subdir>/<module>_config.json`). Root `schema_version` inside module overrides is inherited automatically from base `Engine/Config/**`.
2. **Strict JSON Kind Parity:** `bool`, `int`, `float`, `string`, `array`, and `object` must match the exact base JSON kind (e.g., write `1.0`, never `1`, when the base schema stores a floating-point literal).
3. **Mixed-Tier Stack Ordering:** `PresetLibrary::applyStack` preserves exact left-to-right precedence even when directory presets and catalog presets are interleaved across the same module — the rightmost layer always wins per leaf key while orthogonal sibling keys remain preserved.
4. **Engine Boundary Purity:** Never introduce game-specific identifiers into `OrraMetal/Engine/Presets/**` or `OrraMetal/Engine/Docs/**`.

---

## 8. Verification & CI Validation Playbook

Run these commands after authoring or editing any catalog bundle:

```bash
# 1. Validate every directory preset and all 12 .preset_catalog.json bundles (strict RFC 8259 + base schema subset + kind parity)
Tools/orra presets validate

# 2. Validate a single catalog bundle in ~15-30 ms
Tools/orra presets validate --path Catalogs/AiBehaviorSensesAndNav.preset_catalog.json
Tools/orra presets validate --path Catalogs/AudioAcousticsFoleyAndMix.preset_catalog.json
Tools/orra presets validate --path Catalogs/AnimationRiggingAndBio.preset_catalog.json
Tools/orra presets validate --path Catalogs/HardwareStreamingNetAndAccessibility.preset_catalog.json

# 3. Verify 1-to-1 Engine/Config mirror hygiene & zero Engine->Game symbol leaks
Tools/orra mirror --include-tests
```
