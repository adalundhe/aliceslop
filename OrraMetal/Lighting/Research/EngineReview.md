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

## Lens and surface verification, 17 December 2026

The Bell Street control used private migrated build `f1154b1ac29410f1` and `--site 0 --zoom 1 --yaw .635 --climate 2264 --width 1280 --rays software --frames 16 --capture-from 14`. The mounted camera reported a Cooke Speed Panchro prescription, a 36 mm gate, f/8 and clip planes at 2 and 100000 cm. The hybrid resolver checked 1,155,601 depth entries on each saved image with zero discrepancies and zero writes into the dry control. In frame 15, 14,623 of 75,236 eligible samples resolved in screen space. Of 60,613 rays, 51,423 hit the scene and 9,190 reached the environment. The 3,998 pane hits and 2,463 moving hits are subsets. The native export took 111.553 ms median and 124.684 ms p95 on the M5 Max. Live timing remains separate.

I inspected both full pictures. Frame 14 had small amber glints at (354,462) which disappeared on frame 15. The pavement still read mostly matte. The narrow line in front of the hem was present in both primary colour and depth. At (559,548) on frame 14 the depth was 422.20 cm, with 589.93 and 591.78 cm five pixels to either side. Reflection left this pixel unchanged. Against build `52af12b5e958`, frame 14 matched byte for byte and frame 15 differed by one code in one channel of a single lamp pixel. This pair establishes a control for the lighting changes.

The old glass integration used 1/120 s even with a different physical shutter. Seven of nine independently timed exposures failed. Taking the active camera interval into the presentation readers eliminated all seven mismatches. On a 48 Hz camera body with a 360° shutter the measured support fraction changed from .50001 to .19998 against .2 expected. The final exposure check covered 12,336 age, lag, camera, origin and trajectory endings with maximum position error 0.00005281 cm. The two rain controls admitted 17–24 and 26–32 primary impacts per complete exposed minute, with none under shelter. This describes the private shutter change. It leaves the simulation tick and water volume unchanged.

Isolated CinemaFrontier tests compared thirteen 3840×2160 composites. The prepared programs matched the same dynamic program byte for byte, including electronic scan, leaf shutter, ISO, local contrast, prescription and overlay changes. A sensor noise check on 786,432 channel readings reduced the worst relative RMS error against electron count from .932157 to .002050. The maximum print curve error over 4,608 readings was .002007. The full camera test **failed** its 0.500 ms median budget with 0.513 ms measured, including 0.368 ms for the composite.

The earlier WaveOptics correction did not cover all lighting paths. On the same GPU the original StageCraft and ReSTIR GI checks rejected the narrow specular peaks. The revised StageCraft, cinematic shaping and ReSTIR evaluators returned peaks 19876.2, 3036.33 and 509.14 for 0.020, 0.032 and 0.050 at normal incidence with the probe's dielectric and cosine factors. A separate bright angular boundary in the radiance cascade reduced maximum absolute error from .495614 to .00000121 across 990 queries. These are isolated engine tests. The Bell Street control predates these revisions.

## Veiling glare and flicker, 17 December 2026

The old camera sampled the scene at fixed offsets. A bright shop lamp therefore lit a second moving disc on the road, 0.14 of the gate width to the right and 0.14 of its height below the lamp. Veiling glare should spread that light across neighboring pixels while the coating ghosts follow their own optical path.

The revised Frontier lens gathers excess radiance into a coarse field. Two normalized, separable passes spread it around the source. The profile sets the standard deviation as a fraction of the short side of the gate. The initial 0.068 is an art setting. It has no measured calibration for this particular Cooke lens. A session can change `ghosts_and_glare.veiling_glare_sigma_fraction` in `Engine/Config/Camera/CinemaFrontier/multi_element_lens_optics_config.json` under its override root. The threshold, strength and ghost settings remain independent.

