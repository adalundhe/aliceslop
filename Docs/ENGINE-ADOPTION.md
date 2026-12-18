# Saint Orra entirely on the OrraMetal engine

The plan for moving the game onto the engine's own systems, Frontier first. Written 17 December 2026 from five
read-only studies in `Saved/OrraMetal/Studio/research/engine-adoption/` (bodies, world, minds, assets, pipeline).
Their key claims were checked against the code. Nothing here has been built yet.

## Where the game stands

- The game binary (`Saved/OrraMetal/SaintOrra`, built 16:38 on 17 Dec) compiles in **79 of the engine's 356
  subsystems (22%)** and **8 of 92 Frontier ones**. That is measured from its own twelve objects (Cast, City, Deep,
  Groom, Lids, Mourners, Nell, Physics, Players, Procession, Rig, Runtime). Fewer still are called while it runs.
- **Zero** of the 7 animation, 12 rigging and 3 biomechanics subsystems are compiled in; Render 2 of 37, Shaders 0 of
  10, World 1 of 20.
- **Composition:** the engine's own composition (`API/OrraEngine`, its Studios, `stepFrame`) is not used. Runtime.mm
  wires everything by hand and steps it once per 120 Hz command. The event bus is compiled in but never used.
- **Nell:** her body is posed by the game's procedural rig (`Characters/Nell/Rig.cpp:2601`, from about 9,300 lines in
  `Characters/Locomotion`). None of the engine's animation, rig or biomechanics systems takes part. Her effort model
  is game code kept in an old folder (`AliceSlop/Source/AliceSlop/OrraWork.inl`, `OrraExertion.h`).
- **Rendering:** the game runs its own frame of about 25 passes (`Runtime.mm`). It has its own TAA, lights, shadows,
  sky, weather and reflections, and forces the engine's colour print to `linear_bypass`. Live play misses 60 fps even
  at 1280×720 (median 33–75 ms dry, 391–433 ms wet).
- **Physics and world:** the game uses the engine's collision trees, liquid properties and island settings. It has
  its own rigid solver, fracture, particles, water and drainage (about 47,000 lines).
- **AI and audio:** perception, sighting, witnesses and enemies are game code; one engine call is live. Only the
  engine's spatial audio is used.
- **Content:** none goes through the engine. The game reads 35 formats of its own with hand-written readers, from
  `AliceSlop/Content/Orra`. The engine's Maya bridge, cooker, bundles, provenance and streaming are compiled into
  tools only.
- **Pipeline:** the game cannot be launched, checked or packaged since the Python tools were removed (about 15:54
  local on 17 Dec). Launchers, the Makefile's tests and packaging still call deleted scripts. No build record in the
  version the game checks is written any more.

## Tracks, in order

### 0. The game builds, launches and is checked on the engine's pipeline
Nothing else can be verified until this works.
- A build record the game accepts (the game checks version 2, `Shot.hpp:435`; `orra provenance build` writes another
  layout and hashes its own config by default), and `orra launch`/`stop`.
- Fix or replace every launcher, Makefile test and packaging step that calls a removed tool. Stop the engine's
  governance code from emitting `serial-unreal.py` steps (`EngineGovernance.hpp:3288, 7985`) and change the test that
  asserts it.
