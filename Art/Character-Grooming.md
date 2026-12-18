# Grooming a character

In [Hamed Farahpour’s portrait](https://unsplash.com/photos/young-woman-with-long-brown-hair-and-freckles-Pq_OWy_czq8), trace a lock from the narrow separation at the roots to the broad sweep of its windblown ends. In [Lana Graves’s close-up](https://unsplash.com/photos/a-close-up-of-a-womans-face-with-freckled-hair-tlc6RLf_o0Y), follow the fine hair across the forehead. Its shallow bend carries it just above the brow. Use those two scales to judge the silhouette and the hairline separately.

## Fit the roots

Follow the build order in [`make_nell()`](nell.py). [`nell_face.py`](nell_face.py) supplies the fitted head and tags its skin polygons `face`. [`nell_groom.py`](nell_groom.py) uses Blender’s `mathutils` and the mesh helpers in [`cast.py`](cast.py). Guide coordinates are millimetres, with +X forward and +Z up. Mesh vertices are metres.

- `vault()` places guides along the skull profile in [`nell_portrait.py`](nell_portrait.py). `skin_contact()` finds the nearest point on the tagged face mesh and offsets along its normal. Nell’s fine fringe starts 0.33 mm beneath the skin and rises gradually.
- Keep the contact calculation and final transforms in sync. Apply `fit_vault(..., hair=True)` and `crown_fit()` to the new hair vertices, then `fit_figure()` to the whole head. Recheck contact after changing the skull.

## Shape the hair

1. Leave skin visible between two thin underlayers. Start the locks nearly tangent to the scalp, then vary lift and direction. Nell’s diagonal sweep closes the part before the highest point and rounds the crown.
2. Sweep flattened sections along each lock. `section()` carries the previous width direction forward to prevent flips. `lock()` adds fine fibres around the solid core. `strand()` tapers three-sided tubes at the ends. Vary where small groups separate.
3. For a new character, mark the part, temples, ears, nape and collar on the fitted head. Replace Nell’s guide coordinates and wind direction. Keep the random seeds fixed while comparing shapes.

## Check the result

For turns, measure the cranium and fixed roots in [the same exported frame](check_nell_pose.py). If they agree, compare the nose direction with the camera and the shoulders. Inspect the free lengths separately. Nell's [resting sweep](nell_groom.py) was reduced so air and inertia can supply more of the motion. The [runtime](../AliceSlop/Source/AliceSlop/OrraArt.cpp) expresses the wind in the head's local frame and computes turn speed from successive head orientations. Reset the previous heading across a cut to avoid a spurious impulse.

| View | What to inspect |
| --- | --- |
| Low front, three-quarter and profile | Trace the crown into the back of the head. Look for a flat top, a central notch or a raised ridge behind the part. |
| Close-up with eyes and lids present | Trace each wisp past the brow and upper lid. A strand that disappears and reappears over the eye may cut through the socket. Guide it around the orbital rim before applying minimum clearance, as in `hairline()`. Nearest-point fitting can catch the inner wall. |
| Rear gameplay camera during turns and stops | Check that pins stay seated, loose ends lag and settle, and locks clear the collar. |

[`nell_surfaces.py`](nell_surfaces.py) tags fixed hair `hair:root` and moving groups `hair:lock0` through `hair:lock15` with matching `hair:wisp` indices. [Unreal’s drape solver](../AliceSlop/Source/AliceSlop/OrraDrape.h) moves groups of fibres together. Its cheek and nape heights are specific to Nell. Refit those thresholds for a different build and verify motion in the game.
