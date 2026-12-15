# Portraits in Nell Yard

Use F6 to enter or leave the portrait shot. Orbit normally. The camera keeps the player’s zoom for the return to play. The same preset is available through `-YardPortrait` and `Tools/nell-yard-context.sh --close`. The preset uses a 36 mm horizontal gate, 100 mm lens and f/2.8. The camera follows the seated head and uses the smaller of the two axial eye distances for focus. A wall can still shorten the boom. The dry comparison cameras retain their own lenses and focus so the new shot can be judged separately.

## Light and colour

The six fixed lights remain at the Night set. As they fall away, two shadowed rectangular sources follow Nell from the window and lantern directions. A small third rectangle contributes reflections only. The broad return comes from the paving. The portrait preset increases key, return and edge independently. Exposure, aperture and local contrast vary with the shot and apparent face size. The display view stays constant across the Yard. A low-intensity sky capture supplies an environment reflection. The small lights approximate the room and can spill onto surrounding surfaces. [Rectangular lights](https://dev.epicgames.com/documentation/unreal-engine/rectangular-area-lights-in-unreal-engine) and [depth of field](https://dev.epicgames.com/documentation/en-us/unreal-engine/depth-of-field-in-unreal-engine) describe the rendering controls.

The Yard uses the [OpenColorIO display view](Nell-AgX-reference.md) for the sRGB display. The project disables the earlier blended 16³ display lookup. The native Night camera, scene exposure and weather still affect the image. The two renderers resolve shadows and highlights differently even with identical color conversion.

### Dry window calibration

The standing set uses a 73.5 × 102 cm window and an 81 × 114 cm sky panel from [Night](../nell_window_light.py). The [Yard light setup](../../AliceSlop/Source/AliceSlop/OrraArt.cpp) keeps the window direction and changes its relative output from 60 to 45.5, its reflection multiplier from 1.74 to 1.45 and reach from 425 to 295 cm. The low paving return has a 178 cm reach. The separate Glove fixture retains its original settings. Neither the camera exposure nor the display transform changes in this pass.

For a source isolation run, capture this dry pose and read the resulting emitter frames and log with [check-nell-light.py](../../Tools/check-nell-light.py).

```sh
ORRA_LOG=NellDryOmit ORRA_WIDTH=2016 ORRA_HEIGHT=2576 ORRA_SCALE=100 ORRA_AA=2 \
  ORRA_SHARPEN=0 ORRA_SHADOW_PAGES=16384 ORRA_FREE_GIB=22 \
  ./"Play Nell Yard.command" -YardFilm -YardListening -YardReview -YardLightStudy \
  -NoSound -unattended -RenderOffscreen -ExecCmds="t.MaxFPS 0,r.VSync 0"
/Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13 -B Tools/check-nell-light.py --omit
```

Removing the old window alone reduced the lit cheek by 111.5 display levels and the white pleats by 89.2. Removing the sun changed each by less than one level. These differences are after display conversion and cannot be summed as light energies. Moving the lantern forward produced orange spill under the chin, so the final setup keeps its rear position.

Use `--review` for a short test, no arguments for the first full capture frame and `--movies` for the two finished 60 Hz comparisons. The movie test follows manually measured near-eye and brooch offsets at half-second intervals. It samples corresponding regions on both sides without moving or resampling the images. Regional brightness agreement alone does not measure facial relief, fibre scattering or motion stability.

The 13 December dry Listening comparison used 480 frames at CRF 8. These are mean absolute differences between the two halves, using 16 samples and a 0–255 display scale. Range is the difference between the 95th and 5th percentiles in each sample. Both the window setup and freckle shading changed between deliveries.

| Region | Prior brightness gap | New brightness gap | Prior range gap | New range gap |
| --- | ---: | ---: | ---: | ---: |
| Forehead | 17.70 | 2.71 | 4.70 | 1.38 |
| Lit cheek | 20.41 | 0.61 | 7.99 | 12.68 |
| Far cheek | 11.93 | 1.89 | 12.27 | 2.77 |
| Eyes | 10.95 | 1.71 | 14.47 | 1.68 |
| Chin | 17.26 | 1.00 | 8.68 | 2.96 |
| Hair centre | 18.72 | 9.97 | 9.19 | 2.00 |
| Copper edge | 7.15 | 11.83 | 18.74 | 21.61 |
| White pleats | 29.63 | 12.29 | 1.98 | 8.87 |
| Red panel | 15.79 | 3.86 | 26.17 | 3.59 |
| Blue sleeve | 6.03 | 1.03 | 24.76 | 11.67 |

The bright cheek is close in mean brightness but remains flatter than the reference. The hair has a darker, less continuous copper edge. The white pleats remain brighter than in Cycles. Changing exposure globally would also shift the eyes and the far cheek.

## Native Blender and Unreal shaders

The [shared scalar graph](../nell_shader_math.py) emits Blender Math nodes and Unreal functions. See [eye optics](../nell_eye_optics.py) and [skin optics](../nell_skin_optics.py). The [project shader folder](../../AliceSlop/Shaders/Private) holds the includes. [Custom expressions](https://dev.epicgames.com/documentation/en-us/unreal-engine/custom-material-expressions-in-unreal-engine) call those functions with the actual chart, gaze, strain and weather inputs. Clear-coat and skin-profile material pins still use Unreal’s supported shading models. There is no hand-authored Substrate Slab BSDF here.

The material examples in [the skin library](../Nell-Skin-Optics.blend) connect the profile-equivalent response to Principled. Append the materials or groups into a working file. The original Night scenes preserve their own Cycles coat and diffusion for independent comparisons. Engine-specific fibre shading, screen derivatives, previous positions, profile integration and coverage remain separate. The shared values measure surface parameters, never pixel equivalence between the two renderers.

Night requires native Cycles nodes and Metal. [Blender’s OSL documentation](https://docs.blender.org/manual/en/latest/render/cycles/osl/index.html) limits GPU OSL to OptiX. The preflight checks even muted script nodes in nested groups, alternate materials, lights and worlds. It disables the OSL setting in memory and requires an available Metal GPU.

Run `Tools/check-nell-shaders-mac.sh` to reopen the two libraries, check native Math operations against the generated scalar code, and render two linear emission samples of each of thirteen groups on Metal. A deliberately muted nested script must fail. The seven existing Night scenes passed preflight. The 708 eye and 536 skin cases passed, and all 26 Metal patches matched with a worst normalized error of 2.15 × 10⁻⁷. Reference magnitudes below one use absolute error. Only the patches were rendered in this check.

## Freckles in the final skin

Run Blender in factory startup with `-b --python-exit-code 1 -P Art/nell_dermis.py -- --freckles-only`. This mode verifies that the original 2,020 ellipses still reproduce every value in `NellDetail.R` before writing the companion map. It leaves all Night pigment, pore and complexion charts intact. `--verify-freckles` compares both maps without writing.

The [Rest generator](../nell_dermis.py) retains each center, slant, axis pair, pigment strength and local noise value. A narrower smoothstep shifts the two boundaries from 0.07 and 2.06 to 0.70 and 1.43 in normalized squared radius. Both ramps cross halfway at 1.065. Overlapping marks use the denser sample. The integrated mask increased 1.22%. The new texture uses one linear grayscale channel with area-averaged mips, so fine dots soften with distance.

`NellFreckleCoverage` combines that channel and the original packed map. Resolved cores receive up to 16% more absorption. `NellSkinDiffusion` reduces profile weight inside a freckle, leaving the surrounding scatter, roughness and pore normals alone. These are artistic adjustments. The [measurement script](../../Tools/check-nell-freckles.py) tracks the same cheek and nose locations over the first 30 close-up frames, with lower cheek controls. It rejects a framing mismatch. A change in high frequencies can also come from noise or encoding.

In the isolated shader test both captures kept the old window, the near-eye focus and 150% render scale. The two H.264 samples used 30 frames at 60 Hz and CRF 10. Run the script with `--review --previous AliceSlop/Saved/FreckleBefore.mp4 --current AliceSlop/Saved/FreckleAfter.mp4` while those diagnostic files remain available.

| Screen area | Prior edge slope | Revised edge slope | Prior shimmer | Revised shimmer |
| --- | ---: | ---: | ---: | ---: |
| Left cheek | 2.229 | 2.115 | 0.156 | 0.192 |
| Beside the nose | 2.359 | 2.790 | 0.194 | 0.145 |
| Right cheek | 2.042 | 2.188 | 0.281 | 0.294 |

Slopes are the median across frames of the 90th percentile local gradient in luma codes per pixel. Shimmer measures changes in aligned fine detail. The narrow left patch lost 5% in edge slope. A wider sample including the adjacent cheek gained about 7%. The raw frames agree on the direction of change in all three original windows. These tests support a local improvement, with some loss on the lit cheek. The published close-up also changes lighting, so its difference combines both effects.

## Skin, teeth, eyes and hair

* The [facial action library](FacialPerformance.md) is hand-keyed on the current controls. [Eye layers and fixation](Nell-Gaze.md) describes the original Blender geometry and its projected representation in the game. Practical light positions, power, distance and facing estimate pupil stimulus independently of the grade. Occlusion along a light ray and retinal adaptation are approximate.
* Signed triangle-area change drives a normal perturbation on the moving skin and the current orbital crease. The Rest-coordinate pore profile adds a shallow asymmetric rim inside a smooth resolution cutoff. It is a hand-shaped profile scattered procedurally over the existing authored map. There is no scan dependency. [Dynamic wrinkles](https://microsoft.github.io/DynamicWrinkles/) informed the compression response. This implementation uses a scalar area estimate, which misses pure shear.
* The vascular chart modulates the skin response to a short-lived compression signal. Pressure first lightens the skin and release gives a subtle return of colour. UV2.x carries the signed change through the final posed mesh. The separate exertion signal still drives overall flush. The 0.19 s loading and 1.21 s decay constants are animation choices. [Jimenez and colleagues](https://graphics.unizar.es/papers/A-Practical-Appearance-Model-for-Dynamic-Facial-Color.pdf) describe expression-dependent facial colour. Physiological blood volume is not measured here.
* The complexion profile assigns 24% to the narrower lobe. Total reflectance and width still respond to oil, rain, skin and lip coverage. The red transmission tint and shadow-edge bleed are visual controls. The six enamel shells and both inner eye corners use their own Rest-space response and relief maps under clear coat. The previous uniform mouth subsurface treatment has been replaced.
* The existing 1,166 feathered roots cover the forehead and temples. The brow fringe is also present in pigment. The exporter has no separate cheek vellus layer. The groom keeps the original shaft count. Where the tube is narrower than 0.68 delivery pixels, an area-weighted mask reduces coverage as width expands. Real gaps admit light and the tubes cast shadows. The second reflection uses clear coat, with view-dependent copper scattering in the lit colour. This approximates transmission through pigmented fibres. The shader does not trace multiple internal bounces.
* The head and moving fibres supply previous positions to the engine. Deformed facial rows use a packed delta and moving groom followers carry a separate full-precision displacement. Solid lock copies still use UV3 for the authored optical field. Check them during head turns. The temporal pass gives 4% weight to the new frame. See [temporal accumulation and depth of field](#temporal-accumulation-and-depth-of-field). The hands comparison uses spatial samples. [Unreal velocity guidance](https://dev.epicgames.com/documentation/unreal-engine/temporal-super-resolution-in-unreal-engine) and [minimum curve width](https://help.autodesk.com/cloudhelp/ENU/AR-Core/files/ac-shapes/arnold_user_guide_ac_shapes_ac_curves_html.html) informed the design.

## Temporal accumulation and depth of field

`Play Nell Yard.command` sets these for play and for every recording. `ORRA_HISTORY_WEIGHT` and `ORRA_DOF_DIVISOR` override them for one run. All figures below are from 13 December.

### Hair noise

Tubes under 0.68 delivery pixels are widened and masked on an eight-frame cycle. Soft shadows, reflections and indirect light are also sampled per frame. With anti-aliasing off, the temple hair in the opening Listening pose changes by 11.8 display levels from one frame to the next against a mean of 10.4. The temporal pass has to average several cycles. At a current-frame weight of 0.18 it kept about ten frames and each glint showed as a single-pixel sparkle.

Per-frame noise on the native 448 × 512 face crop, frames 8–47 of 2016 × 2576 Listening review captures, from second differences of 8-bit luma. Rounding alone gives about 0.3.

| Setting | Temple hair | Hairline | Locks | Hairpin | Chain | Sleeve | Cheek |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Weight 0.18 | 1.46 | 1.35 | 0.92 | 1.29 | 1.19 | 0.80 | 0.42 |
| Weight 0.04, the default now | 0.43 | 0.53 | 0.30 | 0.46 | 0.53 | 0.44 | 0.37 |
| 0.18 at 200% scale | 1.06 | 0.88 | 0.63 | 0.82 | 0.65 | 0.59 | 0.34 |
| TSR at engine defaults | 0.96 | 0.82 | 0.61 | 0.76 | 0.67 | 0.53 | 0.25 |
| 0.18 with specular off | 0.46 | 1.33 | 0.37 | 0.51 | 0.77 | 0.25 | 0.40 |
| Anti-aliasing off | 11.84 | 17.85 | 8.44 | 6.42 | 6.22 | 4.27 | 1.88 |

Through the head turn, frames 160–261, `Tools/check-nell-face-shimmer.py` windows give hair flicker of 0.728, 0.758 and 1.271 at 0.18 for crown, hairline and temple, and 0.272, 0.281 and 0.422 at 0.04.

The cost is fine detail in motion. Laplacian energy on the eyes falls 11% at rest and 15% in the turn, and 20% and 30% on the brooch. Adding `r.TemporalAA.HistoryScreenPercentage 200` keeps the turn slightly sharper than 0.18 (eyes +4%, brooch +9%) with flicker of 0.499, 0.530 and 0.715. That variant is measured and is not the default.

After a hard cut the hair starts as a per-pixel stipple. On a course review across the first station cut at frame 480, 1920 × 1080 at 125%, Laplacian energy in the hair region fell from 23.6 on the first frame to within 10% of its plateau in 17 frames at 0.04 and in 12 frames at 0.18. From 15 frames after the cut the 0.04 image is the quieter one. In play near 5.5 fps those are about 3 and 2 seconds.

TSR is measured and is not the default. It scales its flicker period by real frame time times 60, so the stabiliser is off in an offline capture near one second per frame and in play at low frame rates. With `r.TSR.ShadingRejection.Flickering.AdjustToFrameRate 0`, `r.TSR.ThinGeometryDetection 1` and a flicker period of 8 it keeps more detail than 0.04, eyes +27% Laplacian at rest and +40% in the head turn, and thin fibres are about 20% brighter. Hair flicker is 0.427, 0.450 and 0.579 at rest and 0.562, 0.560 and 1.146 in the turn, against 0.251, 0.263 and 0.337 and 0.269, 0.278 and 0.444 at 0.04 on the same build. It settled in 16 frames after the cut.

At delivery scale the Yard hair is already quieter than the dry Blender frames, 0.87 against 2.04 at the temple on the same measure. The Blender figure includes 24 Hz motion.

### Depth of field against a bright background

The Close take showed bright, unblurred holes at the hair edge where the window sat behind the crown. With depth of field off the edge is clean. At the engine's half-resolution gather, `DOFDownsample.ush` gives each 2 × 2 block its nearest blur radius and a plain average of the four colours. One hair pixel beside three window pixels becomes a bright, nearly in-focus pixel. `r.DOF.Gather.ResolutionDivisor=1` removes that step. Ring count 5 and recombine quality 2 follow the engine's Cine preset. The lens, focus and background blur are unchanged. On a review capture of the Close take, frame 238, the holes are gone.

Fibres that are both out of focus and mostly masked still dissolve against a blown-out background. The crown sits about 8 cm behind the focal plane at f/2.8, a blur of roughly 4 pixels in radius.

### Hair in shadow passes and play speed

The widening uses pixel depth and the camera's focal length in pixels. In a shadow pass that depth is the distance from the light. In the wide play view each tube was therefore drawn about 1.2 mm wide, up to seventeen times its width, and masked per frame in the shadow map of every shadow-casting light. Twelve reach the head near the stage. `NellShadowDepth` in `NellMotion.ush` now makes shadow passes draw the tube at its own width with full coverage. `FOrraStrandProxy` also submits a shadow-only batch on the engine default material, so shadow depth reads positions alone.

| Live play check, 1440 × 900 | Idle | Moving | Close |
| --- | ---: | ---: | ---: |
| 12:23, before the coverage mask | 6.25 fps | 6.05 fps | 5.57 fps |
| 20:22, mask and widening in shadows | 1.40 fps | 2.15 fps | 3.15 fps |
| 21:04, shader change only | 3.56 fps | 4.21 fps | 3.41 fps |
| 21:10, dynamic shadows off | 5.73 fps | 6.01 fps | 5.37 fps |
| 21:23, shader and shadow batch | 5.60 fps | 5.51 fps | 5.12 fps |

The temporal weight and depth-of-field settings cost nothing in play. The 20:22 figures are the same with either set. A 48-frame Listening capture fell from 1.16 to 0.75 s per frame. Regional brightness is identical to two decimals before and after the shadow batch. Against the masked shadows, hair lengths rose about one display level toward the dry Blender frames, temple from −5.9 to −5.1 and locks from −8.0 to −6.7, and the forehead rose 0.85.

Play is now limited by the game tick of 162–193 ms. A CPU sample of the tick gave hair posing about 16%, hair guide simulation 5–7%, `FOrraMembrane::Pose` about 11%, local strain 5%, knuckles 4–5% and the skirt 3–4%.

## Reproduction

Build with `Tools/build-mac.sh` and create the display asset with `Tools/nell-ocio-mac.sh` after generating the [config](Nell-AgX-reference.md). Use `ORRA_NELL_ONLY=1 Tools/materials-mac.sh` followed by `Tools/check-nell-materials.sh --graphs-only`. Use one Unreal job at a time. The original wet films remain untouched.

Render each original Blender scene with `-b -P Art/nell_dry_reference.py -- all` in order, Listening, Glove, then Turn. Rain and coal smoke are zero. Surface oil stays at 0.60. The source cameras use their own 24 Hz clock. Run `Tools/nell-yard-context.sh` once per option, `--listening`, `--hands`, `--strands`. Each pair holds the corresponding Blender exposure at each 60 Hz presentation time and uses a distinct live Yard frame on the right. The comparison reads the original RGB sequences. No future frames participate in groom cleanup. The original Blender within-frame Cycles denoising and live Unreal temporal history remain enabled where applicable.

Use `python3 -B Tools/check-nell-plates.py` on the published files. Check the F6 shot separately with `python3 -B Tools/check-yard-performance.py --close`. Check per-eye diameter and signed skin data using `Tools/check-nell-pupil-perfusion.py` on the capture log. Those checks establish transport, cadence and focus. Inspect the actual frames to judge specular aliasing, softness, facial expression and shadow residuals.