I compared the native `bc3c67be` and `54d3b732` street replays at 1280 × 720. Both used software rays, four samples and 360 identical input records. A separate replay switched off only the veil. I followed the lamp centroid on all 180 pictures, measured the predicted displaced image in a 33 × 33 square and compared each raw replay against that control. The peak difference fell from 17.40 to 1.00 luma codes. On picture 125, the maximum red change over the registered road area fell from 25 to 1. The road still moves in the image. The 95th percentile of the residual after tracking fell from 1.861 to 1.166. Over the bridge it barely moved, from 2.755 to 2.749.

The three-second live pass recorded 52 submissions and 50 presentations on the M5 Max. The 49 presentation intervals had a median of 54.167 ms and a 95th percentile of 70.833 ms. The exported 180 frames describe replay coverage only. I reviewed the replay in order at reduced scale and looked more closely at pictures 86–97. This take leaves distance shimmer, hand movement and rain visibility as separate questions.

The two added lens kernels need six resident lens programs in total. The old four-program resize assertion caught the change. The pilot still requires every lens program to be reused after resize with zero fallback requests. The sensor retains five programs. The lens received a separate controlled integration build. The 14 shared lighting and test paths from the stage lighting and radiance work landed in the working tree without disturbing the staged migration.

## Shutter interval and reflection width, 17 December 2026

### Two exposures of Bell Street

The private camera build `cffa9ed65d31` recorded 286 consecutive pictures at 1280 × 720, 60 Hz. Both runs used `--walk --contact-trace --climate 104 --site 0 --yaw -1.50 --width 1280 --rays software`. The scene camera used the Frontier Cooke Speed Panchro prescription with its effective 36 mm setting, f/8 and an 18-pair lens. The second run set the sensor shutter angle to 90° through the session registry. The first used 180°. Sensor gain changed from 0.48 to 0.24. No exposure correction was applied. The captures in `Previews/Reviews/Lighting/Bell-Shutter-437` are unedited and have separate video digests.

| Shutter | File | SHA-256 | Median / p95 GPU export ms |
| --- | --- | --- | --- |
| 180° | Bell417-180.mp4 | `989f60b2fab162da04a6b593ab0eae0908ba6ea16d249e8b29c2862850a351fb` | 21.670 / 26.508 |
| 90° | Bell417-90.mp4 | `d6eb03aeb6505364e4cc17833e80cb578c4ca1f78957dc7d4186539b6aa16ae9` | 21.203 / 24.576 |

Both runs report 18,179 particle births, 16,223 solid contacts and the same outlet and scene summaries. The cover diverts 216 of 219 incoming drops. Three reach the glass. Two exit, none merge and the last film stamp is `3f75a18afb418a5c`. The mass ledger in mm³ reports 2.13698 incoming, 0.89506 held, 1.24137 drained and 0.00055 evaporated. Neither film establishes a minute-long rate or live presentation.

I reviewed both complete exports in order at reduced size and inspected consecutive close views. At the upper windows a glint appears around frames 74–79 and then sits at the tip of a dark bead. At the lower right a broad mark appears around frame 87. It leans down to the right before narrowing at the top. A long thread remains at the end. The early appearance against the dark façade is ambiguous, the third impact is hard to locate and I cannot distinguish an independent secondary splash. The 90° run darkens the background. Changing shutter duration alone does little for that silhouette. These recordings predate the finite-source shader correction.

### Independent optical checks

In the private finite-source test the original Metal emitter fails at perceptual roughness 0.02. A source with angular sine 0.00001 produces 6.57665 against the analytic result 19891.262. After the correction the largest relative discrepancy over 28 combinations of angular size and surface roughness is 7.21 × 10⁻⁶. Large emitters still spread the reflected energy. The paired shader and integration checks must retain source power, occlusion and exposure.

