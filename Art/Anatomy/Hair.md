# Hair on a moving character

Start with a close turn from rest, a sudden stop and a glance over a raised shoulder. Watch three places separately. The part should stay seated, the main locks should carry weight through the stop, and a loose end caught on the collar should slide or release. Use the same motion when comparing grooms.

## A turn under the station window

[Face in motion](../../Previews/Nell-Night-Window.mp4) · [Hair in motion](../../Previews/Nell-Night-Strands.mp4) · [Rear detail](../../Previews/Nell-Night-Strands.png) · [Lighting and skin comparison](../../Previews/Nell-Night-Light.png)

Open [Listening](../../Open%20Nell%20Listening.command) or run `./Open\ Nell\ Rig.command --turn`. In Blender use **N → Nell → Performance → Hair dynamics**. Work on a copy. The two saved scenes play their baked keys without the sidebar. The other Night scenes have the softer lights and surface strands but retain their original performances and a lighter groom.

* **Tie tension** changes the gathering directly. Scrub near frame 155 and move the slider from zero to one. The crossing sections flatten and bunch, while the lengths below remain loose. This is a local shape control. There is no simulated knot or sliding of individual threads through the tie.
* After changing **Air speed**, **Fibre drag**, **Curl memory**, **Hair gauge**, **Wet mass scale**, **Gravity scale** or the body animation, choose **Bake hair dynamics**. This replaces the hair motion over the scene range. Start with no breeze, turn her head and stop. Watch for drag during acceleration, travel past the stopping point and diminishing recoil. Test a breeze separately.
* The [guide extraction](../nell_lock_guides.py) uses 341 lock paths. Some sections have both ends pinned. The [solver](../nell_drape.cpp) advances in world space at 120 Hz for a 24 fps shot, with a settling interval before the first frame. It solves length constraints, uses separate drag along and across the shaft, and tests moving body volumes. The [cloth correction](../nell_drape_cloth.py) checks free strands against evaluated surfaces. Very fine ends can still cross cloth.
* Listening and Turn hide the solid lock surfaces. The [volume](../nell_fibre_volume.py) contains 81,415 Blender curves. Another 11,227 [surface curves](../nell_fibre_surface.py) break up the outline and highlights. Each strand has a reproducible path through its bundle. These 92,642 curves inherit motion from the guides. The 762 loose hairs are solved separately. Contact is approximate and there is no all-pairs collision solve.

