# Character studies for Saint Orra

A character should stay recognizable when the lens moves, the key light changes sides or the costume comes off. Start with a fixed head and torso, then test breathing and movement separately.

For the moving figure, see [Human movement studies](Movement-Studies.md). It includes film timecodes, a measured turn and a repeatable Unreal walk and stop.

## Choose references by question

| Question | Source | Observation to bring to the sculpt |
| --- | --- | --- |
| What gives the cheek, mouth and chin depth? | Julia Margaret Cameron, [Mrs. Herbert Duckworth](https://www.metmuseum.org/art/collection/search/283098) and [Julia Jackson](https://www.metmuseum.org/art/collection/search/267426) | Compare the profile of the brow, nose, lips and chin against the dark background. In the frontal portrait, follow the cheek into the side plane of the jaw. |
| Where do the brows and eyelids sit? | [Houcine Ncib, front portrait](https://unsplash.com/photos/woman-with-freckles-and-brown-eyes-B4TjXnI0Y2c) | Hair pulled back exposes the temple. Check the inner brow, the upper lid under its shadow and where the tail thins toward the outer corner. |
| What stays attached as the hair moves? | [Hamed Farahpour, swept hair](https://unsplash.com/photos/young-woman-with-long-brown-hair-and-freckles-Pq_OWy_czq8), [Lana Graves, eye detail](https://unsplash.com/photos/a-close-up-of-a-womans-face-with-freckled-hair-tlc6RLf_o0Y) and [Andrey K, side view](https://unsplash.com/photos/a-close-up-of-a-womans-face-with-her-hair-blowing-in-the-wind-Ag4D4bHXSJM) | Trace the shallow emergence at the root, the first unsupported bend and the lock that rejoins the cheek. Check the shadow cast on the skin. |
| How much crown shape survives a frontal view? | Cameron, [The Mountain Nymph Sweet Liberty](https://www.metmuseum.org/art/collection/search/268697) | Follow the large silhouette separately from the small, uneven wisps at the hairline. |
| How do we read a neck in a game camera? | Ciri in [a forward lean](https://www.denofgeek.com/games/best-video-game-easter-eggs-ever/), [front view](https://www.pinterest.com/pin/steam-community-screenshot-cirilla--541065342747008411/) and [turned view](https://www.pinterest.com/pin/comunidad-steam-captura-ciri--799037158875976722/) | Trace from behind the ear to the outer shoulder. Observe where the nearer shoulder conceals the base of the neck. The poses differ, so use each image for silhouette and overlap. |

The photographs and screenshots are visual references. Nell’s identity and costume come from [her concept](Concepts/Nell-Full-Length.png). Record the source, license and local changes for each mesh or texture that actually ships. See [Nell’s cage and measurements](Anatomy/README.md), [grooming](Character-Grooming.md), [surfaces](Surfaces.md) and [game comparisons](Nell-References.md).

## Work from the silhouette inward

1. **Mark the fixed points.** In rest space record the ear canal, eye centres, brow, nose tip and base, lip seam, chin tip, jaw angles, clavicles and outer shoulder span. Keep the coordinate system and units with the measurements. Use the [lateral skull illustration](https://openstax.org/books/anatomy-and-physiology-2e/pages/7-2-the-skull) to locate the bony forms. Scalp, fat and muscle complete the silhouette.
2. **Build a continuous head and shoulder surface.** The [sternocleidomastoid attachments](https://www.ncbi.nlm.nih.gov/sites/books/NBK532881/) guide the two soft bands from behind the ears toward the sternum and inner clavicles. The [trapezius study](https://pubmed.ncbi.nlm.nih.gov/23916077/) guides the transition across the back toward the outer clavicle and shoulder blade. Keep the central hollow shallow. Inspect the back in grazing light.
3. **Check the chin in three planes.** Narrow across the jaw, soften the front corners and lift the underside independently. Track chin projection from the side throughout. A pointed contour can hide a wide flat pad underneath. Work at the mesh level until the planes read in untextured clay.
4. **Fit the eyes as a system.** Place the globes, fit the lid rims against them, then attach lashes and build the brow hairs on the fitted surface. Compare the left and right lid openings in a level camera. Check the globe pivots at blinks and glance extremes. Keep small differences that belong to the expression.
5. **Add skin and hair in layers.** Separate pigment, small-scale relief, roughness and subsurface response. Use the same fold paths for lip geometry and its fine relief. Reproject roots after any change to the scalp. Inspect the brow and eye under glancing light before approving strands.
6. **Fit the clothing last.** Trace the shoulder seam from the base of the neck to the sleeve crown. Place the arm pivot under the crown. Check that raising the arm leaves space beside the collar. Align the neckline with the same chest transform and breathing offset as the bodice. Compare the belt, button stand and armpit folds on inhale and exhale.

## Camera checks

Use an orthographic camera for measurements, then a perspective camera for the player’s view. Freeze one exported pose. Keep the actor, eyes, lights, target point, focal length and radius fixed. Move the camera through a half circle. Compare both profiles, the point at which the nose covers the far eye, and the overlap between the jaw and the far side of the neck. Use a second pass above and below eye level. Test live motion afterward.

[The orbit script](character_orbit.py) expects a packed, static Blender scene and a camera aimed at the head centre. Set `--name`, `--face`, `--face-distance`, `--radius`, `--drop` and `--lens` for another character. Distances are metres and focal length is in millimetres. It checks object transforms and camera distance at each frame. The check assumes frozen vertex data. A rig or shape keys should be evaluated into a snapshot first.

For a new character, save a short record with the following fields.

| Record | What to keep |
| --- | --- |
| Intent | Character, concept, dominant silhouette, asymmetry, habitual posture |
| Evidence | Named sources and what each one helped resolve |
| Measurements | Units, coordinate frame, sample locations, approved widths, lengths and depths |
| Pose | Capture identifier, camera target, radius, lens, light positions and expression |
| Revision | Problem view, change to the mesh or rig, comparison view and remaining limits |
| Handoff | Rest source, shaded pose, untextured study, motion clip, asset permissions and reproduction commands |

## Fit the bodice over the hips

Review the clothed silhouette down to the widest part of the hip. A crop at the belt hides how quickly the skirt opens. Compare [the two coats](../Previews/Nell-Fit.png) and [the same coats from the side](../Previews/Nell-Fit-Turn.png). The earlier cut is on the left in both studies. Each pair uses the same orthographic projection and directional lighting. The [comparison script](compare_tailoring.py) accepts two saved Blender pose studies. Save a copy of the first pose before rebuilding the studio scene.

For Nell I reduced the width of the lower ribs, then adjusted the front and back depth separately. I kept the shoulder joints and upper sleeve patterns in place. The [bodice](nell_tailor.py) and [skirt](nell_atelier.py) share a single waist section in [the figure generator](nell.py). Redraft the upper skirt between that section and the hip. Check the front dip of the belt, the folded edge over the hip, the back bow and the resting hand from both sides.

These widths and depths in millimetres describe the fitted wool surface at fixed standing heights. The exposed sleeve, belt, facing and trim are excluded. Anatomical measurements would require a separate body surface under the coat.

| Standing height | Earlier width | Current width | Earlier depth | Current depth |
| --- | ---: | ---: | ---: | ---: |
| Chest at 1270 mm | 287.1 | 251.8 | 248.1 | 224.9 |
| Lower ribs at 1210 mm | 263.4 | 227.7 | 220.8 | 198.2 |
| Waist at 1125 mm | 226.6 | 202.0 | 186.2 | 165.4 |
| Under the belt at 1050 mm | 274.5 | 230.0 | 214.4 | 190.6 |

The [fit check](check_nell_fit.py) casts rays from outside the leather toward the top edge of the overskirt. In the current rest pose that edge sits 4.82–11.52 mm inside the outer belt at 348 samples. Repeat the visual check during breathing and turns because the sections move independently in Unreal.

## Check the turn in the actual pose

Compare [the two poses](../Previews/Nell-Pose.png) and [their silhouettes from the side](../Previews/Nell-Pose-Turn.png). Both have the narrower bodice. The earlier idle is on the left. Both views keep one camera for the pair. Hide loose hair first so its sweep cannot masquerade as a tilt of the skull.

The [pose check](check_nell_pose.py) matches triangle centres in the Blender cast export and Unreal portrait. It fits a separate rotation to each region after undoing the engine's Y reflection. The table gives approximate angles in degrees in Blender space. The chest estimate includes a little deformation from breathing.

| Region | Earlier yaw | Current yaw | Current roll |
| --- | ---: | ---: | ---: |
| Cranium | 13.36 | 34.60 | 6.70 |
| Pinned hair | 13.36 | 34.60 | 6.70 |
| Upper chest | 42.89 | 46.12 | 6.57 |
| Belt | 42.89 | 34.36 | −4.47 |
| Skirt at the belt | 36.84 | 34.36 | −4.47 |

The earlier portrait camera was at 5°. That put the face just 8° off frontal, although the shoulders turned nearly 38° away from the lens. The roots tracked the skull in both poses. The revised [idle animation](../AliceSlop/Source/AliceSlop/OrraNellMotion.inl) resolves the head relative to the chest and leaves room for a small independent glance. The [coat deformation](../AliceSlop/Source/AliceSlop/OrraFlex.inl) blends from the pelvis at 107 cm to the rib cage at 129 cm. Arms and collar follow the upper end of that curve. Recheck both hands against the skirt every time the shoulder or hip angles change.

For another character, choose a rigid skull region clear of expressions, a pinned part of the groom and a patch on each side of every articulation. Use the same mesh topology for the rest and posed data. Check that a rigid fit has a small residual before trusting the rotation. The numeric values here describe a single pose of Nell.

## Reproduce Nell’s studies

In [Nell’s waist scene](Nell-Waist.blend), frames 1–3 select the portrait, the front of the bodice and the turned view. All three cameras have an 87 mm lens and sit 2.20 m from the same point on the torso. The head is already turned in the Unreal pose. Use the front view to check sleeve height and the line from the buttons to the belt. In the third view, check how far the near sleeve overlaps the ribs. The clay image uses camera 1 with the hair and head ornaments hidden and the coat still on.

Compare the [shoulder span](../Previews/Nell-Sculpt-Shoulders.png) with the [clothed profile](../Previews/Nell-Sculpt-Shoulder.png) before moving the arm pivots. Widening the shoulder alone gave Nell square corners. The revised mesh rounds the deltoid and lets the collar sit lower. The [measurements](Anatomy/README.md#jaw-and-nape) and [section check](check_nell_neck.py) track what changed under the costume.

Frames 4 and 5 of the waist scene keep the 87 mm lens and move back to 2.69 m. Compare [the waist and hips](../Previews/Nell-Hip.png), [the front of the dress](../Previews/Nell-Hip-Front.png) and [the same front view in clay](../Previews/Nell-Hip-Front-Clay.png).

Run from the project root on the Mac. The cast export rewrites the roster. Wait for the portrait capture to finish before building the posed Blender scenes. The orbit film uses FFmpeg on the executable path.

```sh
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/check_nell_neck.py
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/check_nell_fit.py
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/nell_ortho.py
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/nell_ortho.py -- --shoulders
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/nell_ortho.py -- --bust
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/cast.py
bash Tools/motion-mac.sh --portrait
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/check_nell_pose.py
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Art/nell_studio.py
"$BLENDER" -b Art/Nell.blend --python-exit-code 1 -P Art/nell_waist.py
"$BLENDER" -b Art/Nell.blend --python-exit-code 1 -P Art/nell_full.py
"$BLENDER" -b Art/Nell.blend --python-exit-code 1 -P Art/character_orbit.py
"$BLENDER" -b Art/Nell.blend --python-exit-code 1 -P Art/character_orbit.py -- --film
bash Tools/motion-mac.sh --nell
bash Tools/test-mac.sh
```

The waist study includes the [shaded view](../Previews/Nell-Waist.png), [matched clay](../Previews/Nell-Waist-Clay.png), [front of the bodice](../Previews/Nell-Waist-Front.png) and [turned view](../Previews/Nell-Waist-Turn.png). The [camera orbit](../Previews/Nell-Orbit.mp4) holds the figure still. The [Unreal clip](../Previews/Nell.mp4) shows live breathing and motion. Gameplay tests cover simulation behavior. They cannot judge likeness, silhouette or clipping by eye.
