# Street rendering in the Orra engine

Lighting observations from 16 December 2026. The paths below use the Engine and Game layout in the working checkout. The engine migration, the optical experiments and a playable release are distinct. A local build ID here identifies all of its inputs, including work outside the Git commit.

## What the shared code does

* `Engine/Render/Rays/SceneRay.metal` handles scene intersection for the Metal intersector and the software hierarchy. The game supplies its resident geometry and resolves the hit into the current district, material and emitter. The clustered shadow path uses the same intersection rules. The scoped change removed the duplicate game traversal. The six-file working change has patch digest `02e4ff3c6747f1ac411bb7683a0a5cd89e216feba5f089ce730c272db478bf9e`. The migration was still in progress at verification.
* The moved-layout shader build, `RayTraceTest` and `RenderTier2Test` passed on an Apple M5 Max. Bell Street had 538,652 triangles across 16 parcels. The disabled and software controls and hardware compute and render paths ran. Each signed bed control covered 144 wet and 32 dry samples. The older rule missed 64. Each moving gate run had 2,861 hits and 1,039 clear rays through ten poses. Linked lamp queries also ran at scene origin, with a 2,500 cm rebase and on return. These checks exercise the geometry and query path. They cannot establish how bright a particular reflected window looks.
* The shared hierarchical depth reduction now keeps the edge of an odd-sized image. The address and maximum-depth test covered 82,054 positions. Truncating the scale selected 16,881 wrong addresses. Compute and render shaders need the same mapping when choosing a depth mip.
* On the measured Mac, counters were already in nanoseconds. The CPU timebase converted Mach ticks by 125/3. Applying that scale to both made stage spans exceed their enclosing submissions. Keep the original counter samples, their conversion and the enclosing command interval. For multiple submissions sum the active GPU durations once. CPU time waiting for those submissions overlaps that work.

## Bell Street end to end in the private survey build

The installation included the measured paving, 23 Maya chart families and the moving fitted actor. The four builds used the same `--site 0 --zoom 1 --yaw .635 --climate 2264 --width 1920 --frames 4 --capture-from 2 --rays software` with a new native `--capture` destination each time. Frames 0–3 contributed to timing. Only frames 2 and 3 were exported. The command times below exclude startup and CPU work. They do not measure live presentation.

| Build | Trial | Total active GPU time in four frames |
| --- | --- | ---: |
| `1e4b3d81031c8a` | Original two full street draws | 14,153.76 ms |
| `8ba394ab024c10` | Reduced the work in the survey draw | 10,666.09 ms |
| `6b4c40d6eabc7f` | Collected requests in the real draw and retried only on a missing page | 7,636.03 ms |
| `74586fde5e46ea` | Also combined identical request destinations across SIMD lanes | 7,394.22 ms |

Both PNGs and 22 saved intermediate files matched byte for byte. The last two builds each admitted the first submission on every frame. The requested stock mask was `b86f583f`, the refracted mask `b00f503f` and the deposit mask `b00c5000`. No invalid or missing page was reported. A pressure case must still exercise a real miss. The measured water included 4.455881270 m³ mobile across the entire scene. That quantity says nothing about the depth at the camera.

Frame 3 of the last build had 95,000 active reflection samples. Screen tracing supplied 19,921. Of the remaining 75,079 queries, 63,606 hit the scene and 11,473 returned the environment. Hit classifications included 3,606 moving mesh samples and 3,922 panes. No work overflowed. The trace and filter took 2.546 ms. Refitting, depth, pyramid and composite together took 0.325 ms. The opaque street fragment interval alone took 1,802.444 ms. That interval includes the primary materials, light and transmission work. It needs a separate investigation.

The two exported views show small warm marks below the lamp at left. The stone crowns and joints remain difficult to distinguish from pooled water on the right. Four rendered frames do not show a complete approach, recession or change of storm strength. The city still needs both a visible improvement and much lower cost. Avoid deriving a street lighting adjustment from this timing run.

## Settings and ownership

Use `ConfigRegistry` for project and session values. An experiment can set `ORRA_CONFIG_OVERRIDES` to a directory containing a sparse `Engine/Config/Render/Visuals/hybrid_reflections_config.json`. For example, `{"rt_min_dist_cm":0.018}` changes the lower bound only. The corresponding runtime overrides belong under `Game/Config/Runtime/runtime_config.json`. Both paths are relative to the override root. A later directory in a colon-separated list can replace an earlier value. Keep the order and contents of every selected layer with the capture.

The engine's default ray interval is 1 to 4,500 cm. The earlier application literal used 0.018 to 3,150 cm. A camera receiver range, a reflected ray interval, a transmission path bounded by a real wall or stone, and the offsets in a shadow projection answer different questions. Changing one must not silently change the others. A double-counted origin offset or a solver ignoring its registered value requires a code correction. Tune an available setting through data first.

The dedicated engine reflection experiment gets the optically weighted incident field from the material and preserves its direct light and transmitted bed. It refits the submitted moving surface, builds depth from the current camera and resolves misses against the real district. Requests and timing are recorded separately from the final image. The texture residency experiment measures the cost of duplicate work. The shared stream engine and its verified inventory own texture delivery.

## Camera and highlight checks, 16 December 2026

The glint shader used to coerce an accepted perceptual width of 0.02 to 0.05. The first normal-incidence sample failed on the original shader. The changed shared WaveOptics code and its CPU reference agreed at all 16 normal and grazing samples. The distribution peaks for widths 0.020, 0.032 and 0.050 were 1,989,440, 303,564 and 50,929.6. These are densities per steradian. A bright lamp has angular extent, so the peak alone cannot predict the returned light from the lamp. The check covers the engine working sources during layout migration. Other material paths and final lamp rendering require independent checks.

The Bell control uses build `48e428250ae23f3d` on Apple M5 Max with `--site 0 --zoom 1 --yaw .635 --climate 2264 --width 1280 --rays software --frames 16 --capture-from 14`. It uses the original camera in this pair. The verifier accepted both recorded pictures and 101 assets. Export GPU median and p95 were 39.893 and 60.522 ms. Individual median encoder spans included 19.961 ms for opaque fragments and 2.746 ms for tracing and filtering reflections. Some spans overlap. At frame 15 the right-hand region included 185,220 supported samples. The mean scene return was 0.6961 against a field estimate of 1.3992 before the reflection weight. Both pictures show a lit fixture and little visual difference between stone and water. The domain had only 0.005339 m³ of mobile paving water on this control. Compare the forecast separately.

A private camera build uses a CameraDirector layer for the solved mark, a physical gate with finite reversed depth, and a registered cinema prescription for the receiver. On 2,688 hard cuts the largest focal scale error at 3840 px was 0.001953 px. Maximum aim error was 0.159 px. A changed gate range of 3.75 to 300,000 cm, reversed limits, breathing and five preset families were exercised. At the same nominal exposure, 90°, 180° and 360° shutters gave respective sensor gains of 0.25, 0.5 and 1.0. In a separate 28,080-step obstruction test the uncorrected sideways slide missed the requested clearance by up to 5.27868 cm. Reprojecting along the slid ray reduced that to 0.000092 cm. All 270 unobstructed controls retained the requested position. These are solver and packet tests. A live camera result requires observing the mounted camera through the final gameplay composite.
