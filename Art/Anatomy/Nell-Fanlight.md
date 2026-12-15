# Fanlight • the west arcade

Launch [Play Nell Fanlight.command](../../Play%20Nell%20Fanlight.command) from the project root. This is the live Yard. The camera starts in the arcade. Orbit with the normal controls, use the wheel to move from a detail to the wider court, and press F6 for a portrait or to return to the previous distance. The Night comparison cameras still have their own calibration.

| View | Horizontal full-frame equivalent | Stop |
| --- | ---: | ---: |
| Traversal | 36 mm | 8 |
| Close traversal | 50 mm | 5.6 |
| Conversation | 75 mm | 4 |
| Portrait | 96 mm | 3.2 |
| Detail | 120 mm | 4.1 |

The boom and focal length change continuously. At close range the focus plane passes through the nearer eye. At distance the lens follows the torso. A wall can still shorten the boom. The film uses the same wheel range and camera solver, feeding the orbit, zoom, and ordinary walking input over eight seconds at a fixed 60 Hz. Render time and interactive frame rate are distinct measurements.

## Light and weather

The world fixtures in [OrraFanlight.h](../../AliceSlop/Source/AliceSlop/OrraFanlight.h) replace the traveling cards in this configuration. One bank lights the covered side and a cooler return comes from the open court. The sheltered side is deliberately left darker. [The Blender plane](../Nell-Fanlight.blend) provides the cast glass and lead pattern in reflections. UE rectangle source images primarily shape specular response. The [actual window reveals and ironwork](../../AliceSlop/Source/AliceSlop/OrraYardGallery.inl) provide silhouettes. See [Epic's rectangular light notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/rectangular-area-lights-in-unreal-engine).

Pass options to the launcher independently. The default has neither rain nor damp clothing. The apron remains available for wet footwear and U is still an explicit soak control.

| Option | Range | Effect |
| --- | --- | --- |
| -YardWind | 0–1 | Air field sampled by skirt, hair, banners, motes and rain |
| -YardRain | 0–1 | Falling rain and exposure of skin and textiles outdoors |
| -YardDamp | 0–1 | Contact moisture at the paving, boots and hem |
| -YardMist | 0–0.045 | Fog density, default 0.011 |

```sh
./"Play Nell Fanlight.command" -YardMist=0 -YardWind=0.45
```

## Reproduce

Run commands serially from the root. The first command rebuilds the glass, boot contact and indirect light assets. Skip it if the definitions haven't changed.

```sh
Tools/nell-fanlight-assets-mac.sh
python3 Tools/serial-unreal.py bash Tools/check-nell-shaders-mac.sh
bash Tools/check-nell-materials.sh --graphs-only
Tools/nell-fanlight.sh audit
python3 -B Tools/check-fanlight-views.py AliceSlop/Saved/NellLightStudy/OrraYardClose
Tools/nell-fanlight.sh test
Tools/nell-fanlight.sh film
```

Audit holds one wide frame and captures beauty, Lumen Scene, Surface Cache coverage, Reflection View and indirect light before restoring beauty. [Epic's Lumen guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) explains what to look for. The render script keeps those frames outside the film directory. The source maps, eye model, contact shading and costume all run in play. No vellus geometry is added. See [tear film](Nell-Gaze.md), [garment motion](YardCloth.md) and [the AgX transform](Nell-AgX-reference.md).

## What to watch in the shot

* **0–3.6 s** · Look at the reflections above the pupil, the lid margin and the freckles on the lit cheek as the camera crosses the centre line. The glass source comes from the native Cycles nodes in [nell_fanlight.py](../nell_fanlight.py). The complexion, iris, wet margin and sebum use the existing [Night bakes](../nell_window_maps.py). Window visibility uses three rays through the Yard collision scene, a directional brow mask and an adaptation filter. This is an estimate of visible light. Fine mullions and the brow itself do not have individual visibility rays. The cornea still uses optical depth in the eye surface. There is no second refracting eyeball mesh.
* **3.6–5.4 s** · Watch the shoulder folds, the raised front panel and their contact with the belt. Changes in surface normal follow the stretch of the existing material edges. The embroidery and trim are the original Blender work. The hair keeps Night's strand dynamics and projected-width coverage. The lighting direction reaching its copper response changes as Nell moves. There is no new full multiple-scattering solver.
* **4.42–6.92 s** · Forward input is held from frame 265 through 414. Check the transfer from heel to toe, the transition away from the light and the settling after frame 415. Each boot samples its deformed outsole against the supporting deck. Additional contact shade fades to zero over 7 cm. The regular shadow continues through flight. Dust, wet prints and drops use the same contact test. Wet marks last up to 2.26 simulation seconds. The dry take has no water.

## Surface response

The symmetric stretch metric in [OrraLocalStrain.h](../../AliceSlop/Source/AliceSlop/OrraLocalStrain.h) catches shear even at constant area. Its scalar output modulates the existing relief. The field does not reorient each individual wrinkle. The [facial strain study](https://pubmed.ncbi.nlm.nih.gov/32207543/) informs the regional weighting. Temperature and exertion drive four moisture regions, with different buildup and evaporation. [Regional sweat measurements](https://pubmed.ncbi.nlm.nih.gov/23849497/) and [measurements in trained women](https://pubmed.ncbi.nlm.nih.gov/22811031/) informed the ordering. The gains, partition and rates are artistic choices. The dry comparison suppresses environmental wetting. It still permits perspiration.

[Zoss and colleagues](https://studios.disneyresearch.com/2020/08/17/data-driven-extraction-and-composition-of-secondary-dynamics-in-facial-performance-capture/) separate inertial response from facial performance. Here a critically damped offset follows body acceleration in head space, before normals and motion vectors are updated. The full cheek response is limited to 0.47 mm with a smaller shared offset across the lip boundary. The bound and decay rate were chosen for restraint. This is an approximation with no new deformation of the eyes or jaw.

## Indirect light in the west arcade

Open the [six pairs of raw Lumen captures](../../Previews/Nell-Fanlight-Lumen.html). Both were taken at 1280 × 720 in the game renderer with the same wide camera. The hardware reflection legend is visible in the original PNG. The west fixtures and scenery also changed between captures, so the beauty pair alone cannot isolate the effect of indirect lighting.

[The cache geometry](../../AliceSlop/Source/AliceSlop/OrraFanlightCache.inl) uses the transforms from the procedural masonry and glazing for a second representation seen by rays. It contains 399 box meshes including 188 glazing pieces, with 98 diffuse or emitting finishes. These are hidden in the main view. They have no collision or direct shadow. The normal view still draws the original surfaces and their details.

| View | First capture | Updated capture |
| --- | ---: | ---: |
| Rendered | 174 | 174 |
| Lumen Scene | 0 | 140 |
| Surface Cache | 0 | 147 |
| Reflection View | 0 | 140 |
| Indirect light | 0 | 78 |

Numbers are the 1st–99th percentile spread in 8-bit grayscale after excluding the debug legend and reducing to 144 × 80. This detects a uniform frame. It measures neither light intensity nor a percentage of the scene covered. The original three black views and the flat yellow cache view fail [the check](../../Tools/check-fanlight-views.py). The updated views show the glass, wall returns and paving. Nell is still yellow in Surface Cache. Small pink patches and the yellow overhead detail remain. This does not establish indirect coverage of the moving cast, thin ironwork or fine ornament. The renderer reported a non-Nanite marking queue overflow during shadow warmup, with potential performance cost.

## Capture evidence

[Movie](../../Previews/Nell-Fanlight.mp4) · [Opening portrait](../../Previews/Nell-Fanlight.png) · [Detail at frame 97](../../Previews/Reviews/Fanlight/Detail.png) · [Hair measurements](../../Previews/Reviews/Fanlight/Hair.txt)

The movie contains 480 different decoded frames at 1920 × 1080 and 60 fps, with eight seconds of game audio. It was encoded directly from the renderer's PNGs with H.264 CRF 9. The camera uses a 150% internal screen percentage. The export uses no offline denoising, extra sharpening, motion blur or inserted frames. Rendering the sequence took minutes.

* **Assets** · The transfer preflight verified 24 exports. The Metal patch test measured a maximum relative or unit-scale error of 2.15 × 10⁻⁷ across 26 patches. All 16 saved graphs passed their checks. Ten samples of the shot returned 530 visible material assignments in total. No facial fuzz was added.
* **Eyes** · The model measured the nearer eye as the focal plane to within 0.001 cm for the first 215 frames. This checks the camera setting. Both eye sections received the driven radius, which varied from 0.885 to 1.169 times neutral. The two eyes released on frames 206/207 and 453/454. There were 78 material readbacks with tear freshness above 5%.
* **Movement** · Travel measured 285.6 cm. The feet reached 4.69 and 4.48 cm clearance during different swing phases. The cheek driver peaked at 0.049 mm and returned to zero by frame 479. This walk did not generate scuffs, perspiration or wet footprints. Those require stronger contact, sustained effort or water. Airborne boots and wet weather need separate in-engine inspection.
* **Residual noise** · The hairline remains visible through the slow orbit. There is still stippling at the outer fringe against brighter masonry at about 5.17 s. The measured peak at frame 310 was 4.11 in the PNGs and 4.16 in the movie, in 8-bit luma units of motion-compensated second difference divided by √6. The issue is already visible before encoding. Disocclusion and imperfect registration also contribute to the metric. The far side of the hair is dark. The window glass suggests rooms with light and silhouettes, without full interiors.
* **Scope** · The assembly is opt-in through the Fanlight launcher. The cloth, eye film, contact pass and lens are implemented on the playable character. The original movement and character assets were used. An independent pass on movement and gaze landed after this recording, so the launcher's exact motion can differ.

Recheck the captured files from the project root with `python3 -B Tools/check-fanlight-motion.py` and `python3 -B Tools/check-fanlight-hair.py`. The former also rejected a missing sole sample, a mismatched pupil readback and an excessive tissue displacement when those errors were injected into a copy of the log. The latter measures five eight-frame windows at fixed landmarks for this take. Recheck those locations if changing the shot.

## Live check on the Mac

[Opening in play](../../Previews/Reviews/Fanlight/Live.png) · [After forward input and zoom](../../Previews/Reviews/Fanlight/LiveRear.png) · [Performance readbacks](../../Previews/Reviews/Fanlight/Live.txt) · [Walk in the film](../../Previews/Reviews/Fanlight/Walk.png)

The updated Mac editor game was launched at 1600 × 1000 with 120% screen percentage using `-YardPlayCheck -NoSound -unattended -RenderOffscreen`. The check held ordinary forward input, released it, then sent wheel notches. Speed rose to 118 cm/s and returned to zero. Nell faced away from the camera after the turn. The 120 mm close screenshot therefore shows her hair. The earlier shot begins at 96 mm. The gameplay suite then reported 433 passes and zero failures.

| Live phase | Frames | Frames per second | Mean game tick |
| --- | ---: | ---: | ---: |
| Portrait idle | 45 | 4.03 | 169 ms |
| Forward and stop | 45 | 3.89 | 196 ms |
| Zoomed in after walking | 45 | 3.92 | 209 ms |

These are short offscreen samples of the normal game loop. This configuration is too slow for responsive play. The simulation step hit its 66 ms cap. In all three samples, 33.19 million of 34.65 million submitted triangles used hair materials. These submission counts do not isolate the cause of the slow frames. Profiling should distinguish CPU pose and mesh updates from the cost of drawing and shadowing the groom before changing coverage.
