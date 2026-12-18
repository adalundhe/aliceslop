---
name: groom-anatomy-and-character-motion
description: "Use when building or testing GPU strand hair/groom, anatomical skeletons, musculotendon biomechanics, GPU muscle/fascia/skin deformation, non-humanoid creature rigs, compiled animation graphs, or anatomical wireframe inspection through CharacterMotionAndBioStudio and stepMotionAndGroom()."
---

# Groom, anatomy, and character motion

`engine::api::CharacterMotionAndBioStudio` (`OrraMetal/Engine/API/CharacterMotionAndBioStudio.hpp`, config `OrraMetal/Engine/Config/API/character_motion_and_bio_studio_config.json`) brings together OrraMetal's skeletal rigging, GPU strand hair, musculotendon/fascia deformation, creature rigging, compiled animation graphs, and wireframe inspection tools.

## Core modules and headers

| Subsystem | Header (`OrraMetal/Engine/`) | Capabilities |
|---|---|---|
| Groom & Hair Engine | `Rigging/Groom/GroomAndHairEngine.hpp` | XPBD guide-strand simulation (`4` substeps, stretch/bend/twist compliance), voxel self-collision, capsule friction, Marschner hair shading, Fourier Opacity Maps (FOM `256x256`), wetness clumping/mass/damping, Blender curve-groom ingestion, `< 16 MiB` VRAM for 100K strands |
| Anatomical Skeleton Rig | `Rigging/Frontier/AnatomicalSkeletonRig.hpp` | Measured bone chains, distinct ball-and-socket / hinge / pivot / gliding / coupled joint limits, zero joint displacement |
| Musculotendon & Physiology | `Biomechanics/MusculotendonAnatomy.hpp`, `PhysiologyExertion.hpp` | Individual muscle/tendon state, body mass vs. carried mass separation, multi-compartment exertion, heart rate, ventilation, core temperature, vocal exertion drive (`exportVocalExertionDrive()`) |
| GPU Muscle / Fascia / Skin | `Biomechanics/GpuMuscleFasciaSkin.hpp` | Metal 3.1 volumetric muscle bulge, sliding fascia, and micro-skin deformation |
| Non-Humanoid Creatures | `Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp` | Quadruped/multi-limbed/winged/serpentine IK, gait synthesis, VAT crowd atlas (`VatCrowdAtlas` / `VatCrowdSampler`) |
| Anim Graph Compiler | `Animation/Frontier/AnimGraphCompiler.hpp` | Compiled state machines, blend trees, `AnimGraphBuilder` / `AnimGraphInstance`, paired with `LearnedMotionMatching`, `LocomotionWarping`, `ProceduralAnimationModifiers`, `SyncedInteractionWarp`, `CrowdAnimBatcher` |
| Rigging Helpers | `Rigging/ControlRig.hpp`, `FullBodyIK.hpp`, `RbfCorrectives.hpp`, `Retargeter.hpp`, `Frontier/FacialRigSystem.hpp`, `AutoRigBuilder.hpp`, `GpuSkinningAndMicroDeform.hpp`, `NeuralTissueDeformer.hpp`, `PoweredAnimationRig.hpp` | 96-AU FACS facial rig, RBF pose-space correctives, full-body IK, powered physics rigs |
| Wireframe Studio | `Tools/AnatomicalWireframeStudio.hpp` | True side/front/3-quarter unobstructed anatomical wireframe blocking & proportion review |

## Coupled `stepMotionAndGroom()` workflow

```cpp
#include "Engine/API/CharacterMotionAndBioStudio.hpp"
using namespace engine::api;

CharacterMotionAndBioStudio motion;
(void)motion.initialize(configs);
(void)motion.enableGroomAndHair();
motion.bindPhysicalFieldBus(&fieldBus);

// Single zero-alloc call: steps biomechanics, pulls live wind + rain/surface
// wetness from PhysicalFieldBus into GroomAndHairEngine, and steps/shades hair.
MotionAndGroomStepReport rep = motion.stepMotionAndGroom(
    engine::units::Seconds{ 1.0f / 60.0f },
    engine::units::Pos3Meters{ 0.0f, 0.0f, 1.6f },
    /*stepBio=*/ true,
    /*shadeGroom=*/ true);
```

When `PhysicalFieldBus` is bound (automatic inside `OrraEngine`), `stepMotionAndGroom()` reads:
- `velocityPressure()` for 3D wind vectors (`setWind()`),
- `thermalPhase()` for rain rate (`rainRateMmHr / 12.0f`) and ambient wind fallback,
- `surfaceLiquid()` for splash/film wetness (`poreSaturation01 + 0.25 * filmThicknessMm`),

and drives Groom wetness clumping, extra wet mass, and damping automatically before running XPBD and optional Marschner/FOM shading.

## Project rules for Nell in Saint Orra

- **Never substitute `Engine/Biomechanics` for Nell's exertion in Saint Orra.** Nell has one exertion model owned by `FOrraSim::UpdateEffort` in the live simulation; never introduce a second stamina counter or renderer-owned recovery.
- **Keep all of Nell's Blender work intact**: mesh detail, rig, weights, correctives, feet/toes, spine/pelvis, fingers, neck/head coupling, full face/eyes/eyelashes, skin deformation, groom/hairline, textiles, and resting performance.
- **Review movement before dressing it**: follow `Tools/Skills/animation-blocking/SKILL.md` with `AnatomicalWireframeStudio` before verifying on the fully dressed character in motion.

## Verification and tests

- Check VRAM honesty on 100K-strand grooms via `GroomVramBudgetReport` (`residentTotalBytes <= 16 MiB` ceiling vs. 192 MiB UE 5.9 baseline).
- Tests: `GroomAndHairEngineTest`, `FrontierBiomechanicsTest`, `FrontierRiggingTest`, `NonHumanoidRiggingAndAnimTest`, `FrontierAnimationTest`, `FrontierAnimationModelingTest`, `RiggingGeometryPipelineTest`.
