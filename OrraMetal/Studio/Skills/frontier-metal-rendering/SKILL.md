---
name: frontier-metal-rendering
description: "Use when building or tuning Metal 3.1 Frontier rendering pipelines through FrontierRenderStudio and EngineFrameRenderer's 16-stage Frontier hooks. Covers BindlessResidencyAndVisBuffer, AsyncRenderGraphTbdrAndProfiling (FLIP/SSIM/CIEDE2000), MetalFxUpscalingOpticalFlowAndUnifiedTlas, SpatiotemporalDenoiserAndRayReconstruction, and Dynamic4DGSAndNeuralEngineRuntime."
---

# Frontier Metal 3.1 rendering

`engine::api::FrontierRenderStudio` (`OrraMetal/Engine/API/FrontierRenderStudio.hpp`, config `OrraMetal/Engine/Config/API/frontier_render_studio_config.json`) manages OrraMetal's opt-in Apple Silicon Metal 3.1 rendering stack and auto-wires it into `EngineFrameRenderer` (`OrraMetal/Engine/Render/EngineFrameRenderer.hpp`). All 19 optional subsystems default to `false` (`0 B` until enabled).

## Core Frontier GPU modules

| Module | Header (`OrraMetal/Engine/Render/`) | Capabilities |
|---|---|---|
| Bindless & VisBuffer | `Frontier/BindlessResidencyAndVisBuffer.hpp` | Unified global bindless descriptor tables (buffers, textures, samplers, TLAS), `MTLResidencySet` capacity budgeting, 64-bit Visibility Buffer (`2560x1440` default + half-width checkerboard), Hi-Z pyramid |
| Async RenderGraph & TBDR | `Graph/AsyncRenderGraphTbdrAndProfiling.hpp` | Async compute overlap scheduling, transitive barrier pruning, automatic Apple Silicon TBDR subpass fusion (32x32 tiles, 32 KiB imageblock budget), `MTLCounterSampleBuffer` GPU pass timing, closed-loop PID DRS governor, roofline/occupancy gate (`546 GB/s`, `18 TFLOPS`), perceptual FLIP / SSIM / CIEDE2000 regression gate |
| MetalFX, Optical Flow & TLAS | `Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp` | Native `MTLFXTemporalScaler` / `MTLFXSpatialScaler` with compute fallback, reactive mask, Halton jitter + MIP LOD bias, optical-flow 120 Hz frame extrapolation with disocclusion inpainting, unified scene BLAS compaction & TLAS refit/rebuild manager (`kRayMaskReflection`, `kRayMaskGiBounce`, etc.) |
| Denoiser & Ray Reconstruction | `Denoising/SpatiotemporalDenoiserAndRayReconstruction.hpp` | Diffuse (32 frames) + specular (16 frames) temporal accumulation, virtual specular motion vectors, firefly luma clamping, 4-pass a-trous spatial filter, FP16 neural ray reconstruction (`vram_budget_mib: 12.0` vs. 128 MiB baseline) |
| Dynamic 4DGS & MPSGraph | `Neural/Dynamic4DGSAndNeuralEngineRuntime.hpp` | 4D Gaussian Splatting with temporal hex-plane deformation & relighting, depth compositing, and live Apple `MPSGraph` hardware MLP inference (`16 MiB` default VRAM cap) |

Additional opt-in stages wired by the same Studio: `RenderGraph`, `FrameSyncRing`, `FramePacer`, `CheckerboardTAA`, `HiZPyramid`, `NeuralRadianceCache`, `NeuralTextureCompression`, `Stylized2DPortalXrSensor`, `GlintPolarizedVrs`, `CoupledOitGpuVfx`, `VolumetricBeamsAndFluidDecals`, `WaveOpticsLensesAndPhotochemicalSensor`, and `MasterGafferGripAndDiColorFinishing`.

## `EngineFrameRenderer` 16-stage Frontier hooks

`EngineFrameRenderer` defines 16 deterministic render stages (`EngineRenderStage::AsyncComputePrepass` through `Present`):

1. `AsyncComputePrepass`
2. `ViewDependentStreaming`
3. `GpuVisibility`
4. `DepthAndGBuffer`
5. `Shadows`
6. `DirectLighting`
7. `GiRadiance`
8. `Reflections`
9. `AtmosphereAndClouds`
10. `CoupledOitVfx`
11. `HdrCompose`
12. `CinemaOptics`
13. `TaaAndUpscale`
14. `HdrGradingAndScopes`
15. `UiOverlay`
16. `Present`

Each stage accepts up to `kEngineFrameMaxFrontierHooksPerStage` (`4`) registered hooks (`FrontierStageHookHandle`) in one of three modes (`FrontierStageHookMode`):
- `AugmentBeforeBuiltin`
- `AugmentAfterBuiltin`
- `ReplaceBuiltin`

Hooks tag their `FrontierSubsystemKind` (`VisibilityBuffer`, `AsyncRenderGraph`, `UnifiedTlas`, `MetalFxUpscaling`, `SpatiotemporalDenoiser`, `Dynamic4DGS`, `NeuralRadianceCache`, `CheckerboardTaa`, `HiZPyramid`, `StylizedAndXrModes`, `GlintPolarizedVrs`, `CoupledOitVfx`, `VolumetricBeams`, `WaveOpticsLenses`, `MasterGafferAndDi`, or `Custom`) and report per-stage invocations and CPU encode microseconds in `FrontierFrameTelemetry`.

## Planning and execution

```cpp
#include "Engine/API/FrontierRenderStudio.hpp"
using namespace engine::api;

FrontierRenderStudio render;
(void)render.initialize(configs);
(void)render.enableVisibilityBuffer();
(void)render.enableAsyncRenderGraph();
(void)render.enableMetalFxAndTlas();
(void)render.enableDenoiser();

// Pre-warm offline frame plan once; steady-state stepFrame() caches it with 0 allocs.
auto planRes = render.planFrame();
```

Inside `OrraEngine`, `prewarmFrontierFramePlan()` caches the `EngineFramePlan` on boot and only replans when `ctx.replanFrontierFrame` is set or `invalidateFrontierFramePlan()` is called.

## Perceptual and roofline verification

- Use `AsyncRenderGraphTbdrAndProfiling`'s roofline gate and FLIP / SSIM / CIEDE2000 perceptual metrics alongside GPU counter timing before signing off on shader or render-pass edits.
- Never use temporal blur or smearing to hide noise; fix noise at the source (denoiser variance clamp, ReSTIR reservoirs, specular motion vectors).
- Tests: `FrontierRenderStudioTest`, `EngineFrameRendererTest`, `BindlessResidencyAndVisBufferTest`, `AsyncRenderGraphTbdrAndProfilingTest`, `MetalFxUpscalingOpticalFlowAndUnifiedTlasTest`, `SpatiotemporalDenoiserAndRayReconstructionTest`, `Dynamic4DGSAndNeuralEngineRuntimeTest`.
