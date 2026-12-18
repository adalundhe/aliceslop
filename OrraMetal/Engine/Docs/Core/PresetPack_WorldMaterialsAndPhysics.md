# OrraMetal Preset Pack P2: World, Materials, Terrain, Fluids & Physics

> **Scope:** Studio-grade physical world, material, terrain, atmosphere, rigid/ragdoll, and fluid/continuum preset pack containing **65 curated presets** across **4 specialized groups** under `OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/**`, comprising **240 strict partial deep-JSON overlay files**, **1815 type- and range-verified leaf keys**, and covering **43 / 43 (100%)** of OrraMetal's `Engine/Config/{Materials,World,Physics}/**` schemas plus **6 coupled adjacent modules** (**49 unique Engine modules total**).
>
> **Zero-Fuss Stacking:** Every preset directory is auto-discovered by `engine::core::PresetLibrary::discover()` and works identically via `ORRA_CONFIG_OVERRIDES=dir1:dir2:...` (zero C++ changes) or 1-line C++ `PresetLibrary::applyStack({...})`. Every overlay performs a strict deep-object merge against `OrraMetal/Engine/Config/**`, leaving untouched sibling keys at their validated defaults.

---

## Table of Contents

1. [Quick Start & Layer Precedence](#1-quick-start--layer-precedence)
2. [Interactive Selection Decision Trees (Mermaid)](#2-interactive-selection-decision-trees-mermaid)
   - [2.1 Biome, Material & Surface Tree](#21-biome-material--surface-tree)
   - [2.2 World Terrain, Clouds, Foliage, Destruction & Streaming Tree](#22-world-terrain-clouds-foliage-destruction--streaming-tree)
   - [2.3 Rigid Solvers, Gravity, Collision & Ragdoll Tree](#23-rigid-solvers-gravity-collision--ragdoll-tree)
   - [2.4 Ocean, Liquids, Combustion/Smoke, MPM/XPBD & Deformation Tree](#24-ocean-liquids-combustionsmoke-mpmxpbd--deformation-tree)
3. [Complete 65-Preset Master Catalog](#3-complete-65-preset-master-catalog)
   - [3.1 MaterialsAndSurfaces (16 Presets)](#31-materialsandsurfaces-16-presets)
   - [3.2 WorldTerrainAndClouds (14 Presets)](#32-worldterrainandclouds-14-presets)
   - [3.3 RigidCollisionAndRagdoll (18 Presets)](#33-rigidcollisionandragdoll-18-presets)
   - [3.4 FluidsContinuumAndDeform (17 Presets)](#34-fluidscontinuumanddeform-17-presets)
4. [Curated Multi-Pack Stacking Recipes](#4-curated-multi-pack-stacking-recipes)
5. [Module Coverage & Strict Validation Guarantee](#5-module-coverage--strict-validation-guarantee)

---

## 1. Quick Start & Layer Precedence

Apply any combination of presets left-to-right (later presets override earlier presets on colliding leaf keys while deep-merging distinct keys):

```bash
# Zero-C++ CLI / launcher override stack (Performance -> Materials -> Sky -> Terrain -> Physics/Fluids)
export ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/GlacialPermafrost_250K:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/AlpinePeaks_ErodedRidges:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PowderSnow_DeepFootprints:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PersistentSnowTracks_100mCache
```

```cpp
// 1-line C++ transactional stack apply (auto-audits every overlay & rolls back cleanly on error)
auto applied = engine::core::PresetLibrary::applyStack( {
    "Performance/M5Max_4K60_Ultra",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/GlacialPermafrost_250K",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/AlpinePeaks_ErodedRidges",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PowderSnow_DeepFootprints",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PersistentSnowTracks_100mCache",
} );
```

| Stack Layer | Role in Pack P2 | Preset Count |
| :---: | :--- | :---: |
| **Layer 3** | LookDev / Surface Weathering / Nubis3 Sky & Cloud Moods | **18** |
| **Layer 4** | Studio Authoring / Measured Inverse BRDF Calibration | **1** |
| **Layer 5** | Targeted World, Terrain, Solver, Ragdoll, Fluid & Continuum Physics | **46** |

---

## 2. Interactive Selection Decision Trees (Mermaid)

### 2.1 Biome, Material & Surface Tree

```mermaid
flowchart TD
    MStart["Select MaterialsAndSurfaces Preset"] --> MGoal{"Primary Surface Goal?"}
    MGoal -->|"Climate & Biome Weathering"| MClim{"Moisture & Temperature?"}
    MClim -->|"Tropical Cloudburst 115 mm/hr"| M1["MonsoonDownpour_Saturated"]
    MClim -->|"Maritime Salt Spray 36 g/kg"| M2["CoastalSaltSpray_Corrosion"]
    MClim -->|"Arid Sandstorm & UV Bleach"| M3["DesertSandstorm_Abrasion"]
    MClim -->|"Volcanic Tephra & Ember Char"| M4["VolcanicAsh_Charred"]
    MClim -->|"Temperate Rainforest Moss"| M5["DeepMossForest_Biogrowth"]
    MClim -->|"Subterranean Seeping Crypt"| M6["MedievalDungeon_DampStone"]
    MClim -->|"Pre-Dawn Crystal Rime -3 C"| M11["FreshFrost_Hoarfrost_270K"]
    MClim -->|"Deep Polar Blue Ice -23 C"| M12["GlacialPermafrost_250K"]
    MGoal -->|"Hero LookDev & Specialty Finishes"| MHero{"Surface Optics?"}
    MHero -->|"Clearcoat Marble + Warm SSS"| M7["PolishedMarble_Palace"]
    MHero -->|"Anisotropic Aerospace Alloy"| M8["BrushedTitanium_SciFi"]
    MHero -->|"Belcour Rainbow Thin-Film"| M9["OilSlick_ThinFilmIridescence"]
    MHero -->|"1400 K Foundry Incandescence"| M10["MoltenForge_1400K_Incandescence"]
    MHero -->|"Couture Velvet & Satin Weave"| M13["VelvetAndSilk_RoyalTextiles"]
    MHero -->|"Combat-Worn Gouged Plate"| M14["BattleScarred_GougedArmor"]
    MGoal -->|"Studio Authoring & Graph Capacity"| MAuth{"Workflow Need?"}
    MAuth -->|"Measured Goniophotometer Fit"| M15["InverseBrdf_HighPrecisionFit"]
    MAuth -->|"16K-Op Native Metal Graphs"| M16["Substrate_16K_Ops_ComplexGraphs"]
```

### 2.2 World Terrain, Clouds, Foliage, Destruction & Streaming Tree

```mermaid
flowchart TD
    WStart["Select WorldTerrainAndClouds Preset"] --> WCat{"World Subsystem Focus?"}
    WCat -->|"Terrain Relief & Volumetric SDF"| WTerr{"Landform Type?"}
    WTerr -->|"High-Relief Eroded Mountains"| W1["AlpinePeaks_ErodedRidges"]
    WTerr -->|"3D Overhangs & Limestone Caves"| W2["KarstCaves_DeepOverhangs"]
    WTerr -->|"Live Artillery Blast Craters"| W3["CrateredBattlefield_SDF"]
    WCat -->|"Nubis3 Volumetric Clouds & Sky"| WSky{"Atmospheric Mood?"}
    WSky -->|"Sunny Fair-Weather Puffs"| W4["CumulusFairWeather_Nubis"]
    WSky -->|"13.5 km Anvil + Sheet Lightning"| W5["ThunderheadAnvil_InternalLightning"]
    WSky -->|"350 m Ground Fog & Overcast"| W6["LowStratusFog_Overcast"]
    WSky -->|"Post-Squall Crepuscular Shafts"| W7["ClearingPostStorm_GodRays"]
    WCat -->|"Biome Scatter & Streaming Scale"| WScale{"Density vs. Horizon?"}
    WScale -->|"Wide 8 km Barren Sightlines"| W8["SparseTundra_WideVista"]
    WScale -->|"1M-Instance 16-Layer Canopy"| W9["LushJungle_CanopyDensity"]
    WScale -->|"Sub-Pixel 0.35 px Zoom LOD"| W13["NaniteClusterLod_UltraCrispZoom"]
    WScale -->|"8x8 km 65 m/s High-I/O World"| W14["MegaWorld_8km_HighIoBudget"]
    WCat -->|"Structural Destruction Style"| WDest{"Material & Tone?"}
    WDest -->|"Snappy Dry-Wood Splinters"| W10["FragileTimber_SplinterDestruction"]
    WDest -->|"Multi-Ton Stone & Dust Clouds"| W11["ReinforcedMasonry_HeavyFracture"]
    WDest -->|"Exaggerated Anime Hang-Time"| W12["HyperStylized_ExaggeratedShatter"]
```

### 2.3 Rigid Solvers, Gravity, Collision & Ragdoll Tree

```mermaid
flowchart TD
    RStart["Select RigidCollisionAndRagdoll Preset"] --> RCat{"Physics Domain?"}
    RCat -->|"Gravity & World Acceleration"| RGrav{"Gravity Target?"}
    RGrav -->|"Orbital Free-Fall 0.0 g"| R1["ZeroGravity_Orbital"]
    RGrav -->|"Lunar Surface 1.62 m/s^2"| R2["LowGravity_Lunar"]
    RGrav -->|"Snappy Action 13.6 m/s^2"| R3["HeavyGravity_13_6_Acrobatic"]
    RCat -->|"Rigid Solvers & Multibody"| RSolv{"Simulation Challenge?"}
    RSolv -->|"1000:1 Mass-Ratio Cranes/Chains"| R4["CraneAndChains_1000to1_Featherstone"]
    RSolv -->|"30-High Zero-Jitter Stacks"| R5["UltraCrisp_SubsteppedStacking"]
    RSolv -->|"Supersonic Bullets & Blades"| R6["HighSpeedProjectiles_StrictCCD"]
    RSolv -->|"Naval Ships & Hull Buoyancy"| R7["FloatingArmada_ArchimedesBuoyancy"]
    RSolv -->|"131K-Body GPU Debris Storm"| R8["DenseDebris_131K_GpuCollision"]
    RSolv -->|"Breakable Boss Mech Armor"| R17["MultiPartMachine_DetachableArmor"]
    RCat -->|"Character Traversal & Geometry"| RChar{"Contact Precision?"}
    RChar -->|"Snag-Free Parkour & Stairs"| R9["CharacterPlatformer_SnappySlide"]
    RChar -->|"Tight 48-Hull V-HACD Gaps"| R10["PreciseConvex_VhacdTightFit"]
    RChar -->|"Boulders & Scree Foot IK"| R18["UnevenRocks_HighPrecisionTerrainIK"]
    RCat -->|"Anatomical & Euphoria Ragdoll"| RRag{"Behavioral Tone?"}
    RRag -->|"Bouncy Rubbery Comedy"| R11["SlapstickBouncy_CartoonRagdoll"]
    RRag -->|"Heavy Cinematic Realism"| R12["LethalRealism_HeavyInertiaRagdoll"]
    RRag -->|"Concussed 0.34 s Stumble"| R13["DazedStumble_LongNeuralDelay"]
    RRag -->|"Wounded Knee Protective Gait"| R14["HeroInjuredKnee_AsymmetricRagdoll"]
    RRag -->|"1,024-Pool Tiered Siege Crowd"| R15["MassiveBattle_CrowdRagdoll_Tiered"]
    RRag -->|"0.78 s Martial Kip-Up"| R16["QuickRecovery_AgileGetUp"]
```

### 2.4 Ocean, Liquids, Combustion/Smoke, MPM/XPBD & Deformation Tree

```mermaid
flowchart TD
    FStart["Select FluidsContinuumAndDeform Preset"] --> FCat{"Continuum Medium?"}
    FCat -->|"JONSWAP Ocean & Surf"| FOcean{"Sea State?"}
    FOcean -->|"Sheltered Marina Beaufort 2-3"| F1["CalmHarbor_SwellOcean"]
    FOcean -->|"Category-4 Hurricane 46 m/s"| F2["HurricaneTyphoon_Beaufort12"]
    FOcean -->|"Curling Coral Reef Surf"| F3["ShallowCoral_ShorelineBreak"]
    FCat -->|"APIC / FLIP Liquids"| FLiq{"Viscosity & Optics?"}
    FLiq -->|"2650 kg/m^3 Glowing Lava"| F4["MoltenLava_HighViscosityApic"]
    FLiq -->|"Fine 2.2 cm Combat Splashes"| F5["BloodAndWater_FineSplash"]
    FLiq -->|"Coiling Honey & Heavy Oil"| F6["HoneyAndOil_ViscousPour"]
    FCat -->|"Sparse VDB Gas & Aero"| FGas{"Thermal & Blast Regime?"}
    FGas -->|"2400 K Crown Wildfire"| F7["WildfireInferno_VdbCombustion"]
    FGas -->|"Hot-Steel Quench Steam"| F8["SteamVent_QuenchPlume"]
    FGas -->|"3,072-Brick Lingering Smoke"| F9["DenseBattlefieldSmoke_LongVdb"]
    FGas -->|"Mach 343 Friedlander Blast"| F16["ShockwaveBlast_Mach343_Aero"]
    FCat -->|"MPM Granular, Snow & Fracture"| FMpm{"Material Plasticity?"}
    FMpm -->|"Fluffy 220 kg/m^3 Powder Snow"| F10["PowderSnow_DeepFootprints"]
    FMpm -->|"1780 kg/m^3 Cohesive Bog Mud"| F11["ThickMud_HighDragMpm"]
    FMpm -->|"33.5 deg Drucker-Prager Sand"| F12["DryDesertSand_DruckerPrager"]
    FMpm -->|"Shattering Ice & Stained Glass"| F13["BrittleIceAndGlass_MpmFracture"]
    FMpm -->|"100 m Persistent Snow Trails"| F17["PersistentSnowTracks_100mCache"]
    FCat -->|"XPBD Cables & Soft Cloth"| FXpbd{"Stiffness Regime?"}
    FXpbd -->|"200 GPa 32-Substep Steel Rope"| F14["SteelCablesAndArmor_200GPa_Xpbd"]
    FXpbd -->|"Aero-Coupled Billowing Silk"| F15["FlowingSilkCapes_SoftCloth"]
```

---

## 3. Complete 65-Preset Master Catalog

### 3.1 MaterialsAndSurfaces (16 Presets)

Biome weathering, capillary imbibition, corrosion, thin-film iridescence, 1400 K blackbody metallurgy, hoarfrost/permafrost cryogenics, royal textiles, gouged armor, high-precision inverse BRDF fitting, and 16K-op native Metal Substrate graphs.

| # | Preset ID | Layer | Modules | Key Tuned Parameters | Impact (CPU / GPU / Mem) | Summary |
| :-: | :--- | :-: | :-: | :--- | :--- | :--- |
| 1 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/BattleScarred_GougedArmor` | L3 | 4 | `close_footprint_mm=0.15`, `far_footprint_mm=18`, `default_boundary_noise_amp_mm=0.95`, `default_boundary_noise_freq_inv_mm=0.24`, `oxidation_tau_hours=140`, `oxidation_max_thickness_um=190` | low / low / low | Veteran combat plate, slashed pauldrons, and dented tower shields: 5.2x patina scratch carving exposing bright bare steel beneath paint/oxide layers, max 64 persistent plastic dent/gouge stamps per object across 1,024 tracked props, elevated metallic rim roll-up (0.92), and sharp bare-edge specular glints. |
| 2 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/BrushedTitanium_SciFi` | L3 | 5 | `close_footprint_mm=0.08`, `far_footprint_mm=12`, `steel_oxide_activation_k=14500`, `steel_melt_temp_k=1941`, `rain_intensity_mm_hr=0`, `ambient_temp_k=295.15` | negligible / low-medium / negligible | Precision-milled Grade-5 Ti-6Al-4V spacecraft bulkheads and sci-fi cybernetics: strong 0.82 anisotropic GGX brush streaks, Kulla-Conty energy conservation, subtle Belcour TiO2 anodized thin-film interference (IOR 2.35, 25-320 nm), ultra-fine 0.08 mm lathe grooves, and high-melting-point alloy thermomechanics (1941 K). |
| 3 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/CoastalSaltSpray_Corrosion` | L3 | 5 | `close_footprint_mm=0.22`, `far_footprint_mm=18`, `steel_oxide_pre_exp_nm2_s=3.8e+10`, `steel_oxide_activation_k=8200`, `water_density_kg_m3=1025`, `water_ior=1.339` | negligible / low / negligible | Maritime littoral cliffside & dockyard exposure (36 g/kg brine spray, 14 m/s onshore wind, 84% RH): 6.5x maritime oxidation boost, rapid 42 hr metal pitting up to 480 um scale, elevated brine electrical conductivity (6.2 S/m), seawater IOR 1.339, and crystalline salt-crust microfacet glints. |
| 4 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/DeepMossForest_Biogrowth` | L3 | 5 | `glint_gain_scale=0.45`, `slope_variance_cap=0.56`, `rain_half_saturation=0.05`, `wet_roughness_floor=0.11`, `washburn_skin_depth_m=0.022`, `acoustic_wet_mute_scale=0.68` | negligible / low / negligible | Shaded old-growth canopy (12 C, 89% RH, 6.5 mm/hr mist drizzle): fast 36 hr bryophyte colonization reaching 24 mm velvet moss depth, organic wavy stratified moisture margins, deep 22 mm spongy Washburn absorption, and muted matte surface reflectance. |
| 5 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/DesertSandstorm_Abrasion` | L3 | 4 | `close_footprint_mm=0.18`, `far_footprint_mm=14`, `glint_max_weight=0.34`, `rain_intensity_mm_hr=0`, `ambient_temp_k=318.15`, `default_temp_c=45` | negligible / low / negligible | Scorching 45 C haboob (12% RH, 28 m/s grit-laden wind, zero precipitation): rapid 240 hr UV bleaching up to 88%, aggressive aeolian grit scouring and patina carving, suppressed organic biogrowth, and crisp sunlit quartz-grain specular micro-glints. |
| 6 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/FreshFrost_Hoarfrost_270K` | L3 | 6 | `close_footprint_mm=0.1`, `far_footprint_mm=14`, `frost_freeze_ramp_upper_k=1.2`, `frost_freeze_ramp_lower_k=2.8`, `ice_ior=1.309`, `freeze_ramp_upper_k=1.2` | negligible / low-medium / negligible | Crisp -3 C radiative frost (270.15 K, 88% RH, calm 1.5 m/s air): feathery dendritic rime crystals with gripping 0.36 rime traction (distinct from black ice), fragile 1.1 J/m2 breakable frost crust, wide freeze ramp, and dazzling 2.4x micro-needle diamond glints. |
| 7 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/GlacialPermafrost_250K` | L3 | 7 | `close_footprint_mm=0.14`, `far_footprint_mm=24`, `stone_dry_friction=0.45`, `stone_wet_friction=0.18`, `frost_freeze_ramp_upper_k=0.4`, `frost_freeze_ramp_lower_k=1.2` | negligible / medium / negligible | Extreme -23 C arctic / high-alpine glacier environment (250.15 K, 18 m/s katabatic wind): razor-slick 0.035 blue-ice friction, 14x frozen-fabric stiffness lock, tough 14.5 J/m2 compacted glacial crust, deep turquoise ice subsurface scattering ([12, 28, 48] mm MFP), and sharp crystalline facet glints. |
| 8 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/InverseBrdf_HighPrecisionFit` | L4 | 2 | `max_iterations=180`, `coarse_start_iterations=48`, `roughness_steps=65`, `cos_theta_min=0.02` | high during offline/studio BRDF fitting passes / medium-high during white-furnace validation sweeps / low | Goniophotometer & MERL-grade measured BRDF fitting and white-furnace audit workflow: 180 LM iterations, 48 coarse starts, 0.0002 target RMSE, 24x48 energy audit quadrature, thin-film search enabled, and an 8,192-sample x 65-roughness x 48-angle white-furnace verification sweep. |
| 9 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MedievalDungeon_DampStone` | L3 | 5 | `rain_half_saturation=0.06`, `wet_roughness_floor=0.075`, `stone_dry_friction=0.62`, `stone_wet_friction=0.39`, `washburn_skin_depth_m=0.024`, `acoustic_wet_mute_scale=0.42` | negligible / low / negligible | Subterranean vaulted crypts and catacombs (7 C, 91% RH, 0.4 m/s drafts): pronounced groundwater seepage streaks, shade-tolerant crypt moss, heavy 280 um iron-grate rust, torch soot staining, deep porous stone darkening (power 1.85), slick damp flagstones (0.39 friction), and preserved stone acoustic resonance. |
| 10 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MoltenForge_1400K_Incandescence` | L3 | 4 | `close_footprint_mm=0.16`, `far_footprint_mm=16`, `global_dt_scale=1.5`, `blackbody_radiance_scale=4.2`, `rain_intensity_mm_hr=0`, `ambient_temp_k=345` | negligible / low / negligible | Bright yellow-orange blacksmith hearths, smelters, and foundry ingots (~1400 K): 4.2x blackbody radiance emission above 640 K, accelerated steel mill-scale oxide kinetics, rapid 42 K/s martensitic quench calibration, iron-oxide blue/straw temper iridescence (IOR 2.4), and radiant hearth soot & char. |
| 11 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MonsoonDownpour_Saturated` | L3 | 6 | `rain_half_saturation=0.04`, `wet_roughness_floor=0.03`, `stone_wet_friction=0.36`, `ref_liquid_film_mm=1.4`, `washburn_skin_depth_m=0.026`, `acoustic_wet_mute_scale=0.82` | negligible / low / negligible | Tropical 115 mm/hr cloudburst (26 C, 99% RH, 22 m/s squalls): deep 26 mm Washburn capillary saturation, ultra-glossy 0.03 wet-film roughness floor, bold vertical runoff streaking, thick hydroplaning water sheen, lowered wet stone traction, and strong wet acoustic muting. |
| 12 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/OilSlick_ThinFilmIridescence` | L3 | 5 | `enable_thin_film_search=true`, `thin_film_accept_ratio=0.94`, `rain_half_saturation=0.04`, `wet_roughness_floor=0.025`, `oil_default_ior=1.52`, `oil_default_thickness_nm=460` | negligible / low / negligible | Rainbow interference films across wet petroleum puddles, iridescent beetle carapaces, and anodized optics: Belcour spectral thin-film swept across 140-1450 nm at hydrocarbon IOR 1.52 (460 nm default film), razor-glossy 0.025 liquid roughness floor, clearcoat layering, and prioritized thin-film BRDF fitting. |
| 13 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/PolishedMarble_Palace` | L3 | 5 | `close_footprint_mm=0.12`, `far_footprint_mm=16`, `stone_dry_friction=0.42`, `stone_wet_friction=0.26`, `rain_intensity_mm_hr=0`, `ambient_temp_k=294.15` | negligible / medium / negligible | Honed Carrara marble halls, waxed colonnades, and grand interior galleries: warm stone Burley subsurface translucency, high-IOR 1.58 clearcoat polish, 78% traffic-polish roughness reduction, ultra-tight microfacet slope variance (0.14), crisp specular mineral glints, and dry museum-grade weathering suppression. |
| 14 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/Substrate_16K_Ops_ComplexGraphs` | L5 | 6 | `max_descriptors=16384`, `max_profiles=4096`, `max_elements=262144`, `initial_material_capacity=4096`, `max_materials=0`, `initial_table_capacity=4096` | medium during initial graph compilation / medium-high / medium | Unlocks cinema-scale native Metal Substrate node graphs: 16,384 bytecode ops, 64-deep subgraphs, 64 virtual registers, strict OSL rejection preserved (`reject_osl_nodes: true`), 262,144 bindless material & weathering records, and expanded microstructure/stratified/thermomechanical tables. |
| 15 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/VelvetAndSilk_RoyalTextiles` | L3 | 5 | `close_footprint_mm=0.06`, `far_footprint_mm=8`, `wet_roughness_floor=0.16`, `wet_roughness_scale=0.65`, `washburn_skin_depth_m=0.004`, `porous_darken_power=1.55` | negligible / low-medium / low | Couture garments, court banners, and stage drapery: active fabric retro-reflective sheen + anisotropic GGX warp/weft highlights (0.72 anisotropy), ultra-fine 0.06 mm yarn micro-footprint (4096/uv thread glint density), delicate 4 mm textile Washburn darkening, and soft pile-boundary stratification. |
| 16 | `Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/VolcanicAsh_Charred` | L3 | 5 | `glint_gain_scale=0.35`, `slope_variance_cap=0.68`, `wet_roughness_floor=0.18`, `wet_roughness_scale=0.68`, `blackbody_radiance_scale=1.6`, `incandescence_min_k=680` | negligible / low / negligible | Scorched caldera and tephra fallout (315 K ambient, 24% RH): early 430 K char onset, thick 18 mm matte soot blanket, accelerated timber pyrolysis (0.55/s at 510 K), glowing ember incandescence threshold (680 K), rough porous ash boundaries, and heavily damped specular glints. |

### 3.2 WorldTerrainAndClouds (14 Presets)

Alpine hydraulic erosion, volumetric SDF karst caves and artillery craters, Nubis3 volumetric sky regimes (fair cumulus, 13.5 km lightning thunderheads, advection fog, crepuscular god rays), tundra vistas, 1M-instance jungle canopies, material-specific fracture, sub-pixel Cluster LOD, and 8 km high-I/O world partition streaming.

| # | Preset ID | Layer | Modules | Key Tuned Parameters | Impact (CPU / GPU / Mem) | Summary |
| :-: | :--- | :-: | :-: | :--- | :--- | :--- |
| 1 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/AlpinePeaks_ErodedRidges` | L5 | 2 | `svt_virtual_size_px=131072`, `svt_mip_levels=11`, `base_step_cm=120`, `height_scale_cm=2.2` | low-medium / medium-high / medium | Glaciated 1,800 m high-relief mountain ranges: 2.2x vertical terrain relief, 1.0 px screen-error 32x clipmap tessellation, 6 km terrain horizon shadows, 131K virtual texture with sharp 10.5 triplanar rock cliffs above 44 deg, and 512x512 pipe-model fluvial + 38 deg scree erosion. |
| 2 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ClearingPostStorm_GodRays` | L3 | 4 | `aerial_froxel_dim=48`, `sky_raymarch_steps=48`, `coverage=0.62`, `precipitation=0.14`, `overcast=0.35`, `wetness=0.78` | negligible / high / low | Heroic post-squall sunbreaks piercing broken storm clouds: 62% broken deck with dramatic 3.4x silver-lining forward scatter and 1.65 powder rim contrast, 48-froxel golden humid Mie crepuscular shafts, glistening wet Voxel GI bounce (1.45 glossy gain), and evaporating mirror-smooth terrain puddles. |
| 3 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/CrateredBattlefield_SDF` | L5 | 4 | `cascade_pitches_cm=[1.5,6,24]`, `elastic_relax_tau_s=0.65`, `talus_angle_of_repose_deg=29`, `talus_relax_rate_per_s=12`, `voxel_size_cm=18`, `narrow_band_cm=90` | medium / medium / medium | Live explosive cratering into deformable ground: crisp 18 cm volumetric SDF sculpting with sharp 16 cm blast rims across 4,096 active bricks, expanded 80 m terrain clipmap deformation window, fast 29 deg rim-scree collapse, reflective crater puddles, and 8,192-page persistent soil tracks. |
| 4 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/CumulusFairWeather_Nubis` | L3 | 3 | `sky_raymarch_steps=32`, `default_ozone_multiplier=1.15`, `coverage=0.36`, `precipitation=0.04`, `overcast=0.12`, `wetness=0` | negligible / medium / negligible | Crisp fair-weather cumulus humilis & mediocris puffs (36% coverage, 1.6-4.4 km deck, bright 1.35 silver-lining and 1.25 powder effect), gentle 8.5 m/s trade breeze, clean azure horizon (low Mie turbidity 0.85), and bright sunlit Voxel GI sky bounce. |
| 5 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/FragileTimber_SplinterDestruction` | L5 | 4 | `timber_hardness_mpa=38`, `timber_rim_ratio=0.16`, `default_erp=0.25`, `default_max_torque_nm=35`, `restitution_threshold_mps=0.8`, `linear_damping=0.08` | low-medium / low / low | Crisp dry-wood breakage for barricades, crates, boardwalks, and tavern beams: lively 1.35x splinter eject velocity, snappy 2.2x tumbling spin across 128 active rigid islands, softer 38 MPa timber gouging with crisp splinter rims, and low-torque breakable carpentry joints. |
| 6 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/HyperStylized_ExaggeratedShatter` | L5 | 3 | `stylize_vortex_gain=2.4`, `stylize_shockwave_exaggeration=3.2`, `brittle_softening_rate=8.5`, `stylize_splash_gain=2.6`, `debris_velocity_scale=2.85`, `cascade_drama_scale=3.2` | medium / medium-high / low-medium | High-impact stylized action spectacle: 2.85x explosive ejecta velocity, 3.8x dramatic shard spin, 0.48x low-gravity hang-time airtime, 4.5x comic dust billows across 256 debris islands, 3.5x MPM fracture gain, and 3.2x amplified aerodynamic shockwave rings. |
| 7 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/KarstCaves_DeepOverhangs` | L5 | 3 | `voxel_size_cm=35`, `max_bricks=2048`, `triplanar_sharpness=12`, `steep_cliff_threshold_deg=38`, `voxel_size_cm=15`, `narrow_band_cm=75` | medium / medium / medium-high | True 3D multi-story cavern networks, natural rock bridges, and karst sinkholes: fine 15 cm sparse SDF Dual Contouring across 8,192 bricks (32,768 hash buckets), 6-iteration QEF sharp-feature projection, 256x256 portal coverage, 12.0 cliff triplanar sharpness, and damp cave-bounce Voxel GI. |
| 8 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/LowStratusFog_Overcast` | L3 | 3 | `aerial_max_distance_km=8`, `default_mie_turbidity=9.5`, `coverage=0.96`, `precipitation=0.32`, `overcast=0.94`, `wetness=0.55` | negligible / low-medium / negligible | Claustrophobic coastal or moorland fog bank: 350 m low stratus ceiling (96% coverage, flat cloud_type 0.08), dense 2.8x near-field ground mist SDF, heavy 3.8e-4/m aerial perspective extinction, 9.5 Mie fog turbidity over 8 km sightline, and muted slate overcast Voxel GI. |
| 9 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/LushJungle_CanopyDensity` | L5 | 4 | `max_bricks=2048`, `overcast=0.42`, `grid_res=64`, `max_active_cells=512`, `micro_amp_cm=11`, `micro_wavelength_cm=140` | low / high / high | Maximum 16-layer GPU procedural foliage density (1,048,576 instances across 512 active cells at 64x64 grid resolution), 262K Cluster LOD visible draws with 0.75 px error threshold and 12x12 octahedral canopy impostors, humid understory Voxel GI bounce, and rich damp topsoil micro-relief. |
| 10 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/MegaWorld_8km_HighIoBudget` | L5 | 3 | `asset_heap_bytes=536870912`, `decode_scratch_bytes=67108864`, `height_origin_cm=[-409600,-409600]`, `height_span_cm=[819200,819200]`, `cell_size_m=1024`, `grid_cells_x=8` | low / medium / high | Seamless 8,192 m x 8,192 m open world engineered for 65 m/s flight/vehicle traversal: 2,048 MB WorldPartition memory & 1,536 MB/s NVMe I/O split across 4 monotonically expanding rings (out to 6-cell vista), 512 MiB asset heap, 1 GiB high-mip texture pool, 128 MiB/frame Metal IO, and full 8 km clipmap span. |
| 11 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/NaniteClusterLod_UltraCrispZoom` | L5 | 3 | `focal_pixels=2160`, `target_pixel_error=0.55`, `max_dag_levels=12`, `min_monotonic_error_ratio=1.15`, `lod_screen_error_scale=6`, `hlod_target_triangle_ratio=0.42` | low / high / medium-high | Zero-pop virtualized meshlet geometry for telephoto lenses, close-up photogrammetry, and 4K look-dev: 0.35 px default error floor, 0.65 main-pass bias, strict UV/material/normal-crease QEM seam preservation, 12 DAG levels, 262K draw/worklist capacity, and 0.55 px 48x terrain tessellation. |
| 12 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ReinforcedMasonry_HeavyFracture` | L5 | 3 | `stone_hardness_mpa=580`, `stone_rim_ratio=0.04`, `substeps_per_frame=6`, `velocity_iterations=10`, `debris_velocity_scale=0.68`, `cascade_drama_scale=1.25` | medium / medium / low | Weighty architectural collapse for castle walls, stone pillars, and concrete bunkers: low-velocity 0.68x slab fall, heavy 0.45x tumble spin, billowing 3.4x mortar dust plumes (28 events/impact), high 580 MPa brittle spall hardness, and dead-weight high-damping TGS rubble stacking. |
| 13 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/SparseTundra_WideVista` | L5 | 4 | `grid_res=24`, `max_active_cells=96`, `base_step_cm=150`, `height_origin_cm=[-409600,-409600]`, `default_error_threshold_px=1.25`, `impostor_min_distance_cm=450000` | low / low-medium / low-medium | Unobstructed steppe, highland tundra, and desert mesas: lean 49K scatter placement budget, expanded 8.19 km terrain clipmap with 8 km shadow horizon, pushed-out 4.5 km Cluster LOD impostor transition, and 6-cell vista streaming ring for crisp distant silhouettes. |
| 14 | `Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ThunderheadAnvil_InternalLightning` | L3 | 3 | `default_mie_turbidity=4.5`, `default_ozone_multiplier=1.4`, `coverage=0.84`, `precipitation=0.78`, `overcast=0.88`, `wetness=0.72` | negligible / high / low | Stratospheric 13.5 km cumulonimbus incus thunderhead (84% cover, 2,400 m anvil top shear, 32 m/s updraft winds, 112 far raymarch steps) driving active directional sheet-lightning radiance ([28, 34, 52] RGB) directly into Voxel Irradiance GI. |

### 3.3 RigidCollisionAndRagdoll (18 Presets)

Gravity regimes (orbital 0g, lunar 1.62 m/s^2, acrobatic 13.6 m/s^2), 1000:1 Featherstone cranes, 12-substep zero-jitter stacking, strict bilateral Screw CCD, seawater Archimedes hull buoyancy, 131K-body GPU collision, snappy platformer slide, tight V-HACD convex fitting, cartoon vs. lethal-realism ragdolls, dazed neural delay, injured-limb asymmetry, 1,024-pool crowd ragdolls, agile kip-ups, detachable mech armor, and high-precision boulder Terrain IK.

| # | Preset ID | Layer | Modules | Key Tuned Parameters | Impact (CPU / GPU / Mem) | Summary |
| :-: | :--- | :-: | :-: | :--- | :--- | :--- |
| 1 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/CharacterPlatformer_SnappySlide` | L5 | 2 | `default_max_slide_iterations=12`, `character_skin_width_cm=0.15`, `probe_above_cm=65`, `probe_below_cm=85` | low / negligible / negligible | Silky snag-free character capsule traversal over curbs, stairs, and steep roofs: 12 collide-and-slide iterations, tight 1.5 mm skin width, forgiving 54 deg walkable slope, tall 36 cm auto step-up, crisp 38 cm step-down snap, acute crease handling, and ultra-responsive 36/s Terrain IK foot snap. |
| 2 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/CraneAndChains_1000to1_Featherstone` | L5 | 3 | `substeps_per_frame=16`, `integrator=rk4`, `substeps_per_frame=8`, `velocity_iterations=12`, `default_erp=0.35`, `default_cfm=0` | medium-high / negligible / low | Zero-stretch extreme mass-ratio multibodies (wrecking balls, port cranes, drawbridge chains, heavy towed trailers): 16-substep RK4 Featherstone ABA up to 256 links/articulation, 0.08 rotor armature inertia, 1e-14 Cholesky/LDLT precision, 12,000 Nm zero-compliance motors, and 8-substep TGS coupling. |
| 3 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/DazedStumble_LongNeuralDelay` | L5 | 4 | `initial_delay_ring_capacity=32`, `alert_reflex_latency_s=0.12`, `stumble_trigger_margin_cm=0.8`, `max_recoverable_cp_dist_cm=145`, `get_up_duration_s=2.6`, `get_up_push_off_phase_end=0.58` | low / negligible / negligible | Believable stunned, concussed, or exhausted staggering via delayed vestibular-motor feedback: 0.34 s dazed neural delay (0.26-0.44 s jitter band), up to 12 wide overshooting recovery steps (28 cm overshoot, sluggish 0.34 s swing), softened upright torque, frantic arm windmilling & 72 cm railing grabs, and groggy 2.6 s get-up. |
| 4 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/DenseDebris_131K_GpuCollision` | L5 | 4 | `max_bodies=131072`, `max_contacts=262144`, `default_batch_capacity=65536`, `parallel_batch_threshold=256`, `parallel_morton_threshold=256`, `parallel_morton_chunk=64` | medium / medium-high / medium-high | Massive landslides, shattering stonework, and 131,072 dynamic rigid debris bodies on Metal compute: 262,144 contact slots, 524,288 spatial-hash buckets, active collision layer filtering, 65K SAT manifold batches, low-threshold QBVH4 Morton parallelism, and fast rubble sleep settling. |
| 5 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/FloatingArmada_ArchimedesBuoyancy` | L5 | 3 | `fft_dim=256`, `cascade_count=3`, `max_mesh_contacts=32`, `max_sdf_contacts=32`, `substeps_per_frame=4`, `linear_damping=0.06` | low-medium / medium / low-medium | Naval fleets, wooden rowboats, and buoyant wreckage riding live ocean waves: 1,025 kg/m^3 seawater Archimedes integration with 32 mesh/SDF hull contacts, realistic keel hydrodynamic drag, suction, added-mass inertia (0.72), angular roll damping (0.85), awake waterborne bodies, and 3-cascade JONSWAP swell coupling. |
| 6 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/HeavyGravity_13_6_Acrobatic` | L5 | 5 | `gravity_mps2=-13.6`, `substeps_per_frame=10`, `gravity_mps2=-13.6`, `substeps_per_frame=3`, `gravity_mps2=13.6`, `step_swing_duration_s=0.17` | low-medium / negligible / negligible | Heightened 13.6 m/s^2 (~1.39g) action-game gravity eliminating floaty jump arcs and delivering punchy landings: 6-substep stiff 160 Hz TGS contacts, agile 0.17 s Euphoria catch-steps with boosted 4,600 N/m stance support, and crisp 10-substep weighted cloth settle. |
| 7 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/HeroInjuredKnee_AsymmetricRagdoll` | L5 | 4 | `max_pelvis_drop_cm=52`, `max_pelvis_tilt_rad=0.42`, `injury_max_stiffness_drop=0.94`, `injury_max_torque_drop=0.92`, `max_step_reach_cm=48`, `step_overshoot_cm=10` | low / negligible / negligible | Physicalized limb-trauma response and protective limping recovery: 94% stiffness & 92% torque inhibition inside injured joint zones, deep exertion softening (0.22 floor), shortened 48 cm compensatory steps, boosted 3,400 N/m protective arm-bracing & 75 cm wall/railing grabs, deliberate 2.1 s braced push-off get-up, and asymmetric pelvis drop. |
| 8 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/HighSpeedProjectiles_StrictCCD` | L5 | 3 | `ccd_max_iterations=256`, `ccd_tolerance_cm=0.0005`, `gjk_max_iterations=128`, `gjk_tolerance_cm=1e-05`, `substeps_per_frame=8`, `enable_ccd=true` | medium-high / negligible / negligible | Zero-tunneling ballistic arrows, supersonic rounds, and fast fencing blades against thin walls and shields: 256-iteration bilateral-angular Screw CCD with 16 bisection steps and 5 um tolerance, early 0.12x CCD speed trigger with 16 TOI substeps, and 128-iteration GJK/EPA precision. |
| 9 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/LethalRealism_HeavyInertiaRagdoll` | L5 | 3 | `substeps_per_frame=4`, `solver_iterations=6`, `sleep_linear_threshold_mps=0.05`, `sleep_angular_threshold_rad_s=0.1`, `motor_decay_rate=5.5`, `active_balance_gain=0` | medium / negligible / negligible | Grounded cinematic trauma physics with zero pretzel-limb artifacts: 4 substeps x 6 solver iterations, steep 6.8 exponential anatomical ligament stops (480 Nm ceiling), 4-iteration self-collision stacking (0.62 limb friction), authentic 0.24 s terminal spasm into rapid dead-weight tone collapse, and wall-slump/stair-drape posture settling. |
| 10 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/LowGravity_Lunar` | L5 | 5 | `gravity_mps2=-1.62`, `global_damping_per_s=0.12`, `gravity_mps2=-1.62`, `linear_damping=0.04`, `gravity_mps2=1.62`, `step_swing_duration_s=0.42` | negligible / negligible / negligible | True lunar 1/6th-Earth gravity (-1.62 m/s^2) synchronized across rigid solvers, Featherstone chains, anatomical ragdolls, Euphoria inverted-pendulum balance (slower 0.42 s loping strides, high 24 cm clearance, scaled stance force), and billowing low-weight XPBD cloth. |
| 11 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/MassiveBattle_CrowdRagdoll_Tiered` | L5 | 3 | `substeps_per_frame=1`, `solver_iterations=2`, `initial_pool_capacity=1024`, `tier0_max_active=96`, `settle_duration_required_s=0.18`, `settle_lin_threshold_mps=0.22` | medium / negligible / medium | Large-scale siege and pitched-battle crowd ragdoll budget: 1,024 pooled ragdolls dynamically tiered into 96 full-anatomy Tier-0 heroes (<30 m) and 512 simplified 8-bone Tier-1 bodies (<95 m), NEON SIMD screening, single-substep fast solving, and rapid 0.22 s sleep settling. |
| 12 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/MultiPartMachine_DetachableArmor` | L5 | 5 | `max_assemblies=512`, `max_parts_per_assembly=48`, `max_stamps_per_object=64`, `max_tracked_objects=1024`, `substeps_per_frame=8`, `integrator=rk4` | medium / low / low-medium | Boss automatons, armored mechs, and war machines with breakable sub-assemblies: 512 assemblies x 48 detachable parts, 84% outer armor absorption, 3.25x exposed weakpoint multiplier, punchy 6.4 m/s pneumatic plate ejection, 4,500 Nm stiff Featherstone limb actuators, and hardened 2,200 MPa dentable steel plates. |
| 13 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/PreciseConvex_VhacdTightFit` | L5 | 4 | `capsule_radius_padding_cm=0.04`, `obb_padding_cm=0.03`, `default_max_hull_vertices=512`, `default_max_hull_faces=256`, `vhacd_max_convex_hulls=48`, `vhacd_voxel_resolution=64` | high during asset cook / collider fitting; low-medium at runtime / negligible / low-medium | Form-fitting convex decomposition for archways, railings, polearms, and armor silhouettes so arrows and blades pass cleanly through genuine gaps: 64-voxel V-HACD with 48 convex hulls and 0.003 concavity threshold, 0.3-0.4 mm tight bone-collider padding, 64-iter Jacobi OBBs, and full 64-vertex GJK/EPA + 512-vertex SAT hull budgets. |
| 14 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/QuickRecovery_AgileGetUp` | L5 | 4 | `alert_reflex_latency_s=0.015`, `dazed_reflex_latency_s=0.09`, `max_recoverable_cp_dist_cm=135`, `min_upright_dot_for_recovery=0.42`, `get_up_duration_s=0.78`, `get_up_push_off_phase_end=0.38` | low / negligible / negligible | Trained dancer/acrobat knockdown resilience: lightning 15 ms alert reflex latency, wide 135 cm capture-point save envelope with explosive 0.16 s recovery strides, tight chin-tuck breakfalls (0.92 rad), brisk 0.78 s pose-matched kip-up with crisp 0.12 s inertialization blends, and 0.82 active balance gain. |
| 15 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/SlapstickBouncy_CartoonRagdoll` | L5 | 4 | `ligament_soft_onset_ratio=0.62`, `ligament_exp_rate=1.8`, `windmill_gain=115`, `windmill_max_torque_nm=160`, `motor_decay_rate=0.9`, `active_balance_gain=0.55` | negligible / negligible / negligible | Comedic rubbery arcade knockbacks and exaggerated tumbles: compliant soft ligaments (0.0025 compliance, gentle 1.8 exp rate), low bounce restitution threshold (0.25 m/s), frantic 115-gain windmill arm flailing, high-amplitude bouncy hit-recoil (28 cm / 1.35 rad), and low rotational drag. |
| 16 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/UltraCrisp_SubsteppedStacking` | L5 | 3 | `default_max_manifold_points=4`, `axis_relative_bias=0.98`, `substeps_per_frame=12`, `velocity_iterations=16`, `velocity_iterations=28`, `baumgarte_factor=0.16` | high / negligible / negligible | Rock-solid 30-block towers, stone arches, and dense warehouse pallets with zero micro-jitter: 12 TGS substeps x 16 velocity + 6 relaxation iterations, 240 Hz overdamped contacts (zeta=4.0), 0.1 mm penetration slop, 28-iteration ParallelSolver fallback, and razor-tight 0.9999 coplanar SAT quad manifolds. |
| 17 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/UnevenRocks_HighPrecisionTerrainIK` | L5 | 3 | `character_skin_width_cm=0.12`, `max_walkable_slope_deg=56`, `probe_above_cm=95`, `probe_below_cm=125`, `enable_active_edge_clamping=true`, `flat_edge_cos_threshold=0.9998` | low / negligible / negligible | Zero foot-hover and zero ankle-clipping over talus scree, boulders, and ruined stone steps: deep 95 cm above / 125 cm below terrain probes, 0.20 s predictive stride lookahead, 62 cm pelvis drop with 0.52 rad natural pelvic tilt, crisp 32/s foot convergence, 2-triangle BVH leaves, and strict active-edge clamping. |
| 18 | `Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/ZeroGravity_Orbital` | L5 | 5 | `gravity_mps2=0`, `global_damping_per_s=0.05`, `gravity_mps2=0`, `linear_damping=0.02`, `gravity_mps2=0`, `integrator=rk4` | low-medium / negligible / negligible | Authentic 0.0 m/s^2 orbital microgravity across TGS rigid bodies, Featherstone articulations, anatomical ragdolls, and XPBD cloth: ultra-low vacuum drag (0.001), full implicit gyroscopic torque conservation (8 Newton iterations, theta=1.0), and disabled sleeping so drifting tools and astronauts tumble indefinitely. |

### 3.4 FluidsContinuumAndDeform (17 Presets)

Calm harbor swells, Category-4 Beaufort 12 hurricanes, shallow coral surf breaks, molten basaltic lava, fine-droplet blood/water FLIP splashes, viscous coiling honey/oil pours, 2,048-brick VDB wildfires, pressurized steam quench plumes, 3,072-brick lingering battlefield smoke, MPM powder snow, cohesive bog mud, Drucker-Prager desert sand, brittle glass/ice fracture, 200 GPa 32-substep XPBD steel cables, flowing aero-coupled silk capes, Mach 343 Friedlander blast waves, and 100 m persistent snow-track caches.

| # | Preset ID | Layer | Modules | Key Tuned Parameters | Impact (CPU / GPU / Mem) | Summary |
| :-: | :--- | :-: | :-: | :--- | :--- | :--- |
| 1 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/BloodAndWater_FineSplash` | L5 | 2 | `grid_dim_x=128`, `grid_dim_y=128`, `swe_dx_m=0.12`, `swe_splash_emit_threshold=0.55` | low / high / medium-high | Crisp ballistic liquid splashes and combat sprays: fine 2.2 cm 128x128x96 APIC/FLIP grid with 262,144 particles, high-energy 0.96 FLIP blend, sharp 18 mm droplet splats smoothed on a 1024x1024 bilateral screen-space surface, strong droplet cohesion, deep crimson Beer-Lambert absorption, and sensitive 0.55 SWE splash triggers. |
| 2 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/BrittleIceAndGlass_MpmFracture` | L5 | 2 | `grid_dim_x=80`, `grid_dim_y=80`, `debris_velocity_scale=1.65`, `dust_plume_scale=0.25` | low-medium / high / medium | Razor-clean crystalline shattering: 8-substep 0.5 ms MPM continuum (2,400 kg/m^3, 163K particles) with hair-trigger 0.0012 stretch failure, steep 18.0 brittle damage softening, high 0.85 FLIP shard momentum retention, and paired low-dust high-spin 192-island rigid shard dispersion. |
| 3 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/CalmHarbor_SwellOcean` | L5 | 3 | `fft_dim=256`, `cascade_count=2`, `swe_dx_m=0.2`, `swe_foam_decay_per_s=0.85`, `fluid_density_kg_m3=1024`, `normal_drag_coeff=0.95` | negligible / low / low | Sheltered marina and lagoon water: gentle 4.5 m/s breeze over 25 km fetch, long aligned glassy swells (6.5 alignment, 0.55 low choppiness), capillary short-wave damping, minimal whitecaps, serene boat docking roll damping, and clean 20 cm harbor wake ripples. |
| 4 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DenseBattlefieldSmoke_LongVdb` | L5 | 3 | `brick_dim_x=32`, `brick_dim_y=32`, `air_dx_m=0.45`, `air_buoyancy_beta=0.014`, `vortex_decay_rate_per_s=0.07`, `curl_noise_amplitude_mps=0.75` | low / high / high | Heavy black-powder cannon banks, tactical smoke screens, and smoldering ruins hanging low for minutes: massive 3,072-brick sparse VDB footprint, ultra-low 0.9994 scalar decay, heavy 1.35 m/s^2 soot settling, combustion disabled for pure persistent smoke throughput, and slow rolling curl-noise ground drift. |
| 5 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DryDesertSand_DruckerPrager` | L5 | 3 | `cascade_pitches_cm=[1.2,4.8,19.2]`, `elastic_relax_tau_s=0.12`, `grid_dim_x=96`, `grid_dim_y=96`, `rain_rate_cm_per_s=0`, `evaporation_rate_per_s=1.2` | low / high / medium-high | Authentic cohesionless quartz dune sand (1,600 kg/m^3): Drucker-Prager 33.5 deg internal friction angle with 0.0 cohesion across 196K MPM grains, rapid 0.12 s dry slumping deformation clipmaps at 43 C, and synchronized 33.5 deg terrain dune avalanche relaxation (14/s). |
| 6 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/FlowingSilkCapes_SoftCloth` | L5 | 4 | `self_collision_cell_size_cm=0.75`, `self_collision_thickness_cm=0.06`, `xpbd_air_drag_coeff=0.72`, `xpbd_damping=0.992`, `sword_shed_circulation_coeff=0.78`, `body_shed_circulation_coeff=0.52` | medium / low-medium / medium | Billowing hero capes, dance garments, and courtyard banners: responsive 12-substep x 2-iter XPBD soft cloth (65K particles), expressive 1.65x flutter gain, authentic wet-cling darkening/damping (3.4 gain) in rain, aerodynamic 0.72 air drag coupled to sword/body vortex shedding, and snag-free 0.6 mm cloth self-collision. |
| 7 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/HoneyAndOil_ViscousPour` | L5 | 1 | `grid_dim_x=96`, `grid_dim_y=96` | low / high / medium | Silky viscous liquid-rope coiling and clinging oil ribbons: 96^3 3 cm APIC grid (131K particles), laminar 0.32 FLIP blend, 28 pressure iterations + 42 curvature-flow passes at 1024^2 for mirror-smooth menisci, strong wall adhesion (3.2 dx reach, 32 deg wetting angle), and warm golden amber Beer-Lambert translucency. |
| 8 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/HurricaneTyphoon_Beaufort12` | L5 | 4 | `fft_dim=1024`, `cascade_count=4`, `fluid_density_kg_m3=1026`, `normal_drag_coeff=1.65`, `reference_pressure_pa=93800`, `default_temp_c=26` | low-medium / high / high | Extreme cyclonic open ocean: 4x 1024x1024 JONSWAP FFT cascades (gamma 5.8) at 46 m/s hurricane winds and 750 km fetch, towering 640 m swell patches, violent 2.35 choppiness, relentless whitecap foam sheets, 938 hPa eye-wall barometric drop, and heavy hull hydro-slamming drag. |
| 9 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/MoltenLava_HighViscosityApic` | L5 | 3 | `blackbody_radiance_scale=5.5`, `incandescence_min_k=650`, `grid_dim_x=64`, `grid_dim_y=64`, `ambient_temp_k=340`, `thermal_buoyancy_mps2_per_k=0.032` | low / medium-high / medium | Heavy 2,650 kg/m^3 glowing pahoehoe lava streams: APIC-dominant (0.15 FLIP blend) high-viscosity creeping dynamics, thick sticky rock friction (1.35), 36-pass glossy molten surface smoothing, intense 5.5x blackbody incandescence, and rising VDB volcanic heat-shimmer plumes. |
| 10 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PersistentSnowTracks_100mCache` | L5 | 3 | `cascade_pitches_cm=[1.5,6,32]`, `elastic_relax_tau_s=3.5`, `pitch_cm=8`, `elastic_relax_tau_s=3.5`, `deform_window_extent_cm=10000`, `deform_enabled=true` | low / medium / medium-high | Long-range tracking trails for patrols, sleds, wildlife, and combat footwork across snowfields: 100 m (10,000 cm) terrain clipmap deformation window backed by 32,768 persistent sparse pages across [1.5, 6.0, 32.0] cm nested cascades, ultra-sensitive 8 um eviction threshold, slow -10 C sintering, and zero rain washout. |
| 11 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PowderSnow_DeepFootprints` | L5 | 3 | `cascade_pitches_cm=[1,4,16]`, `elastic_relax_tau_s=2.5`, `pitch_cm=6`, `elastic_relax_tau_s=2.5`, `grid_dim_x=96`, `grid_dim_y=96` | low / high / medium-high | Fluffy 220 kg/m^3 freshly fallen powder snow: fine 3.5 cm 96x96x64 MPM continuum (196K particles) with soft elasto-plastic compaction (0.018 compression, 0.0045 stretch, 6.5 hardening), coupled to razor-sharp 1 cm near-cascade nested deformation clipmaps (-7 C) with gentle live snowfall track fill. |
| 12 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ShallowCoral_ShorelineBreak` | L5 | 3 | `surface_tension_scale=1.15`, `curvature_smooth_iterations=28`, `fft_dim=512`, `cascade_count=3`, `swe_dx_m=0.15`, `swe_dt_s=0.00833333` | negligible / medium-high / medium | Crystal-clear tropical beaches and reef shelves: strong bathymetric shoaling (1.35 exponent, 0.68 breaking ratio, 1.45 break strength) over a 6.5 m shelf coupled into a high-resolution 256x256 (0.18 m/cell) SWE surf zone with lingering sea-foam lace and turquoise low-absorption Beer-Lambert optics. |
| 13 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ShockwaveBlast_Mach343_Aero` | L5 | 2 | `air_dx_m=0.3`, `air_dt_s=0.0166667`, `max_vortex_particles=16384`, `max_shockwaves=128` | medium / medium / low-medium | Concussive explosions, cannon muzzle blasts, and whipping blade wakes: 128 simultaneous Mach 343 m/s Friedlander blast waves (sharp 2.8 positive-phase decay, 1.85 shockwave punch), 16,384 vortex particles down to 1.5 cm tight cores, strong 0.95 sword-shed circulation, and 60 Hz 30 cm baroclinic air-grid coupling. |
| 14 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/SteamVent_QuenchPlume` | L5 | 3 | `max_active_bricks=1024`, `max_emitters=64`, `air_dx_m=0.25`, `air_buoyancy_beta=0.068`, `default_temp_c=32`, `default_relative_humidity=0.98` | negligible / medium-high / medium | Geothermal geysers, locomotive relief valves, and blacksmith oil/water quench tanks: explosive 6.5x flash-steam yield with 5.2x vapor expansion, rapid 1,450 K latent quench cooling and 12.0 fuel suppression, crisp 14 cm VDB billowing plumes rising at 16.5 m/s^2 steam buoyancy, and saturated warm condensation. |
| 15 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/SteelCablesAndArmor_200GPa_Xpbd` | L5 | 2 | `self_collision_cell_size_cm=0.5`, `self_collision_thickness_cm=0.12`, `substeps_per_frame=32`, `solver_iterations=4` | high / medium / medium | Zero-sag ultra-stiff steel rigging, suspension cables, and chainmail hauberks: 32 XPBD substeps x 4 iterations eliminating rubber-band elongation, expanded 65K Cosserat rod & 262K stretch constraint pools, minimal wet-softening (0.05), high 1.8 tear strain, damped metallic flutter (0.2), and tight 5 mm self-collision spatial hashing. |
| 16 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ThickMud_HighDragMpm` | L5 | 4 | `cascade_pitches_cm=[1.5,6,24]`, `elastic_relax_tau_s=4.5`, `pitch_cm=8`, `elastic_relax_tau_s=4.5`, `mud_density_kg_m3=1780`, `mud_viscosity_m2_s=0.045` | low / medium-high / medium | Heavy 1,780 kg/m^3 clay-bog mud and rain-soaked trenches: cohesive visco-plastic MPM (0.032 cohesion, 4.5 Pa*s viscosity, 1.15 sticky boundary friction, 0.982 high drag), waterlogged slow-draining deformation fields (0.25/s drainage, 4.5 s rebound tau), and thick clinging APIC mud splashes. |
| 17 | `Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/WildfireInferno_VdbCombustion` | L5 | 3 | `brick_dim_x=32`, `brick_dim_y=32`, `air_buoyancy_beta=0.085`, `air_vorticity_eps=0.65`, `max_vortex_particles=8192`, `vortex_stretching_scale=1.8` | low-medium / high / high | Roaring crown wildfire and oil-depot conflagration: 2,048 active 32^3 sparse VDB bricks, 128 emitters, 256 radiant fire GI probes, vigorous Arrhenius heat release (2,400 K, 2,800 K peak excess), 2.8x explosive thermal expansion, strong 0.95 fire-whirl vorticity, and turbulent 8K aero vortex firestorm drafts. |

---

## 4. Curated Multi-Pack Stacking Recipes

Each recipe below combines orthogonal layers so lighting, surface weathering, terrain, ocean/atmosphere, and physics reinforce one another without hand-tuning:

### 4.1 Tropical Monsoon Jungle & Muddy Cratered Siege

Saturated rainforest foliage, towering 13.5 km lightning anvil, cratered SDF mud trenches, lingering battlefield smoke, and heavy realism ragdolls.

```cpp
PresetLibrary::applyStack( {
    "Performance/M5Max_4K60_Ultra",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MonsoonDownpour_Saturated",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ThunderheadAnvil_InternalLightning",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/LushJungle_CanopyDensity",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/CrateredBattlefield_SDF",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ThickMud_HighDragMpm",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DenseBattlefieldSmoke_LongVdb",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/LethalRealism_HeavyInertiaRagdoll",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MonsoonDownpour_Saturated:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ThunderheadAnvil_InternalLightning:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/LushJungle_CanopyDensity:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/CrateredBattlefield_SDF:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ThickMud_HighDragMpm:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DenseBattlefieldSmoke_LongVdb:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/LethalRealism_HeavyInertiaRagdoll
```

### 4.2 High-Alpine Arctic Expedition & 100 m Snow Tracking

Deep -23 C blue glacial ice, 1,800 m eroded alpine peaks, fluffy powder footprints, 100 m persistent snow tracks, and crisp boulder Terrain IK.

```cpp
PresetLibrary::applyStack( {
    "Performance/M5Max_4K60_Ultra",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/GlacialPermafrost_250K",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/AlpinePeaks_ErodedRidges",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ClearingPostStorm_GodRays",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PowderSnow_DeepFootprints",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PersistentSnowTracks_100mCache",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/UnevenRocks_HighPrecisionTerrainIK",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/GlacialPermafrost_250K:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/AlpinePeaks_ErodedRidges:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ClearingPostStorm_GodRays:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PowderSnow_DeepFootprints:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/PersistentSnowTracks_100mCache:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/UnevenRocks_HighPrecisionTerrainIK
```

### 4.3 Category-4 Hurricane Naval Armada

46 m/s Beaufort 12 monster swells, 938 hPa eye-wall barometric pressure, buoyant seawater fleets, coastal chloride corrosion, and cyclonic thunderheads.

```cpp
PresetLibrary::applyStack( {
    "Performance/M5Max_4K60_Ultra",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/CoastalSaltSpray_Corrosion",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ThunderheadAnvil_InternalLightning",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/FloatingArmada_ArchimedesBuoyancy",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/HurricaneTyphoon_Beaufort12",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/CoastalSaltSpray_Corrosion:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ThunderheadAnvil_InternalLightning:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/FloatingArmada_ArchimedesBuoyancy:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/HurricaneTyphoon_Beaufort12
```

### 4.4 Volcanic Caldera & Foundry Hearth Quench

Charred tephra ash, 1,400 K blackbody hearth metallurgy, viscous molten basalt APIC rivers, erupting steam quench plumes, and raging VDB wildfire.

```cpp
PresetLibrary::applyStack( {
    "Performance/HeroCinematic_OfflineCapture",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/VolcanicAsh_Charred",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MoltenForge_1400K_Incandescence",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/MoltenLava_HighViscosityApic",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/SteamVent_QuenchPlume",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/WildfireInferno_VdbCombustion",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/HeroCinematic_OfflineCapture:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/VolcanicAsh_Charred:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MoltenForge_1400K_Incandescence:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/MoltenLava_HighViscosityApic:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/SteamVent_QuenchPlume:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/WildfireInferno_VdbCombustion
```

### 4.5 Royal Palace Fencing Duel & Couture Silk Drapery

Honed clearcoat marble floors, anisotropic satin & velvet textiles, billowing aero-coupled silk capes, strict bilateral blade-tip CCD, agile kip-up recovery, and fine splash optics.

```cpp
PresetLibrary::applyStack( {
    "Performance/HeroCinematic_OfflineCapture",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/PolishedMarble_Palace",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/VelvetAndSilk_RoyalTextiles",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/FlowingSilkCapes_SoftCloth",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/HighSpeedProjectiles_StrictCCD",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/QuickRecovery_AgileGetUp",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/BloodAndWater_FineSplash",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/HeroCinematic_OfflineCapture:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/PolishedMarble_Palace:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/VelvetAndSilk_RoyalTextiles:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/FlowingSilkCapes_SoftCloth:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/HighSpeedProjectiles_StrictCCD:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/QuickRecovery_AgileGetUp:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/BloodAndWater_FineSplash
```

### 4.6 Orbital Zero-G Aerospace Station & Armored Mech Boss

Anisotropic Grade-5 titanium hulls, 0.0 m/s^2 orbital free-fall with implicit gyroscopic conservation, detachable multi-part boss armor, and gouged steel plates.

```cpp
PresetLibrary::applyStack( {
    "Performance/Competitive_120Hz_LowLatency",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/BrushedTitanium_SciFi",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/BattleScarred_GougedArmor",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/ZeroGravity_Orbital",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/MultiPartMachine_DetachableArmor",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/SteelCablesAndArmor_200GPa_Xpbd",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/Competitive_120Hz_LowLatency:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/BrushedTitanium_SciFi:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/BattleScarred_GougedArmor:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/ZeroGravity_Orbital:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/MultiPartMachine_DetachableArmor:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/SteelCablesAndArmor_200GPa_Xpbd
```

### 4.7 Subterranean Karst Cavern & Crypt Exploration

15 cm volumetric SDF overhangs and stone arches, seeping medieval damp masonry, boulder Terrain IK, and tight 48-hull V-HACD collision geometry.

```cpp
PresetLibrary::applyStack( {
    "Performance/M5Max_4K60_Ultra",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MedievalDungeon_DampStone",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/KarstCaves_DeepOverhangs",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/PreciseConvex_VhacdTightFit",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/UnevenRocks_HighPrecisionTerrainIK",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/MedievalDungeon_DampStone:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/KarstCaves_DeepOverhangs:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/PreciseConvex_VhacdTightFit:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/UnevenRocks_HighPrecisionTerrainIK
```

### 4.8 Arid Sahara 8 km Dune Canyon & Sandstorm

45 C sandblast UV bleaching, 33.5 deg Drucker-Prager cascading dune sand, unobstructed 8 km tundra/desert sightlines, and high-speed 65 m/s open-world streaming.

```cpp
PresetLibrary::applyStack( {
    "Performance/M5Max_4K60_Ultra",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/DesertSandstorm_Abrasion",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/SparseTundra_WideVista",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/MegaWorld_8km_HighIoBudget",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DryDesertSand_DruckerPrager",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/DesertSandstorm_Abrasion:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/SparseTundra_WideVista:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/MegaWorld_8km_HighIoBudget:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DryDesertSand_DruckerPrager
```

### 4.9 Epic Siege Battlefield (131K Debris + 1,024 Tiered Ragdolls)

Reinforced masonry rampart fracture, 131K GPU collision debris storm, 1,024-pool tiered crowd ragdolls, Mach 343 blast waves, and lingering cannon smoke.

```cpp
PresetLibrary::applyStack( {
    "Performance/MassiveScale_StressBench",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ReinforcedMasonry_HeavyFracture",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/DenseDebris_131K_GpuCollision",
    "Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/MassiveBattle_CrowdRagdoll_Tiered",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ShockwaveBlast_Mach343_Aero",
    "Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DenseBattlefieldSmoke_LongVdb",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/MassiveScale_StressBench:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/ReinforcedMasonry_HeavyFracture:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/DenseDebris_131K_GpuCollision:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/RigidCollisionAndRagdoll/MassiveBattle_CrowdRagdoll_Tiered:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/ShockwaveBlast_Mach343_Aero:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/FluidsContinuumAndDeform/DenseBattlefieldSmoke_LongVdb
```

### 4.10 Studio 4K Photogrammetry Look-Dev & Measured BRDF Calibration

Sub-pixel 0.35 px Nanite-class Cluster LOD zoom, 16K-op native Metal Substrate graphs, high-precision 180-iter inverse BRDF fitting, and Belcour thin-film showcase.

```cpp
PresetLibrary::applyStack( {
    "Performance/HeroCinematic_OfflineCapture",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/OilSlick_ThinFilmIridescence",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/InverseBrdf_HighPrecisionFit",
    "Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/Substrate_16K_Ops_ComplexGraphs",
    "Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/NaniteClusterLod_UltraCrispZoom",
} );
```

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/HeroCinematic_OfflineCapture:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/OilSlick_ThinFilmIridescence:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/InverseBrdf_HighPrecisionFit:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/MaterialsAndSurfaces/Substrate_16K_Ops_ComplexGraphs:\
OrraMetal/Engine/Presets/Packs/WorldMaterialsAndPhysics/WorldTerrainAndClouds/NaniteClusterLod_UltraCrispZoom
```

---

## 5. Module Coverage & Strict Validation Guarantee

Pack P2 touches **49 unique mirrored Engine modules**, achieving **100% coverage (43 / 43)** across `OrraMetal/Engine/Config/{Materials,World,Physics}/**` plus **6 tightly coupled adjacent modules**:

| Domain | Covered Base Schemas |
| :--- | :--- |
| **Combat** (1) | `Combat/part_break_system_config.json` |
| **Geometry** (1) | `Geometry/collider_fitter_config.json` |
| **Materials** (7) | `Materials/Frontier/inverse_brdf_fitter_config.json`, `Materials/Frontier/procedural_microstructure_config.json`, `Materials/Frontier/stratified_interior_config.json`, `Materials/Frontier/thermomechanical_phase_config.json`, `Materials/material_traits_config.json`, `Materials/substrate_material_config.json`, `Materials/weathering_field_config.json` |
| **Physics** (27) | `Physics/Collision/Frontier/gpu_collision_pipeline_config.json`, `Physics/Collision/Frontier/sat_manifold_clipper_config.json`, `Physics/Collision/Frontier/screw_ccd_and_scene_queries_config.json`, `Physics/Collision/gjk_epa_config.json`, `Physics/Collision/qbvh4_config.json`, `Physics/Deformation/MultiScale/nested_deformation_clipmap_config.json`, `Physics/Deformation/MultiScale/surface_dent_gouge_config.json`, `Physics/Deformation/deformation_field_config.json`, `Physics/Fluids/Frontier/apic_flip_liquid_config.json`, `Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json`, `Physics/Fluids/Frontier/sparse_fluid_vdb_config.json`, `Physics/Fluids/fluid_gas_compute_config.json`, `Physics/Frontier/aero_vortex_field_config.json`, `Physics/Frontier/mpm_continuum_config.json`, `Physics/Frontier/xpbd_soft_body_cloth_config.json`, `Physics/IK/terrain_ik_config.json`, `Physics/Ragdoll/Frontier/anatomical_ragdoll_constraints_config.json`, `Physics/Ragdoll/Frontier/euphoria_balance_controller_config.json`, `Physics/Ragdoll/Frontier/pose_matched_get_up_and_crowd_config.json`, `Physics/Ragdoll/articulated_ragdoll_config.json`, `Physics/Rigid/Frontier/featherstone_articulation_config.json`, `Physics/Rigid/Frontier/mesh_sdf_buoyancy_collider_config.json`, `Physics/Rigid/Frontier/tgs_soft_ccd_solver_config.json`, `Physics/Rigid/joints_config.json`, `Physics/Rigid/parallel_solver_config.json`, `Physics/Thermo/condensation_config.json`, `Physics/Thermo/liquid_properties_config.json` |
| **Render** (3) | `Render/Lighting/physical_sky_atmosphere_config.json`, `Render/Visuals/aaa_shading_models_config.json`, `Render/WaveOptics/glint_polarized_vrs_config.json` |
| **Streaming** (1) | `Streaming/resource_stream_engine_config.json` |
| **World** (9) | `World/Clouds/nubis_clouds_config.json`, `World/Destruction/destruction_system_config.json`, `World/GI/voxel_irradiance_config.json`, `World/Placement/procedural_placement_config.json`, `World/Terrain/Volumetric/terrain_svt_and_erosion_config.json`, `World/Terrain/Volumetric/volumetric_terrain_sdf_config.json`, `World/Terrain/terrain_clipmap_config.json`, `World/cluster_lod_dag_config.json`, `World/world_partition_config.json` |

### Strict Validation Contract

- **1-to-1 Base Config Mapping:** Every overlay file maps directly to an existing mirrored base file under `OrraMetal/Engine/Config/**`.
- **Strict RFC 8259 & Exact Type Parity:** Zero duplicate JSON keys, zero `NaN`/`Infinity`, zero unknown keys at any nesting depth, and exact JSON value-kind parity (`bool`, `int`, `float`, `string`, `array`, `object`) matching both `PresetLibrary::auditDirectorySchema` and strict `ConfigReader::finishStrict()`.
- **Live C++ `fromConfig()` Bounds & Cross-Field Invariants:** Every deep-merged preset satisfies all 49 C++ `fromConfig()` range checks and cross-field invariants (power-of-two FFT/hash/cell dimensions, `hash_table_capacity >= 2 * max_bricks`, `far_footprint_mm > 4 * close_footprint_mm`, `char_full_temp_k > char_onset_temp_k`, strictly increasing `cascade_pitches_cm`, monotonic streaming rings, `dazed_latency_max_s >= dazed_latency_min_s`, and `compiler.reject_osl_nodes == true`).
- **Zero Game Leakage:** 100% game-agnostic `Engine/` assets verified with `Tools/orra mirror --include-tests`.