A separate private engine test reads the traced film width from the actual RG16Float output. At full coverage, settings 0.020, 0.032 and 0.050 give 0.0200043, 0.0320129 and 0.0499878. The dry material remains 0.375. The direct-light and material probes agree within 0.032% over 180 inputs per Metal math mode. These checks do not establish visibility on the street. The active shared camera capture `21d4a82ab6f0` and replay agree across all 180 recorded pictures. The live attempt returned no nonzero presentation timestamps in 94 callbacks, so there is no live frame rate for that run.

## Film roughness and camera keys, 17 December 2026

### Where the width changed

I traced the same width through material evaluation, the direct emitter and the half-precision reflection trace. The old paving path raised the minimum to 0.075 in two places. On the tested stationary water sample the new Metal path retains 0.020, 0.032 and 0.050 on both paving models. In that material fixture, a 0.5 m/s flow widens the responses to 0.114, 0.117 and 0.123. The control stone stays at 0.730. That check covers the paving shaders in the private game build.

The shared engine changes are recorded in `Saved/OrraMetal/Lighting/Iteration150/Shine456-Mounted.json`. All 28 SHA-256 postimages matched. The reflection trace returns 0.0200043, 0.0320129 and 0.0499878 from the half-precision target. The 0.375 dry control stays fixed. The full engine client and all 19 sections of the memory audit passed on the tested inputs. These checks cover computation, with a separate test for the amount that reaches the screen.

In the matched Bell shots `Bell449A` and `Bell449B`, changing the finite lamp integral alone altered just 19 pixels at frame 14 and 10 at frame 15 out of 921,600 per frame. The largest change was one encoded level. This fails as a visible improvement. Both used the same 1280 × 720 view at yaw 0.635, climate 104, software rays and four samples. The domain held about 5.33 L of mobile water. That total cannot establish how much water the camera sees.

### Recording the physical lens

The original Frontier test recorded one key for six frames with changes in focus, aperture, roll, flags and sensor width. The corrected recorder keeps all six. Its tests also reject timestamps before the origin and out of order. The two engine and test paths are listed in `Take455-Mounted.json` beside the lighting receipt. The private game adapter retains the director's pose, lens and camera owner on the command clock. Across 360 constructed views the largest projection discrepancy was 0.00148 px. A mirrored view and a changed owner generation were both rejected. A sparse 30 Hz profile retained the cut. Live delivery and full game replay require separate evidence.

## Camera reproduction and scene reflections, 17 December 2026

### Camera and shutter

In private build `a4dbded34d7c`, [Opening472](../../../Previews/Reviews/Lighting/Frontier-472/Opening472.mp4) and the [replay](../../../Previews/Reviews/Lighting/Frontier-472/Return472.mp4) use the game camera, physical lens and Frontier take on the same 360 input commands. The configuration requested 30 keys per second, two simulation inputs per rendered frame and 60 frames per second. The lens was open for 1/120 s. The reported 11-surface CookeSpeedPanchro prescription had 18 reflection pairs, a 35.9817 mm setting and an f/8 aperture. The input tape starts with digest `3716692215ff`. The engine camera track independently starts with `0bf3f874e411`.

The camera checked all 180 submitted views against the 90 sparse keys and original commands. The maximum projection error was 0.000245 pixels. All 180 decoded frame pairs and all 144,000 stereo sample frames matched. At reduced size the hand crosses the figure’s outline and returns. This is a 960 × 540 single-sample scripted recording on the software backend. It offers no evidence of storm optics or display cadence. The locked desktop supplied no valid presentation times in the last live check.

### Following a measured reflection into the scene

The old half-precision surface encoding coupled roughness to coverage. The revised engine packs the transfer and width at scales that preserve both when the rasterizer resolves partially covered pixels. In the original fast-math control 2,180 of 10,240 samples failed across 1×, 2× and 4× MSAA. On the replacement, the largest narrow-width error at 4× MSAA was 0.000293. The controlled 0.02, 0.032 and 0.05 inputs survived as 0.01999, 0.03198 and 0.04996 on Bell Street. Only 11 of 921,600 displayed pixels differed by at least five code values between the 0.02 and 0.05 cases. This was an inadequate visual result.