- Integration's native game compile (private Union630 copies) lands in the shared tree as OrraDag steps, with graph,
  HTN and resource generation as build steps (Nell's team has these privately).
- `Tools/orra` rebuilds itself when its source changes.
- Owner: Integration (no post since 14:43 on 17 Dec). Studio offers to take any part Integration hands over.

### 1. Composition and core
- The game is composed through `OrraEngine` and its Studios. For tape replay to keep matching, `stepFrame` must split
  into a simulation step at 1/120 s per command and a presentation step. Something must call
  `PhysicalFieldBus::beginFrame`, and the tick rate must come from config, not the `SimulationHz` constant.
- Witnesses, enemies and wildlife become engine entities with messages, and use the event bus.

### 2. Content through the engine (Maya first)
- Fix the engine's Maya importers and test them on Nell's real scenes. The binary importer reads a 4-byte form type
  as 8 bytes and cannot read any of her `.mb` files. The text importer reads only translation and scale: no rotation,
  joint orient, curves, skin, blend shapes, UVs or normals.
- A real Maya plugin built on Maya's API (today it only passes the file path on), an animation-curve resource that
  holds scalar control channels (her phrases), and character sections (skeleton, skin, curves) in the cooked bundle.
  Add a runtime loader so the game reads bundles through the engine's resource streaming, and an animation channel
  in the provenance ledger.
- Then move the game's content out of `AliceSlop/Content/Orra` and its hand-written readers.

### 3. Nell and every character on the engine
The engine governs her motion; her clips stay hand-authored in Maya.
- Her Maya phrases as engine clips on an engine skeleton (`AnimationRuntime`), then the locomotion graph
  (`AnimGraphCompiler`) with foot locking and warping.
- Her one effort model owned by `Biomechanics/PhysiologyExertion`. It must first gain burst and commitment, landing
  economy, central fatigue, wetness, three-compartment local fatigue and the motor delay. The combat timeline's own
  breath refund must not become a second recovery path.
- **New engine systems**, generic enough for enemies:
  - a movement-mode controller (walk, fall, crouch, hang, climb) on the existing capsule movement;
  - traversal detection (ledges, vaultable edges, ladders, hang points) feeding the existing vault and ledge warper;
  - a character layer that turns input into intent and clip choice in one ordered tick, with lock-on and input
    contexts.

  `Engine/Character/CharacterTypes.hpp` (untracked, written on 17 Dec) only names these; nobody has claimed them.
  Roughly 800–2,500 lines each.
- Sword set and parries through `Combat/ActionTimeline` and `PostureAndClash`; physical response through the powered
  rig, balance and get-up.
- Not for Nell: `LearnedMotionMatching` (it decodes poses), `NeuralTissueDeformer`, `AutoRigBuilder`.
- Bugs in the way: #42 (foot never follows the ground down), #60 (vault sinks through the floor), #64 (foot roll
  ignores slope), #6 (true side view mirrored), #63, #67.

### 4. Rendering and the world
In order:
1. The engine's frame renderer, render graph and pacing.
2. The engine's GPU liquid solvers for the wet street.
3. Visibility buffer and GPU visibility.
4. AgX colour.
5. The three Frontier weather systems.
6. Physical sky and Nubis clouds.
7. Engine shadows and lights.
8. HybridReflections and the engine's TAA.
9. The Frontier rigid solver, then destruction.
10. Engine streaming and cooking, so the game reads the `Content.orrapak` it already packages.

Notes:
- The engine's two AgX paths disagree with each other (`HdrDisplayAndGrading.h:53` against `PostProcess.h:57`).
- The engine lacks pipe and drain hydraulics, a baked streamed light field, a rain shelter field, a building-kit
  grammar to replace `City.cpp`, and luminaires driven by gas or electric supply.
- Bugs in the way: #1 (auto-exposure 34× too bright), #2 (GGX furnace), #3 (fire mass), #40 (film on a slope), #81
  (wall heat capacity).

### 5. AI, audio and the rest
- Engine perception for witnesses, enemies and wildlife. Its rate bugs matter at the game's 120 Hz (#4, #5, #75,
  #86–88, #90). Then the trigger system and encounter choreographer, crowds and wildlife.
- `AudioStudio` with sound propagation, foley and the mix in place of the game's own rain, thunder and impact
  synthesis.
- Engine saves and replay, telemetry and capture proof.

## Decisions (17 December)
1. **Native rendering.** The game renders 3840×2160 natively at 60 fps; no MetalFX upscaling.
2. **Nell moves fully into Maya.** Her body, skeleton, face, groom, yoke, skirt, feet and boots move from Blender into
   Maya, with nothing lost. Studio is doing this.
3. **The engine character systems are being built** (`OrraMetal/Engine/Character/`: CharacterMovementController,
   TraversalDetector, KineticParkourAndFlow). Studio feeds its findings to that work and does not duplicate it.

## Leads, not yet bugs
Found by reading, not yet reproduced with numbers, so not in `Docs/BUGS.md`:
- `CharacterMotionAndBioStudio.hpp:992` steps the muscles at the rest pose only.
- `PhysiologyExertion.hpp:438` drops time beyond 0.25 s per step.
- The engine Maya importers' defects beyond the form type (`DccBridgeEngine.hpp:2230–2323, 3751`).
- The Clang module cache pinned to an absolute path (`OrraDag.hpp:7536`).
- The CLI ignoring project config overrides (`OrraCli.mm:5776`).