In [the reference reel](https://www.youtube.com/watch?v=ZM_JjdQT-O4&t=53s), the locks in front slide across the chest as the head rises. Compare the [tied section at 2:39](https://www.youtube.com/watch?v=ZM_JjdQT-O4&t=159s), [nape at 3:10](https://www.youtube.com/watch?v=ZM_JjdQT-O4&t=190s) and [cheek strands at 4:00](https://www.youtube.com/watch?v=ZM_JjdQT-O4&t=240s). Track the fastener in head space and the ends against the costume. The timing difference between them is the useful observation.

For a new character, see the [SIGGRAPH strand course](https://advances.realtimerendering.com/s2025/content/Strand%20Hair%20in%20IJGC%20-%20Final%20Slides%20%28Post-Conference%29.pdf#page=20) for guide simulation and [Marschner et al.](https://www.cs.cornell.edu/~srm/publications/SG03-hair-abstract.html) for the angle dependence of single-fibre reflections. Nell uses Blender’s hair shader. Rotate a broad light across the part and check that highlights separate along the shafts. Keep the strand distribution stable from frame to frame.

Run `python3 Art/check_nell_drape.py` for controlled motion and contact cases. [The scene test](../check_nell_fibre_volume.py) samples evaluated curve bindings in both saved scenes and checks that changing and restoring tension recovers the same geometry. It runs as part of `Tools/check-nell-night.sh --rig`. The [wide turn](../../Previews/Nell-Night-Turn.mp4) and the `--drape-profile` and `--finish-compare` studies document earlier stages. The latter two use the local BeforeDrape and BeforeFinish reference files.

## Earlier study of Listening at two distances

[Watch the full shot](../../Previews/Nell-Night-Listening.mp4) · [Watch the hair at native detail](../../Previews/Nell-Night-Hair-Close.mp4) · [Compare the same eight seconds](../../Previews/Nell-Night-Hair.mp4) · [Inspect the portrait views](../../Previews/Nell-Night-Listening.png)

The current eight-second comparison shows the previous motion on the left and the gravity study on the right. The sampling figures below describe an earlier experiment with fixed animation. Look at the part through the first hold, the lit edge by the pin during the turn and the darker temple after she settles. The shimmer was already in the source frames. The median free fibre covered roughly 0.028 pixels in the wide shot. Two large movements in the chestnut mesh proved to be lashes during blinks.

The [material setup](../nell_groom_lod.py) uses the active lens, sensor width, delivery dimensions and view depth to estimate pixels per millimetre. It assumes a perspective lens with automatic sensor fit and square pixels. Frame 155 measured 0.675 px/mm at the head in the wide view and 2.887 in the portrait. As the scale falls from 2.6 to 0.5, highlights broaden smoothly and the wet coat weakens more on the fine fibres than on the locks. Changing the render percentage for extra samples leaves this transition alone.

The [wet groom](../nell_rain_hair.py) keeps the same paths, widths and collision response across the transition. The bake advances 762 free strands with 28 points each. Moving contact volumes approximate the shoulders and collar. Neighbouring fibres clump in families of six. Contacts between every possible pair of strands are outside this model. The roots stayed fixed in head space through all 192 frames. See also [Epic’s guide to groom scalability](https://dev.epicgames.com/documentation/en-us/unreal-engine/groom-scalability-and-performance-with-unreal-engine) for separating simulation cost from the representation used for rendering.

The [shot script](../nell_listen_study.py) renders the full frame at 24 samples and a second view of the same frame at 72 samples with twice the resolution along each axis. The latter covers a 352 × 384 pixel region at delivery size. The [encoder](../../Tools/nell-night.sh) resizes it once and feathers the outer 22 pixels. This extra sampling region is fixed for Listening. For a moving shot, track the projected extent of the groom or supersample the entire frame.

### Keep each lock coherent through the turn

The [projection script](../nell_groom_projection.py) records the evaluated triangle positions, 762 free strands and 526 short rooted paths for every frame. It gives each fine path a narrow strip for tracking pixels in the gaps between solid surfaces. These strips never enter the shading or physics calculation.

The [sampling pass](../nell_groom_resolve.cpp) identifies the front surface at each pixel of the 704 × 768 render. It follows the same point on that triangle into up to eight earlier and eight later frames. A sample loses weight with distance in time, projected motion and brightness difference. The pass rejects occluded samples, mismatched materials, large depth differences and extreme changes in brightness. A surface appearing for the first time can keep only its current sample. The original frames are always the inputs, so a past result never feeds into a later one. The eye region moves with the corneas to exclude lashes and brows that share the hair material. Sleeve geometry masks the part of the hair behind the shoulders.

This is an offline treatment specific to the filmed shot. The Blender viewport shows the animated geometry and distance-sensitive highlights. It does not run this temporal pass. For a new take, rebuild the projected positions from the exact scene and lens used for its frames. Recheck loose ends against lit skin and the silhouette during fast reversals. The effect of a strand crossing another surface within a fraction of a pixel can still change between frames.

### Earlier sampling results

The [measurement script](../check_nell_shimmer.py) aligns successive frames and averages the absolute change in brightness across three hair regions. The values include genuine movement and reflections. Check edge strength alongside them since blurring alone could reduce frame differences.

| Sequence, frames 97–288 | Mean change in 8-bit brightness | Edge strength, RMS |
| --- | ---: | ---: |
| Original PNGs | 3.174 | 7.984 |
| Supersampling alone, PNGs | 1.566 | 10.008 |
| With tracking, PNGs | 0.469 | 9.941 |
| Supersampling alone, decoded MP4 | 1.322 | 10.026 |
| With tracking, decoded MP4 | 0.522 | 9.938 |

For the late hold at frames 248–255, aligned change in the decoded movie fell from 0.987 to 0.246. The three regions cover the crown and both temples. During the turn, real highlights travel across the surface. These measurements include that movement. The encoded comparison also includes a change in H.264 quality from CRF 10 to 8. The PNG rows isolate the change to sampling.

From the project root, with the earlier frames still available, run

```sh
/Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13 \
    Art/check_nell_shimmer.py 'AliceSlop/Saved/NellRain/BeforeGroom/listening*.png' \
    'AliceSlop/Saved/NellRain/listening*.png' --full
```

## Dry baseline in Quiet

See [Night](../Nell-Night.md) for the scalp contour, additional short roots, damp lock motion, contact and surface treatment added since Quiet.

Measurements below come from the basis curves in [Nell Quiet](../Nell-Quiet.blend). They describe this asset. Fit each new character from reference.

- [The groom builder](../nell_individual.py) expands 127 drawn paths into 762 free strands. Each gets 28 points, with the first two clamped in head space. Lengths span 92–302 mm. The 635 finer additions have nominal root diameters of 37–77 µm. The original 127 span 43–164 µm. These are render widths calculated from twice the bevel depth times point radius. The solver's variable called `diameter` is a dimensionless radius multiplier.
- [Eight damped hinges](../nell_locks.py) move the temple locks and three upper and lower pairs. Six [mesh offsets](../nell_load.py) vary the motion across the sculpted masses. [The free strands](../nell_fibres.py) integrate separately with gravity, head acceleration, relative airflow, bending and length constraints. Each station relaxes toward the drawn shape. Contact uses the resting face and moving collar and shoulder ellipsoids. There is no strand self-contact or water transport.
- [Bake follow-through](../nell_controls.py) writes native animation and also replaces skirt, earring and neck tension tracks. Use a working copy. Quiet uses Crosswind 0.48, Damping 0.96, Inertia 1 and Neck tension 0.35. These are artistic gains. Damping affects both air load and mechanical decay. Rebake after changing posture, timing, gravity or wind.

## How to transfer the rig

### Seat the roots

[Scalp reconstructions](https://pubmed.ncbi.nlm.nih.gov/16637886/) show slanted follicles in small units. [Follicle and shaft studies](https://pubmed.ncbi.nlm.nih.gov/17919197/) link curl to asymmetric growth and rotation of the shaft cross section. Record emergence direction, density, part, whorls and curl separately by region. Derive these from the individual. Store a scalp triangle, barycentric coordinates and a local tangent for each attachment. Reconstruct them after skin motion. This matters most at mobile temples, brows and beards. Bind lashes to the lid margin and keep them out of the wind solve.

### Give the shaft a resting shape

The outer cuticle surrounds a load-bearing cortex. [Single-hair measurements](https://pubmed.ncbi.nlm.nih.gov/35780570/) distinguish how these layers share bending and tensile loads. [Elastic rod models](https://www-evasion.inrialpes.fr/Publications/2006/BACQLL06/sigFinalHair06.pdf) couple bending and twist. For a circular rod, bending stiffness scales with diameter to the fourth power at fixed modulus. Keep physical diameter separate from render width.

Give tight curls enough samples to preserve each turn and track a material frame along the shaft. Nell’s longest edges reach 15 mm. Double sampling on a test lock and compare recoil before adopting that spacing. For pinned hair or braids, add moving attachment points and simulate the hanging length from the final tie.

### Make contact and air local

[Dry friction experiments and simulation](https://gdaviet.fr/files/hairContactSiggraphAsia2011.pdf) show how neighbouring hairs move together, then slip apart. First update collision surfaces from the animated cheek, ear, shoulder and costume. Check the swept segments between stations. Resolve normal penetration, then limit tangential slip relative to the moving surface. Add nearby strand contacts within dense locks. Use [turbulent flow research](https://pbcglab.jp/files/pdf/ievc2019_demura.pdf) to guide gust scale. Sample a shared world wind field across both solvers, attenuate it behind the head and inside thick locks, then subtract each fibre’s velocity.

### Separate humidity, rain and light

[Wet and dry tensile tests](https://pmc.ncbi.nlm.nih.gov/articles/PMC9544838/) show that absorbed water changes stiffness. Fit bend response separately. [Liquid bridges](https://www.cs.columbia.edu/cg/liquidhair/) can pull neighbouring fibres together. Track absorbed moisture and surface water independently. Give exposed sections extra water mass, let it drain toward low points and let bridges break under separation. Keep sheltered roots dry until water reaches them.

Quiet uses ordinary Principled surface materials. [Measured fibre scattering](https://www.cs.cornell.edu/~srm/publications/SG03-hair-abstract.html) produces multiple highlights that shift with shaft orientation. Test a strand shader with tangent, absorption, cuticle tilt and longitudinal roughness. Check [multiple scattering](https://www.cs.cornell.edu/~srm/publications/SG06-hair.html) especially on light hair. Feed the same surface water state to the shader and contact solve.

## Checks before reuse

1. Compare [root and length checks](../check_nell_load.py) with a neutral hold and rapid reversal. Log socket drift, segment stretch and tip settling time. Inspect half frames too, since linear interpolation can shorten a rotating segment.
2. Turn through a crosswind, lift a shoulder and raise one brow. Check for sliding roots, cheek crossings, collar tunnelling and abrupt release. Repeat at twice the solver rate to expose numerical jitter.
3. Under fixed exposure, orbit a narrow light through front, grazing and backlight. Repeat dry, damp and draining. Review the silhouette in motion at portrait and gameplay distances for sparkling tips, synchronized clumps and sudden changes in thickness.

## Verifying the Yard groom

The complete fitted groom contains 94,570 curves including 68,791 inner hairs. During the close take, confirm attachment and activation of both batches. The guide solver moves 1,103 paths and transfers motion to their followers. The per-curve appearance uses `Art/Surfaces/NellOptics.json`. Keep the source longitudinal and radial widths separate in the export. Unreal approximates them with one reflection lobe. Use the delivery camera's projected pixel density for strand roughness even when supersampling a shot.

NG03 preserves 81,415 main hairs and 11,227 flyaways as 16-bit samples of the Blender strand random input. Each source object restarts its curve index. The main ramp has 32,311 distinct sample positions. The other 1,928 curves use authored colors. The renderer reconstructs the coordinate from the low and high bytes at each vertex before shading. The flyaway material has separate dye, roughness, radial roughness and jitter from the Scattered fibres node. `LightFibreReturn` controls excess reflected light above the last interior ramp stop on opaque tubes. It leaves the source coordinates and darker pigments intact.

For a recorded take, the Yard writes its own projected vertices and triangles. `nell-yard-resolve.sh` invokes the same `nell_groom_resolve.cpp` as the Blender recordings. Visibility and depth tests reject crossing locks. A protected region preserves eye and lash motion. This step uses future samples and is available only in exported movies. Compare the live aliasing separately and watch the shadow budget at close range.

NL01 supplies the cylindrical coordinates on the solid Chestnut layers. The loader checks the two vertex counts and CRCs before moving sections are extracted. The Yard log should report 562,575 lock rows and 34,234 facial rows. Those are mesh vertices, separate from the curve totals. The close take also reports 225,210 extra spline samples along flyaway bends. Keep the authored polygonal hairline curves intact. Review both the still hairline and a fast head turn with `Tools/check-nell-shimmer.py --previous`.