The material had provided the wet interface normal, an angular width and a fallback sky field. The reflection shader treated those inputs as evidence that the scene itself had already been integrated over the specular lobe. It sampled one direction as if every measured surface were a mirror. On a 256 × 144 control, all 9,216 recorded rays through the measured patch at 0.02 matched those at zero. A private correction uses the engine GGX sampler for the actual scene trace. At full trace resolution, the median Euclidean differences from the mirror direction were 0, 0.000778, 0.001995 and 0.004858 for roughness 0, 0.02, 0.032 and 0.05. At half dimensions the medians over 2,304 rays were 0, 0.000784, 0.002001 and 0.004867. These are unit-vector differences, not measurements of the final contrast.

### What suppresses the lamp

[Standard](../../../Previews/Reviews/Lighting/Bell-Filter-488/Standard-0015.png), [history only](../../../Previews/Reviews/Lighting/Bell-Filter-488/HistoryOnly-0015.png), [spatial only](../../../Previews/Reviews/Lighting/Bell-Filter-488/SpatialOnly-0015.png), [neither](../../../Previews/Reviews/Lighting/Bell-Filter-488/Neither-0015.png) and [full trace grid](../../../Previews/Reviews/Lighting/Bell-Filter-488/FullResolution-0015.png) are controls on the earlier private build `bd4da5dc888f`. Each used Bell Street, site 0, zoom 1, yaw .635, climate 104, 1280 × 720 and four MSAA samples. The forecast accumulated 6.036212336 m³ of mobile water across the domain. These images still use the earlier analytical road. The two pictures retained per run are frames 14 and 15 of 16. Raw primary, colour before composition, reflection source, depth and measured surface match exactly between variants at both frames. No water struck the lens during these takes.

| Change from standard | Pixels differing by at least five codes at frame 14 | At frame 15 | Median whole GPU submission, ms |
| --- | ---: | ---: | ---: |
| Standard | 0 | 0 | 26.434 |
| Full trace grid | 707 | 764 | 28.402 |
| Disable spatial filter | 171 | 144 | 26.806 |
| Disable history | 3,417 | 3,664 | 27.833 |
| Disable both | 5,339 | 5,625 | 26.837 |

The broken amber highlights to the left of the skirt coalesce into a soft patch under history. Isolated bright pixels are also more obvious when it is disabled. The native controls used the ordinary configuration registry. The private filter change keeps a stationary incident sample within the history clamp and uses projected angular support for spatial filtering. On the Metal point-source test the old filter returned 1.173828 after eight samples of radiance 4. The corrected output stayed at 4 and cleared to 0 on a cut. A rough, distant surface still spread the point. Native motion and cost need independent confirmation on the fitted street.

### Clothing response

The previous fabric response returned 1.337624 in a numerical hemisphere test and changed by up to 34.02% when interchanging incident and viewing directions. Removing the roughness floor alone was insufficient. The corrected Charlie response uses a reproducible directional energy integral with symmetric normalization. The maximum in 108 Metal controls was 0.999259, with a maximum reciprocal discrepancy of 0.00221%. Fibre and sheen controls retained a distinct response across narrow material widths. See `Energy482-Mounted.json` and `Reflect475-Mounted.json` in `Saved/OrraMetal/Lighting/Iteration150` for exact working-tree receipts. Actor appearance in gameplay needs a separate check against the current character assembly.

## Lens arrivals and measured street reflections, 17 December 2026

### Bell Street recordings

The private optical builds retained the play camera, weather, exposure and incoming liquid. All three short passes ran at 1280 × 720, four samples, 60 recorded pictures per second, software rays, climate 104 and yaw −1.50. The game reported 36 mm, f/8, 1/120 s, 11 prescription surfaces and 18 selected ghost pairs. Each file contains 286 pictures. The elapsed time is too short to estimate the hourly intensity or the average number of hits per minute.

