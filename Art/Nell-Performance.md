# Nell at the inquest

The [revised performance and live rig](Nell-Live.md) build on this earlier study. The new rig uses one movable target for both eyes.

[Eight seconds with sound](../Previews/Nell-Inquest.mp4) · [Still](../Previews/Nell-Inquest.png) · [Editable shot](Nell-Inquest.blend) · [Studio rig](Nell-Rig.blend)

Nell has already told the coroner she heard nothing. The latch catches. She turns in time to see someone leaving. She can get the apology out while she still has their eye. She has to look away to say what she knew.

> Forgive me. I knew he was breathing.

Watch the [silent take](../Previews/Nell-Acting.mp4) first if you want to judge how much the motion carries. It uses a separate action and a stationary camera. The inquest uses a slow camera move, narrow focus, rain behind the canopy, a passing light and a temporary synthetic voice. It is a Blender performance study. The [Unreal study](../Previews/Nell-Expression.mp4) runs the game's facial controls. The spoken scene has yet to be staged in the game.

## Timing the thought

| Shot time | Direction | What to inspect |
| --- | --- | --- |
| 0.00–1.65 s | Hear the latch on the right at 0.62 s. | Eyes pick up the source. The head turns through a blink. The ribs and the two shoulders arrive at different times. The hair ends travel after their roots. |
| 1.65–2.75 s | Try the apology. | Hold the addressee through the vowel. Watch the lower lip approach the upper teeth for F and V, then both lips come together for M. |
| 2.75–4.05 s | Almost leave it there. | The eyes fall away, lids close and reopen unevenly, shoulders take another breath. Avoid returning the brows or the corners of the mouth to rest. |
| 4.05–6.42 s | Admit what she knew. | The chin carries the phrase while the lips round for “knew.” The B seals before release. The tongue comes forward for TH. |
| 6.42–8.00 s | Wait for a reply. | Let the breath out, keep tension between the brows and leave a little pressure at the lips as the light passes. |

The [animation source](nell_inquest.py) gives each phrase a sustained posture. Smooth overlapping pulses modify it, with separate attack and release times. Gaze changes quickly. The pelvis, spine, neck, clavicles, locks and fabric follow at different rates. The jaw stays in motion under closed lips. When a line feels mechanical, mute the audio, check the eyes and shoulders first, then listen again while watching the mouth.

## Fitting another character

