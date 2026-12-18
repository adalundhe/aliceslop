# Nell · Holding back

[Eight seconds at the station](../Previews/Nell-Quiet.mp4) · [Waist-up motion and skin deformation](../Previews/Nell-Quiet-Motion.mp4) · [Two performances](../Previews/Nell-Quiet-Comparison.mp4) · [Portrait](../Previews/Nell-Quiet-Portrait.png)

Nell told the coroner she heard nothing. When she hears the latch, she recognises the person to whom she owes the truth. She can manage the apology while looking at them. She has to look down before she can name what she heard.

This is a Blender study of a young adult speaking quietly. The timing and temporary synthetic voice are shared across the takes. The camera and the lighting cues stay fixed between versions. No motion capture was retargeted. The Unreal character is a separate asset.

## Watch the handoff

- **0.6–1.6 s**. Start with the gaze. Follow the ear over the collar, then the change in the shoulder line. The eyes find the listener before Nell has finished turning.
- **1.65–2.5 s**. The cheek lifts on “forgive.” The two lip edges come together on the M of “me.” Watch the ends of the mouth as they release.
- **2.7–3.8 s**. Her attention drops and she swallows. The neck moves over the bodice. The loose hair has farther to travel than the pinned hair.
- **4.25–5.33 s**. The mouth carries “I knew he was” over one continuous change in the direction of her nod. The forehead gathers locally. The temple stays comparatively quiet.
- **5.3–8 s**. Watch the B closure, then the transition from speaking to listening. There is no line of dialogue to carry the final look.

![Close-ups of Nell in the earlier Detail take on the left and Quiet on the right](../Previews/Nell-Quiet-Comparison.png)

The stills compare **Detail** on the left with **Quiet** on the right. From top to bottom they show frames 107, 41 and 110. The [movie comparison](../Previews/Nell-Quiet-Comparison.mp4) starts one revision later, with **Arc** on the left. That isolates the smaller speech movements, physical skin response and new hair motion after the neck was rebuilt. The [profile test](../Previews/Nell-Arc-Profile.mp4) isolates the earlier neck change between Detail and Arc.

## What the reference changed