| Profile | Change to the registry | Primary hits | Water admitted (mm³) |
|---|---|---:|---:|
| [As authored](../../../Previews/Reviews/Lighting/Bell-Frontier-504/Ordinary.mp4) | None | 3 | 2.13698 |
| [Staggered group](../../../Previews/Reviews/Lighting/Bell-Grouped-510/Staggered.mp4) | Single and pair probabilities zero, both follow fractions 0.22 | 3 | 2.67051 |
| [Separate hits](../../../Previews/Reviews/Lighting/Bell-Split-510/Spaced.mp4) | Single probability one, pair probability zero | 3 | 1.66552 |

A group changes the intervals during which an incoming drop can reach the glass. It cannot deliver water on its own. The independent 120 s tests of the default profile counted 0, 2, 5.5, 10.5, 16.5 and 21.5 hits/min at 4 m/s and 0, 2, 7, 14, 23 and 29.5 at 9 m/s for rain fractions 0, 0.06, 0.25, 0.50, 0.80 and 1.00. The covered control stayed dry throughout. These are deterministic simulations. They do not prescribe a quota in drizzle or shelter.

The longer [initial take](../../../Previews/Reviews/Lighting/Bell-Long-511/Spaced.mp4) and [revised take](../../../Previews/Reviews/Lighting/Bell-Spread-519/Spaced.mp4) follow the same walk through all 424 frames. The latter starts with a volume-matched footprint and lets the rim advance before recoil. The four inputs at ticks 96, 383, 521 and 746 deliver 2.42836 mm³ in total. The revised run retains 1.61329, evaporates 0.00073 and sheds 0.81434 mm³. One pair rejoins. The first two impacts are hard to pick out over the pavement. During the third impact the coat makes the [opening lobes and slender branches](../../../Previews/Reviews/Lighting/Bell-Spread-519/Impact.png) legible. Two trails are nearly parallel. The fourth stretches down through the lower edge. Increasing all sizes would also exaggerate that large foreground shape.

### What costs time on the fitted road

Four private controls used Bell at site 0, yaw 0.635, climate 104, 1280 × 720, four samples, and a 16-frame fixed-camera capture. The last two frames include the target readback. Times below are GPU medians in milliseconds across 16 submissions on the M5 Max. Named intervals can overlap. These figures do not measure display cadence.

| Build and backend | Opaque fragment | Reflection trace and filter | Whole submission |
|---|---:|---:|---:|
| 496 software | 239.53 | 6.83 | 252.17 |
| 507 software, diagnostic omission | 119.61 | 6.59 | 132.39 |
| 496 hardware | 1404.18 | 6.21 | 1424.60 |
| 507 hardware, diagnostic omission | 965.75 | 5.59 | 976.25 |

The negative control excludes the refracted bed intersection and the second material lookup. It loses part of the optical result and cannot ship. Significant cost remains in the opaque pass even with this loss. Changing the hybrid filter alone cannot recover this budget.

The exotic material shader lost distinct narrow widths in its slope and denominator limits. The normal-incidence GGX specular kernel returned 198.94 at each of 0.020, 0.032 and 0.050. After correcting the width treatment, its values were 497359, 75891 and 12732 on CPU and Metal. These are kernel values in inverse steradians. The actual image integrates a solid angle and also depends on the incident light, visibility and view direction. Under the same Bell camera, correcting the off-screen sampling footprint changed only seven pixels by five code values in the final 1280 × 720 image at frame 15. The difference is difficult to see.

The adoption receipts for the shared engine files are `Filter489-Mounted.json`, `Finish500-Mounted.json` and `Steps515-Mounted.json` under `Saved/OrraMetal/Lighting/Iteration150`. The recorded camera and road variants above are isolated builds. They do not establish final integration, live presentation, or visibility on a different street.