1. **Check the head from three cameras.** Keep the same pose for [front, oblique and profile clay](../Previews/Nell-Jaw-Views.png). Change the underside slope of the jaw separately from its frontal width. Compare the [earlier and revised throat](../Previews/Nell-Throat.png). Follow the cheek into the jaw, the chin into the underside and the nape into the shoulders. Use [the body measurements](Character-Studies.md) and [motion studies](Movement-Studies.md) for the whole pose.
2. **Give rigid parts their own attachment.** Upper teeth follow the skull. A lower dental arch, when added, should follow only the mandible. Check teeth separately from the tongue, the wet lip edge and the dark mouth interior. A common material is no reason to share skinning weights. Verify geometry after the entire modifier stack.
3. **Measure the actual lips.** Sample the two margins across the width of the face. In [nell_tissue.py](nell_tissue.py), SILL and ROOF are Nell's measurements at 1 mm intervals. Resample them for the new sculpt. Separate jaw opening, lower lip roll, corner release, contact and pressure. A pressed lip needs room to bunch the skin beneath it. The [profile comparison](../Previews/Nell-Profile-Breath.png) holds the lens fixed.
4. **Blend partial shapes.** [Articulation](nell_articulation.py) supplies rounding, spreading, lift, vowel opening, lower lip contact with the upper teeth and narrowing for sibilants. Contact suppresses competing opening shapes. [The speaking rig](nell_oral.py) adds a tongue tip and extra support at the lip corners when a seal overlaps a pucker or spread. Try the same controls at lower weights for unspoken reactions.
5. **Follow the globe.** Fit the opening, corners, wet rims and lash roots first. [Nell's lids](nell_blink.py) move over the eye. Each of 162 lashes pivots about its root. Four rim meshes follow their margins. Let the lower lid and nearby tissue trail the upper lid. Ease the eye open after a brief hold. Check [both angles at one-fifth speed](../Previews/Nell-Blink.mp4).
6. **Follow the skin past the feature.** Pull the cheek as the mouth corner turns. Raise the banks of a furrow as its centre compresses. Look for tension around the nostrils, between the brows and under the eyes. Preserve a neutral baseline to isolate these corrections under raking light.

## Dental and lip checks

The earlier studio take let soft facial weights reach the upper teeth. [Compare at half speed](../Previews/Nell-Teeth.mp4) or [inspect three matched frames](../Previews/Nell-Teeth.png). The earlier version is on the left. The right uses the same fast delivery, the revised arch and lip contact. The new eight-second scene has its own performance.

| File | Frames or exported samples | Largest upper vertex displacement in skull space | Largest change in facing sample distance |
| --- | ---: | ---: | ---: |
| [Archived studio take](Previous/First-Dialogue/Nell-Dialogue.blend) | 132 | 1.762051 mm | 0.011879 mm |
| [Corrected studio take](Nell-Dialogue.blend) | 132 | 0.000723 mm | 0.000356 mm |
| [Inquest](Nell-Inquest.blend) | 192 | 0.000839 mm | 0.000356 mm |
| [Unreal head samples](Nell-Expression.blend) | 49 | 0.000121 mm | See cranium check below |

The Blender check follows 2,592 split vertices on six upper teeth, removes the posed head transform, and measures them against the bind pose. It tracks the closest opposing vertex pair chosen at rest for each of five spaces. These figures describe the mesh. Foreshortening, shadow and the lip edge still affect apparent spacing in a picture. For the archived file, use the matching vertex indices from the rebuilt take since the original lacks the dental group.

The Unreal check reads the exported geometry directly. It fits a single rigid transform to the crown and measures the tagged teeth relative to it. The [Blender study of those samples](Nell-Expression.blend) marks each imported pose and interpolates the intervals. The game receives 33 sparse correction fields on three mesh sections in `nell_tissue.orra`. The [cast source](nell_face.py) assigns the upper arch to `skin:root`. The extra oral controls and spoken action belong to the Blender scenes.

The inquest test casts rays through both lip surfaces at the centre and 10 and 18 mm either side. At frames 53–54 and 128–129, the M and B have no opening at those positions at 0.05 mm sampling resolution. Check frames 49, 103 and 136 for release. This measures open space and cannot by itself rule out surface intersections.

## Reference viewing notes

These are selected passages. The times mark where to look when reviewing a new character. The direction and timing choices above are specific to Nell.

| Passage | What to study |
| --- | --- |
| [Pride & Prejudice, the rejection](https://www.youtube.com/watch?v=WeCBoYbixEk&t=162s), 2:42–3:02 · [the hand](https://www.youtube.com/watch?v=b2Z_LEa5TsE&t=27s), 0:27–0:35 | Watch the time between hearing something and answering. Then look at how a small physical consequence outlasts contact. For Nell, leave the shoulders and lower lip carrying the reaction after the phrase. |
| [Death Stranding 2](https://www.youtube.com/watch?v=rzDKuOuq6Mg&t=35s), 0:35–0:39 and 0:58–1:00 · [longer selection](https://www.youtube.com/watch?v=Xzz3ggHOXro&t=722s), 12:02–12:26 and 49:30–49:54 | Follow the eye line while the view moves toward profile. Watch the mouth under a change in light, then the difference in settling time between hands and face. |
| [Stellar Blade turn](https://www.youtube.com/watch?v=zDzh0X6IMRE&t=14s), 0:14–0:17 and 6:09–6:12 · [recovery](https://www.youtube.com/watch?v=t8EGEXR3OG8&t=154s), 2:34–2:37 | Watch what continues after the torso turns or the foot braces. Compare the hair near its attachment and at the ends. |
| [MetaHuman example](https://www.youtube.com/watch?v=dZI5OPmsr6k), first two seconds · [Blender character work](https://www.youtube.com/watch?v=giwDDBddWbs&t=235s), 3:55, 13:43 and 15:41 | Compare a sideways look with the shape of the lid, the lip edge, lash attachment and direction of brow hairs. |
| [Marked lips](https://www.youtube.com/watch?v=tQrkz_GnxOk&t=14s), 0:14–0:16 and 0:22–0:24 · [AnimSchool](https://www.youtube.com/watch?v=bMQkeJ1xRfw&t=107s), 1:47–2:53 | Track a point on the lower lip as it rolls. Compare corner travel with the central lip. Test an opening jaw behind closed lips. |
| [Blink timing](https://www.youtube.com/watch?v=u0l6ulQxQKc&t=163s), 2:43–4:49 and 4:58–7:20 · [Facial animation tips](https://www.youtube.com/watch?v=UIlRWYA9nPs&t=59s), 0:59 and 6:07–7:18 | Compare lid closing and reopening times. Look for the high point of the upper lid as the pupil moves. Check brow pressure and cheek support a few frames later. |
| [Facial animation workflow](https://www.youtube.com/watch?v=kVEF9RrmNEQ&t=315s), 5:15–7:19 · [Animation workshop](https://www.youtube.com/watch?v=BBJ24kOttTU&t=401s), 2:14, 5:08 and 6:41–8:25 | Overlap round and spread shapes. Keep the main expression through the line, vary the inner brow separately from its tail, and give M, B and P a readable seal. |
| [Faceit example](https://www.youtube.com/watch?v=-MEglong_co&t=65s), 1:05–1:23 and 2:25–4:09 · [Flexpressions](https://www.youtube.com/watch?v=gh6WbaYzwFc&t=17s), 0:17–0:25 | Verify landmarks and tooth groups before baking. Isolate the compression shapes that accompany a larger action. Nell uses custom Blender controls. |
| [Reaction](https://www.youtube.com/watch?v=sJSze4FI-F8&t=79s), 1:19–1:22 · [Brow movement](https://www.youtube.com/watch?v=pJMgNLWgHBs&t=47s), 0:47–0:49 · [Mouth movement](https://www.youtube.com/watch?v=ub7jafoQZcc&t=41s), 0:41–0:45 | Review once with the sound off. Mark where attention changes and where the brow gathers. Compare those times to the onset of speech. |

For an observation vocabulary see the [Facial Action Coding System overview](https://www.cs.cmu.edu/~face/facs.htm). Label what moves before deciding what emotion to play.

## Editing and rebuilding

Select **Nell | Face controls** in the shot and open Object Properties → Custom Properties. The face action is **Nell · The unsaid part**. The 37-bone body action is **Nell · Last train**. The face rig has 30 bones. Both actions are keyed every frame. Edit broad arcs with proportional editing, or change the timing functions and rebuild. The sound strip is packed and the timeline uses audio sync.

Run from the project root with Blender, FFmpeg and FFprobe installed. These commands regenerate the named studies. Save a separate copy of any manual edits first.

```sh
blender=/Applications/Blender.app/Contents/MacOS/Blender
"$blender" -b Art/Nell-Figure.blend --python-exit-code 1 -P Art/nell_body_rig.py
python3 Tools/nell-inquest-audio.py
bash Tools/render-nell-inquest.sh
bash Tools/render-nell-dialogue.sh
bash Tools/render-nell-acting.sh
"$blender" -b Art/Nell-Rig.blend --python-exit-code 1 -P Art/check_nell_expression.py
"$blender" -b Art/Nell-Inquest.blend --python-exit-code 1 -P Art/check_nell_expression.py
"$blender" -b Art/Nell-Inquest.blend --python-exit-code 1 -P Art/check_nell_arch.py
"$blender" -b Art/Nell-Dialogue.blend --python-exit-code 1 -P Art/check_nell_arch.py
"$blender" -b Art/Nell-Dialogue.blend --python-exit-code 1 -P Art/check_nell_arch.py -- --compare
bash Tools/motion-mac.sh --face
"$blender" -b --factory-startup --python-exit-code 1 -P Art/check_nell_ue_arch.py
"$blender" -b --factory-startup --python-exit-code 1 -P Art/nell_performance.py -- --still 77
```

## Recorded timing and sound

The performance uses original keyframes and relative movement estimated from two [CREMA-D excerpts](Anatomy/Timing/README.md). The source tables and attribution are in that folder. A centred five-sample filter with weights 1, 4, 6, 4, 1 smooths each signal before subtraction of its starting value. The first phrase borrows variation from the fear track. The second uses the sadness track. Small amounts of head rotation, brow movement, cheek and corner motion, upper lip lift and jaw variation sit under the keyed beats. Nell's words, gaze, lip timing and body action were authored separately. No actor performed this exact scene.

The two [guide clips](Foley/Guide) use [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) through [kokoro-onnx](https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0), with 65% bf_emma, 20% bf_lily and 15% af_heart. [The mix](../Tools/nell-inquest-audio.py) starts the clips at samples 79,200 and 194,400 on the 48 kHz clock. It layers rain, a latch, cloth and a passing train, with separate reflections under the roof. See the [city](Foley/City/CREDITS.md) and [contact](Foley/Contacts/CREDITS.md) recordings. Replace the guide with a performed voice and retime the closures against that recording before a final dialogue pass.
