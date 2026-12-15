# Spinal support, effort and breath

Start with the task. Nell can look around while her weight is still traveling, listen without moving her shoulders, or hold herself rigid and spend effort doing it. Choose what needs to stay steady first. Then follow the motion from the points of support to the eyes and hands.

## Timing references

These are visual observations. The performances give us sequences to try. All timing and amplitudes in the rig are authored.

| Reference | What to watch | Posing cue |
| --- | --- | --- |
| [Walking conversation](https://www.youtube.com/watch?v=b2Z_LEa5TsE&t=20s) | The woman in green is in profile at 20.44 s. Her gaze turns at 21.07 s. She tilts while still moving. The shoulders follow at 21.4–22.4 s, the arm continues and her chin lowers at 22.92 s. | Let the eyes find someone before the chest commits. Release the tilt as the shoulders catch up. |
| [Listening and speaking](https://www.youtube.com/watch?v=WeCBoYbixEk&t=170s) | She listens almost still at 170.75–172 s. Speech begins around 173.25 s. The tilt becomes clear with a lift of the jaw around 175.75 s. | A change of thought can arrive several words into a line. |
| [Actor and game performance](https://www.youtube.com/shorts/vsKGDk_LN2k) | At 15.3–17.24 s and 17.88–19.17 s the performer inclines the head toward a raised, braced shoulder. | Keep the support and let the neck close the remaining distance. |
| [Coming to a stop](https://www.youtube.com/watch?v=Xbtbt5t_NUU&t=32s) | At 32.57–34.33 s the free hand swings past the last foot plant. | Give the free arm time to settle. Check the hand touching the sash separately. |

## How Nell carries a turn

**Alignment.** In profile, watch the pelvis, lumbar curve, rib cage and head together. [A model of standing alignment](https://pmc.ncbi.nlm.nih.gov/articles/PMC3431452/) compares how pelvic tilt and lumbar curvature can compensate for a change higher up. Fit each character’s initial curves from their own standing reference. The [Blender rig](../nell_spine.py) has five lumbar and twelve thoracic links. In Night, [Waist offset, Rib balance and Back curve](../nell_balance.py) distribute rotations along these links while preserving segment lengths. The waist can bow inside the line from pelvis to sternum while the ribs travel across it.

**Support.** [Thoracolumbar modeling](https://pmc.ncbi.nlm.nih.gov/articles/PMC5101035/) informed the choice to measure lever arms. [Nell’s profile](Nell.json) defines five paired pulls. Try left internal and right external oblique together to turn the ribs left. Use Flank to shorten one side, Erector for extension and Multifidus for shorter spans. [Preactivation can reduce displacement under load](https://pubmed.ncbi.nlm.nih.gov/11458151/). In the rig, Brace and simultaneous effort attenuate the rotation from these pulls. The animator can still pose the bones independently.

**Neck and surface.** [Cervical measurements](https://pubmed.ncbi.nlm.nih.gov/16418633/) show opposite directions of coupled rotation in the upper neck and much of the lower neck during lateral bending. Side bend distributes this counterturn through seven cervical links and a skull support. Positive bends toward Nell’s right. [Attachment distances](../humanoid_pull.py) drive bounded widening and lengthwise gathering on the [neck and fitted panels](../nell_tilt.py). The underlying long pulls use straight spans. The rig approximates volume change and omits tissue sliding across deep anatomical structures.

## Recovery and dialogue

[Maintaining force costs energy](https://pubmed.ncbi.nlm.nih.gov/11788378/) even when a joint is still. [Shifting weight](https://pmc.ncbi.nlm.nih.gov/articles/PMC7619477/) can redistribute the load while increasing total expenditure. Give Nell a preferred support leg and a little drift. Allow her to stay there.

[Effort](../humanoid_effort.py) accepts tension, shortening or braking, stepping and resistance near the limits of combined motion. A fast response and a slower residual demand drive breathing rate and depth differently, informed by [exercise breathing measurements](https://pubmed.ncbi.nlm.nih.gov/30393984/). These are normalized animation signals. No oxygen consumption, joint forces or fatigue thresholds are calculated.

- [Standing](../nell_rest.py) uses this model during recovery and blends into two unequal authored breaths by frame 97. Frames 97–288 loop at 24 fps. Frame 289 repeats 97. The recovery record contains readouts.
- [Conversation research](https://pmc.ncbi.nlm.nih.gov/articles/PMC4240966/) connects breathing to taking a turn in dialogue. Mark the intake against the recording. The current dialogue uses authored breath curves. The portable model also accepts voice and hold inputs for future actions.

## Transfer to another rig

Fit ordered joint centres and paired attachment points in millimetres, with axes forward, anatomical left and up. Recompute [small-angle responses](../humanoid_axial.py) from the bind geometry. Tune compliance and gain for the new proportions. Convert points to armature metres before installing Blender attachments. Adjust the character-specific masks, [garment weights](../nell_trunk_skin.py) and [arm support](UpperBody.md). Carry one effort state across action changes.

Run [the portable checks](../check_humanoid.py) and inspect the [orthographic views](../nell_spine_views.py). The rose line marks the opening pose. Verify contact, gaze and silhouette through a turn, a hold and a release. The displayed lines locate rig pivots. They cannot establish anatomical accuracy on their own.