I reviewed the [59.7-second stage and game montage](https://www.youtube.com/shorts/vsKGDk_LN2k) across its full duration at one-second intervals, revisiting individual beats at finer intervals. The montage has a music track. The two images are sometimes in sequence and sometimes stacked, and a blink can land at a different time in each. It is useful for studying motion and light. It cannot establish the studio's rig, solver, exact offsets or spoken delivery.

| Time | Observation | Direction for Nell |
| --- | --- | --- |
| 0–4.7 s | The hands and forearms stay in contact as the heads incline. One chin descends while the other person holds the look a little longer. | Let a support stay loaded while a different part of the pose changes. Keep the hand near the waist quiet. |
| 5–11.5 s | A lifted sleeve catches broken highlights. Later a glance changes across a blink in a very dark face. | Preserve grazing highlights as the woven surface rotates. Let the lids interrupt reflections. |
| 11.9–14.7 s | A lip closes, the gaze shifts and the lower lid changes under the touch before the long eye closure. The corners start to lift as the eyes close. | Separate eyelid tension, cheek lift, seal and jaw action. Avoid a single gain on the entire expression. |
| 15–27.5 s | The sloped shoulders continue to support a small head tilt. During the later upward look the eyes become visible below a lowered brow. | Give the upper neck and the eyes separate targets. Leave the rib cage time to settle. |
| 28–41 s | An upturned chin changes into a lowered gaze. Elsewhere an overhead lift carries the shoulders up while the cheek changes shape. The warm light on a nearby face falls off quickly. | Keep a readable silhouette through elevation changes. Use surface orientation to distinguish soft skin from fabric and metal. |
| 42–45.8 s | The head changes direction over a loaded torso. The neckline first lengthens along one side, then folds down into the turn. | Distribute bending and turning over the neck. Follow the shoulder line separately from the eyes. |
| 46–53.5 s | A hand braces, a shoulder takes weight, and the body follows. In the orange close-up around 51.4 s the eye reflection vanishes during closure and returns in a different place relative to the pupil. | Vary support and release between the arms. Keep the iris pigment distinct from the corneal reflection. |
| 53.6 s to end | A lowered head turns over a shoulder. The final dance uses much larger actions with shifting weight. | Keep the body controls capable of large actions while using a smaller range for this admission. |

See also the [earlier dialogue studies](Nell-Detail.md) and [focus and posture notes](Nell-Live.md). The placement of Nell’s face, the timing of her admission and all rig settings are artistic choices.


## How the rig works

**Skin.** The old version combined fixed furrows with several shapes selected by facial controls. In Quiet the controls slide and lift broad regions. [The preparation pass](nell_unlined.py) removes sixteen preset wrinkle shapes, replaces twelve narrow lip actions with broad pad motions and rebuilds the shared skin and lip normal map from grain and pores. A faint healed mark remains in the pigment.

[The surface solver](nell_membrane.py) runs in native Geometry Nodes after both armatures on the complexion and lips. It reads positions and geometry. It has no input for the current expression, frame or camera.

1. Bind each mobile point to neighbours in both directions along two local axes. Store reference positions and triangle areas. The mobile region covers 44,305 complexion points and 31,420 lip points. Protect the contact line, the inner lip return and the eye openings.
2. Measure the current triangle area against its reference. Let a shortened patch gain a little thickness while a stretched patch loses some. Smooth across neighbours and bound the response. Triangles below 0.001 mm² contribute no volume correction.
3. Compare the four current chords to their resting lengths. If a pair moves too far apart the correction pulls them together. If the pair crowds together the correction pushes them apart along the current three-dimensional chord. Curved regions can move outward. The animated foundation limits how far skin slides over it.
4. Relax these constraints five times. Store the displacement in `Tissue shift`, in metres. [A second pass](nell_strain.py) measures area again on the result. That field adjusts the strength of fine grain and the width of reflections.

The [motion study](../Previews/Nell-Quiet-Motion.mp4) holds the right-hand camera in head space and hides the outer hairstyle. Orange shows reduced area and blue shows increased area relative to the reference. Colour deliberately amplifies the movement. It is a bounded, smoothed area measurement, with saturation around 16% change in the diagnostic. Pure shear can occur with little change of area. The tangent correction still uses changes of chord length in that case.

The [work of Montes Maestre and colleagues](https://thomaszewski.com/projects/face-wrinkling/index.html) gives a useful comparison for the role of attachments, compression and skin thickness. Their approach models viscoelastic solids. Nell uses a much smaller quasi-static surface approximation. It recomputes from the current pose with no persistent tissue history. It does not resolve individual anatomical muscle volumes, contact with fingers, fine buckling below the vertex spacing or a volume-preserving continuum.

**Speech.** [Speech effort](nell_restraint.py) defaults to 0.72. It trims larger openings, forward lip movement, lateral spread and speech-related cheek pull while retaining the quiet breath. A separate contact gate takes precedence for a lip seal. A value of 1 restores the previous speech driver amplitudes. It leaves the new skin model in place.

**Support.** [Seven neck sections and a pivot near the skull](nell_cervical.py) keep the old head bind matrix for the eyes, hair and teeth. The upper joint takes more of the nod. A low bend and high counterbend let the head glide forward while the gaze stays on the listener. Releasing the rib connection allows the keyed sternum translation to work. Skin weights overlap up the throat and through the collar. [Spine, shoulder and arm timing](nell_support.py) is staggered, with slower changes around the load-bearing hip and different responses in the two arms. The face still tracks a world-space target.

**Hair.** [The groom](nell_individual.py) distributes six physical strands around each of 127 authored paths, including the initial strand. [The solver](nell_fibres.py) follows 762 separate polylines with 28 points each. The first two points set the root and tangent. Each free point sees relative air velocity, with weaker drag along the strand than across it. The head's acceleration, gravity, rest curvature, length constraints and contact all contribute. The solver uses the bind face for contact and moving ellipsoids at the collar and shoulders. [The heavier locks](nell_locks.py) move with a separate spring and torque model. The full groom includes sculpted clumps. Loose hairs do not collide with one another, and a curling strand can still cross the cloth or moving cheek.

**Light.** [The iris](nell_reflection.py) samples clean pigment under a former fixed glint. A curved clear surface catches the stage lights. [A local correction](nell_canthi.py) rolls the outer sclera inward so it clears the temple in a wide glance. [The gaze study](../Previews/Nell-Quiet-Gaze.png) holds the stage, camera and head at frame 107 and changes gaze and closure. The highlights travel across the moving iris and are occluded by the lids. At very high magnification, the lid seam and outer lashes still need refinement. The [textile shaders](nell_textiles.py) follow the weave in resting UVs. Wine silk has the tightest directional response, cotton the broadest. The standing lace has separate transmission from the placket. No new lamps were added.


## Direct a new take

1. On macOS the [launcher](../Open%20Nell%20Rig.command) opens the [unkeyed Quiet rig](Nell-Quiet-Live.blend) in Blender. In the 3D Viewport press **N**, then choose **Nell**. Save a working copy. The [keyed scene](Nell-Quiet.blend) is separate.
2. Move **Gaze target** to a point in the scene. Start the change of attention there. Key **Upper turn**, **Neck turn** or the combined **Face turn** at different times. **Chin dip** works near the skull. **Neck reach** and **Neck sway** counterbend to translate the head. Add breath and a slight shoulder response where the posture supports it.
3. Pose a phrase with the jaw, upper and lower lip, cheek, seal, tongue and asymmetrical expression controls. **Speech effort** is under **Speech**. **Lip seam taper** keeps separate upper and lower movements inside the mouth margin. **Lip softness** limits combined rounding. **Corner softness** adjusts the lateral pull. **Upper lip folds** and **Lower lip folds** now change broad lip pad motion. **Skin** controls adjust the underlying gathers.
4. Key the relevant groups. Once body timing is settled, run **Bake follow-through** on the working range. This replaces the secondary motion tracks. This take uses Crosswind 0.48, Damping 0.96, Inertia 1.0 and Neck tension 0.35. Re-bake after a timing, air or gravity change. Hair motion is cached. The skin solve, gaze and posture work while posing.
5. Check a small look, a long closed-mouth hold, one larger vowel and a turn in profile. For another character, measure rest points, scale, skin mobility, lip contact margins, eye centres and hair roots again. The millimetre masks and rest distances here fit Nell.

The optional Python sidebar and hair solvers are embedded in both files. The native keys, drivers and Geometry Nodes play with automatic script execution disabled. A direct file open works without the panel. The control objects are **Nell · Posture**, **Nell | Face controls**, **Nell · Performance** and **Nell · Gaze target**.

## Evidence and limits

Measurements below are checks on the files. They do not establish perceptual realism.

| Test | Observed result |
| --- | --- |
| [Unauthored pull](check_nell_quiet.py) | On the unkeyed rig a temporary lateral pull of up to 0.55 mm on one patch produced up to 0.056 mm of movement outside its footprint. Half input produced 0.028 mm there. Reversing the pull changed the response. Releasing returned the field to zero. |
| Skin displacement | At frame 107 the solver added at most 0.403 mm on the complexion and 0.080 mm on the lips. These are corrections on top of animation. At frame 1 both corrections were zero. |
| [Lip contact](check_nell_expression.py) | At frame 49 the central aperture fell from 4.30 mm to 3.40 mm. All five sampled columns closed at frames 53–54 and 128–129. |
| [Teeth](check_nell_arch.py) | Across 192 frames the greatest change in measured upper tooth separation was 0.000356 mm. |
| [Motion](check_nell_travel.py) | Over 4.25–5.33 s there was one change in the direction of skull pitch compared with five in Detail, including two small reversals. Overall yaw span remained 18.31° compared with 18.66°. |
| [Animation](check_nell_load.py) | All 192 frames retained the hair roots. Maximum stored segment length error was 0.000020 mm. Across the 164 fully open gaze samples, the largest error at the fixation target was 0.024 mm or less. |
| [Air response](check_nell_air.py) | On a stationary head the median tip moved 3.54 mm down when gravity was enabled. Reversing wind shifted the median tip 37.96 mm along the wind axis. Changing damping from 1.0 to 1.41 changed the median tip position by 5.43 mm. |
| [Controls](check_nell_live.py) | All 22 posture sliders, independent focus, reset, group keying and two short secondary bakes passed in a fresh process. |

The take is an eight-second Cycles preview, 960 × 600 at 24 fps with denoising. Fine detail can soften or shimmer at that resolution. The arc of the head and the weight transfer are authored. The solver and groom are approximations built for close-up inspection. They have not been ported to Unreal.

## Rebuild

From the project root on the Metal workstation, the [Arc build](../Tools/render-nell-arc.sh) reads the two saved Detail scenes. [Quiet](../Tools/render-nell-quiet.sh) reads the saved Arc pair and uses its guide audio. Running these scripts again replaces their corresponding derivatives and previews. With the existing Quiet scenes, use the following.

```bash
bash Tools/render-nell-quiet.sh --render
bash Tools/nell-quiet-studies.sh
```

The [build entry point](nell_quiet.py) and [controls](nell_controls.py) include the two hair modules in the saved derivative. For a non-rendering regression check, substitute any of the named scripts and its matching file.

```bash
/Applications/Blender.app/Contents/MacOS/Blender -b Art/Nell-Quiet-Live.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_quiet.py
/Applications/Blender.app/Contents/MacOS/Blender -b Art/Nell-Quiet.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_quiet.py
```

Run [the combined check](../Tools/check-nell-quiet.sh) to test both files in fresh Blender processes. Use `bash Tools/check-nell-quiet.sh --media` for only the video frame counts, full decoding and comparison of the decoded audio to the original guide.
