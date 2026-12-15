# Fingers and fitted gloves

[Watch the movement](../../Previews/Nell-Night-Glove.mp4) · [Open the take with controls](../../Open%20Nell%20Hand.command) · [Editable study](../Nell-Night-Glove.blend) · [Unkeyed rig](../../Open%20Nell%20Rig.command)

The seven-second [study](../nell_glove_study.py) uses Nell’s left hand. The arm lifts from the sash and the hand opens. The little finger starts the curl. The thumb stays clear until the fingers have folded, then wraps over the index. The wrist keeps turning through the hold. On release the thumb moves first.

| Frame | Check |
| --- | --- |
| [1](../../Previews/Nell-Night-Hand.png) | At rest, follow the shape of each finger from the palm through the open cuff. |
| [26](../../Previews/Nell-Night-Spread.png) | Compare the transverse creases at the two exposed joints. |
| 43 | Look for the middle joint leading the fingertip during closure. |
| [56–78](../../Previews/Nell-Night-Bent.png) | Hold the fist through the wrist turn. The still is frame 72. |
| 87–109 | Follow the thumb as it clears the index. The fingertips unfold in sequence. |
| [131](../../Previews/Nell-Night-Independent.png) | The ring and little fingers curl while the index and middle fingers extend. |
| 168 | Return to the sash. |

The inspection camera moves independently of forearm rotation, wrist extension and deviation. The 106 mm lens stays fixed. An extra stop of exposure, broader window reflection, additional bounce and a small fixed area light make the dark leather easier to inspect. The clip is silent, 1440 × 1036 at 24 fps.

The separate [joint close-up](../../Previews/Nell-Night-Joints.png) follows the index and middle fingers at frames 26 and 46. Both panels use the same lens and camera distance. Compare the shallow forks over the middle joints with the tighter folds at the leather edges. Recreate just this view with `Tools/nell-night.sh --folds`.

## Start with the hand

Use the web of each digit, the hinge positions, the direction of the pad and the lay of the nail. [Chatzıoglou, Pınar and Govsa](https://pubmed.ncbi.nlm.nih.gov/38321636/) measured hand dimensions, differences in finger reach and movement in young adults. A finger length measured on an extended hand and an arc along the centre of a sculpt can use different landmarks. The following are measurements of Nell's left model in millimetres. They are design decisions for this character.

| Arc | Earlier | Revised |
| --- | ---: | ---: |
| Index | 75.26 | 63.03 |
| Middle | 79.86 | 67.68 |
| Ring | 73.11 | 61.84 |
| Little | 62.31 | 52.99 |

[Digit construction](../nell_hands.py) measures along a curved centreline, carries a local dorsal direction and samples 93 sections of 40 points. The pad and the nail have separate profiles. Check silhouette at the base, beside each bend and immediately before the nail. On the other hand the starting wraps differ. Compare each tip against its individual contact before making the two poses symmetrical.

[Finger pose](../nell_hand_pose.py) adds 28 articulated links. Each side has a thumb with spread, base and tip, and four longer digits with spread, base, middle and tip. The distal links carry the nail plates. In Blender use **N → Nell → Index joints**, or expand the equivalent group for another finger. Begin with a small bend at the base. Let the next joint and pad follow. Stagger release across the other fingers.

## What to look for in motion

- Compare the [closed glove at 0:12](https://www.youtube.com/watch?v=0O0O1nJ11o0&t=12s) with the [bend at 1:10–1:14](https://www.youtube.com/watch?v=0O0O1nJ11o0&t=70s). The leather runs over the back of the bend while its inner edge leaves space to fold. In the [turned fingertips at 2:06](https://www.youtube.com/watch?v=0O0O1nJ11o0&t=126s) and [crossed hands at 3:18](https://www.youtube.com/watch?v=0O0O1nJ11o0&t=198s), follow the soft pad up to the point where the nail takes over the outline. A top view alone hides the difference.
- The [capture](https://www.youtube.com/watch?v=dczO9PyDzlM) gathers the digits quickly in the first second. From 1.5 to 4 seconds the hand turns with the fingers still closed. Around 4.4 seconds watch the space open between thumb and index. At 11.9 seconds compare the wrist turn with finger motion. Around 19.8 seconds the index extends independently. In Nell's test the closed interval is long enough to see the palm side as the camera moves.
- In the [pencil study](https://www.youtube.com/shorts/F26a2FvCCBc), follow how each digit takes a turn supporting the pencil from 4.7 to 6.3 seconds. Near 11.7 seconds two fingers stay extended over the other folded fingers. Use this second pose to catch rigs in which one grip value controls every finger.

- In the [layered hand study at 25 seconds](https://www.youtube.com/watch?v=J4ACew5GlNA&t=25s), compare the planes of the curled fingers with the knuckle line. At 43–48 seconds follow the tendon paths. At 50.5 seconds compare the much flatter, open silhouette. Use the same viewing angle to check whether the covering follows that change.
- In the [palm view](https://www.youtube.com/watch?v=1b6sc4VwFek&t=1s) the initial fan has narrowed by 1.67 seconds. Four fingers gather by 2.5 seconds while the thumb stays clear. It crosses the fingers around 4.16 seconds. This separation is why the grip control leaves the thumb free.
- In the [rig study](https://www.youtube.com/watch?v=pdMc4E4qLp0&t=8s) watch the controls at eight seconds, the wireframe in extension and curl at 12–24 seconds and the changing palm and back contours around 40–44 seconds. Compare both sides of each hinge. The creases on the palm and raised landmarks on the back need different responses.

## Direct the hand

On **Live**, open **N → Nell → Hand closure**. Each side has seven controls. Start with the other hand controls at their defaults.

- **Fist** runs from 0 at the fitted rest pose to 1 at full closure. The right hand starts more flexed, so its joint arcs have a separate fit. Compare fingertip positions at the endpoint.
- **Index curl**, **Middle curl**, **Ring curl** and **Little curl** work with **Fist** at zero. Try Ring at 0.95 and Little at 0.93. Then open the other two fingers using their extensor controls. A deep right index curl automatically clears the resting thumb.
- **Thumb clearance** lifts the thumb. With that dial up, **Thumb wrap** rotates it across the curled fingers. Fist supplies both actions in sequence. Use the individual thumb joint trims for adjustments.

The [Blender drivers](../nell_closure.py) and [portable response](../humanoid_hand.py) share [Nell's fitted ranges](NellHand.json). Curl rows are in index-to-little order. Each stores flexion at the three joints followed by roll and lateral spread in degrees relative to bind. The two thumb poses store metacarpal XYZ, proximal XYZ and the last hinge. The portable calculation returns the 19 normalized response channels for one side. Blender applies the fitted bone rotations and surface deformations.

**Wrist and hand** combines eight inputs per side. Try a small wrist extension and vary Passive follow while keeping the individual fingers neutral. Then add Uncurl to oppose the automatic curl. The effect is based on [passive wrist and finger coupling](https://pubmed.ncbi.nlm.nih.gov/15836936/). Keep Fan separate from Grip. Cup biases the ring and little fingers following the [mobile ulnar metacarpals](https://pmc.ncbi.nlm.nih.gov/articles/PMC3788642/). Oppose moves the thumb through multiple axes to allow the pad to face the fingers, informed by [thumb kinematics](https://pmc.ncbi.nlm.nih.gov/articles/PMC4397810/).

**Index tendon response** and the other long fingers each have four extra pulls. FDS biases the middle joint. FDP carries the distal joint. Intrinsic bends at the knuckle while resisting curl farther out. Extensor opens the finger. See the [flexor and extensor mechanisms](https://pmc.ncbi.nlm.nih.gov/articles/PMC4701170/). Direct joint dials contribute to the same output. Both the leather and skin read that output. Small direct offsets remain useful when two pads must arrive together.

The [hand profile](NellHand.json), [portable solver](../humanoid_hand.py) and [Blender bindings](../nell_hand_response.py) separate the response from the character. The ten added metacarpal pivots bring the rig to 38 hand links. Adjust the wrist axes, range from each starting pose and tendon gains when changing character. These are normalized animation controls. They do not solve forces or tendon sliding.

## Cut the glove over the hand

1. Mask the old extensions of the glove. [Sleeve construction](../nell_fitted_glove.py) samples each fitted digit in its own cross sections. Vary the height of the cut around the circumference. Extend the root of each sleeve inside the [new palm covering](../nell_knuckles.py), which carries the knuckle relief. The [skin shader](../nell_hand_skin.py) uses the complexion maps with separate coordinates over each finger and measures deformation after skinning.
2. Build separate inner and outer walls. Turn the top edge inward over a rounded return. Seat the lining into a shallow depression and let the skin recover on the exposed side. The leather casts its own shadow. Its grain coordinates follow the rest surface.
3. Bind both surfaces to the same finger links. Use finger flexion to compress the skin, gather the leather on the inside of the bend and shift the sewn edge. The press shapes on the skin are relative to **Finger cuff pressure**. The underlying finger stays present beneath the cuff.
4. Shape the [exposed joints](../nell_digit_folds.py) before skinning. Smooth the abrupt change in finger radius around each hinge. Give each finger two driven skin shapes and the thumb one. Flexion draws the outside folds apart, gathers the inside and slides skin along the shaft. The wider folds move vertices. Three curved grooves and three finer branches use fields anchored to those vertices for the narrow cores. Local surface strain affects the fine relief and colour.
5. On the back of the glove, reduce the height of the earlier raised forms, preserve a shallow valley between the joints and draw the leather towards the flexed knuckle. The short crescent folds flatten under tension. The sleeves gather on the compressed side. The thumb saddle and three tapered decorative seams are part of the fitted shell. Recheck the turned sleeve roots against the final palm shape.
6. In the [final fitting pass](../nell_cut.py), narrow the tissue just behind the middle hinge and blend the reduction down the shaft. Cut the opening relative to that hinge. The dorsal leather covers more of the swell, the palm side ends sooner and the pressure ridge beyond the edge is lower. Skin underneath, the return, outer wall and seam all use the same position along the finger for joint weighting. The **Proximal taper** and **Recessed leather edge** shapes work together at 1.

## Shape the tip in profile

Nell’s earlier pad continued past the nail and formed a point. **Oval free edge** rounds the pad and extends the curved plate. Keep the original nail root seated, taper the sides and turn the last three rows under to give the edge real thickness. The colour lightens where the plate leaves the bed. The plate is carried by the distal joint. The acting controls remain independent of the fitting shapes.

Measure reach by projecting both surfaces along the terminal finger segment in the posed mesh. The free edges on these two hands extend 1.33–1.92 mm past the pads. Nell’s right middle nail has 0.59 mm less reach than its left counterpart to clear the palm in her tighter curl. Check the curl limits in [NellHand.json](NellHand.json) whenever changing reach or pad depth.

## Check on another character

Retarget the cross sections and the joint centres together. Test neutral, flexion, extension and finger spread. Check both silhouette and the inside of the roll. Sample the evaluated geometry after applying the armature and pressure shapes.

The [Night checks](../../Tools/check-nell-night.sh) isolate 38 direct controls, measure nail rigidity and probe 80 points around each of ten openings in three poses. The inner return overlaps the skin by 0.081–0.188 mm. The outside rim stands about 0.69–0.97 mm above the skin. Across 3,200 samples at the palm the shallowest sleeve overlap is 0.482 mm. At 0.46 on the individual base controls, peak displacement on the glove back is 0.75–0.76 mm.

The [closure checks](../check_nell_closure.py) compare the native drivers with the portable model, check 18 skin shapes and sample the evaluated surfaces. On the two unkeyed hands, run 19 closure values per side, the isolated fingers and additional index curls. With Fist at 1 and the trims at rest the four fingertip gaps are 0.145–0.364 mm on the left and 0.082–0.395 mm on the right. On the left hand in the 168-frame study, the smallest sampled gap between neighbouring digits or between thumb and fingers was 0.219 mm.

The contact check uses sampled points against the fitted palm and closed approximations of exposed fingers and sleeves. A [separate nail check](../check_nell_nails.py) tests each plate against the other digits and nails, leather fingers including the stitches, and fitted palm. It covers the moving left hand on all 168 frames and 62 extra poses across both hands. The nail bed intentionally enters its own digit. These tests exclude subframes, props and costume. Check those in the shot, especially after changing fan, cup or object grips. Sliding friction and contact forces would need a separate simulation.

## Reading the exported Glove deformation

Run `Art/export_glove_rest.py` on the original Blender scene for GR01. The leather uses the authored Rest chart at all 411,960 triangle corners per glove. Check the corner order and UV checksums separately for each hand. Both gloves produce 71,255 rendered vertices and 69,250 shared strain sites. UV splits can duplicate a position without creating a second physical point. The glove uses the leather scan for color and relief and takes its wet coat from surface exposure. The exposed skin has its own deformation and color fields.

Run `Art/export_yard_glove_surface.py` against the saved Glove scene to regenerate both NP01 and NK01. The neutral correction occupies row zero. The 168 posed samples use the original 24 Hz clock. Each NK01 hand stores 20,215 signed 16-bit local compression values per sample in the skin's bind order. Read these by `GloveIndex` so split UV corners receive identical strain. The left hand changes through the study and the right hand holds one pose.

NP01 carries the broad tissue roll and Skin glide shape keys. Each NF01 point carries three main crease distances, three branch distances and six amplitudes. In the recorded study, remove the baked coarse core with the corresponding NK01 sample before refinement. Reconstruct the core at the refined material positions with Blender's six radii, 0.138 mm distance, 0.73 strength and load multiplier `1 + 0.48 * strain`. Derive the normal change on the posed surface before cutting the groove. The perfusion multiplier follows the resolved core and the broader flush is independent. In free play, tissue load is measured on the moving hand because there is no matching recorded frame.

To check the result, compare the published vertices and the interpolated source fields at 56 dorsal and 56 palmar points. `Tools/check-nell-fold.py` also checks a fist, extension, release, topology, discontinuities and the material formula. `Tools/check-nell-crease.py --profiles` measures the visible shadow and redness separately. A deformation can be correct and still disappear in the lighting.
