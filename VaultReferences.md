# Nell’s rail vaults

The playable Yard and the four filmed approaches use the same rail probe, movement solver, Blender limb geometry and hand controls. In the Yard, approach the timber rail straight ahead and press Space near the lip. Y stows or draws the carried item on the right. P reserves or frees the left palm. The planner checks current hand availability at commitment.

## What to watch

| Start in [the rail study](Previews/Nell-Yard-Context.mp4) | Situation | Visible check |
| --- | --- | --- |
| 0 s | Both palms available, first square approach | Left hand lands first. The right arm balances as the legs pass to the right. |
| 3.5 s | Only right palm available | The right arm supports the pass. The hips, counterarm and boots exchange roles. |
| 7 s | Both hands available after three free single supports | The two wrists take weight together. The knees fold between them, followed by a short flight and a staggered landing. |
| 10.5 s | Wet rail approach, only left palm available | More cautious transfer with a foot on top. Compare the exit distance with the dry passes. |

The third take seeds the previous three clearances at its cut. The fourth starts with an explicitly wet surface and clothing. These are test conditions. The live game counts successful landings and reads its actual surface and fabric state. The three-pass interval is an animation choice. It changes the ranking only when a two-hand transfer fits. A narrow lane can require both hands earlier. A strong lateral approach can change the supporting hand. Neither a cancelled attempt nor a preview advances the count.

## Movement references

| Observation | Application to Nell |
| --- | --- |
| [American Parkour’s speed vault](https://americanparkour.com/resources/speed-vault-tutorial/) connects the final stride, supporting hand and continuing run. [Masaryk University’s comparison of three vaults](https://is.muni.cz/th/seegh/) distinguishes the fast, flatter trajectory from the longer hand contact in a speed-step. | Keep the sweep low. Determine the lateral swing from the planted side and retain forward motion through release. Compare left and right with the same rail and approach speed. |
| [American Parkour’s kong vault example](https://americanparkour.com/resources/kong-vault/) shows a split-foot takeoff. [The inverse dynamics study](https://www.tandfonline.com/doi/full/10.1080/10255842.2020.1714932) separates simultaneous foot and hand support from hands-only contact. | Give the two palms overlapping load windows. Draw the heels in before the knees cross the near edge. Check both boots and the skirt against the obstacle in every rendered frame. |
| [The Grand Jeté, Entrelacé and Ballonné landing study](https://pubmed.ncbi.nlm.nih.gov/32022809/) measured hip, knee and ankle loading in three dancers. | Watch the receiving leg from initial contact through compression and recovery. The pose should absorb travel through several joints while the upper body continues moving. This small study informs timing qualitatively. |
| [Ubisoft’s Assassin’s Creed Shadows overview](https://www.ubisoft.com/en-gb/game/assassins-creed/news/4TA6gKaTvtOC1mOjZIxCZd/assassins-creed-shadows-parkour-system-overview) shows how direction and sprint input change the passage over a railing. [Epic’s Game Animation Sample](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine) demonstrates a playable obstacle course and traversal blending. | Resolve the support from approach velocity, clearance and available hands, commit once, then release into the next stride. The study uses Nell’s own geometry, timing and camera. |

## Anatomy and verification

### Timing study for the new performance

I checked the [earlier LAAS-CNRS observations](Art/Anatomy/Vaults.md) against the decisions below. The timings refer to those researchers’ 25 fps [recordings](https://gepettoweb.laas.fr/parkour/). This pass uses the written frame study and coaching notes. I did not watch a fresh copy of that archive or the linked video tutorials. The percentages are original choreography on Nell’s committed path.

| Action | Reference evidence | Applied timing |
| --- | --- | --- |
| Left and right sweep | In `sv06_PKLP` at 4.68–5.18 s, the knees arrive successively and the trunk turns. One leg has already moved past the rail before the feet reorganize. | The outside knee opens first. The inside foot pushes off as the body banks. Wrist lock runs from 15.6% through 53.6%. The folded legs separate in flight. The supporting-side shin reaches down first. Mirror the support and knee planes together. |
| Double support | In `kv03_PKLP` at 6.52–7.22 s the heels trail before the knees come under the chest. In `kv15_PKLT` at 4.91–5.49 s the shape changes from a compact tuck to extension beyond the rail. | Stagger the last step and reach. Hold both wrists simultaneously from 18.9% through 35.2%. Lift the toes before gathering the heels. The legs travel together until the receiving shin starts to extend. The pelvis recovers before the sternum. |
| Foot-assisted step | [Jesse La Flair’s published description, steps 1–4](https://www.youtube.com/watch?v=6Fl28CLxC-w) and the [London Parkour lesson index at 2:42](https://londonparkour.com/tutorials/step-vault-01/) describe hand-first entry, the opposite foot and continued travel. Only the indexed text was accessible. | Use a diagonal base. Raise the outside boot clear, reach to a point on the top that depends on its measured depth and hold the ankle from 43.5% through 55.2%. Thread the other knee through. On a broad platform gather the boots onto the deck. Check actual tread positions and hand-to-boot timing in the wet pass. |

[Epic’s Motion Warping example](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine) places the initial warp window over hand placement. The [Game Animation Sample guide](https://dev.epicgames.com/documentation/unreal-engine/game-animation-sample-project-in-unreal-engine) describes varying obstacle heights and using `JustTraversed` to select the return to locomotion. These are written animation references. For each approach Nell uses a world-space lip, an independent palm envelope and a receiving heel shared with her next stride. No montage or game animation was copied.

[Grand jeté analysis, figures 2 and 3](https://ojs.ub.uni-konstanz.de/cpa/article/download/1266/1188) separates ankle and knee absorption from the later recovery. The [systematic review of ballet jumps](https://pubmed.ncbi.nlm.nih.gov/34079984/) describes limited evidence for extended initial contact and greater joint excursion. In the Yard this informs the opening shin, raised trailing heel and compression with continued head travel. The first 41 ms retain the leading step. By 258 ms the ongoing gait owns it. The skirt and boots limit the width and extension of the pose.

### Checks still required

The first standalone motion test found an excessive bend while the two legs gathered. After adjusting the heel path I sampled 1,001 normalized times per variant with lightweight arithmetic stand-ins. The free-flight knee controls peaked at 124° in sweep and approximately 131.1° in tuck. The test checked mirrored seat displacement and ankle targets during support. Those checks omit the actual skin, inertial response and collision geometry. Inspect the applied joints, glove, skirt and soles during entry, exit and the first ground step in a fresh capture. Treat the older rail movie as comparison evidence until replaced.

### Contact and surface response

[Wrist, elbow and shoulder load measurements](https://pubmed.ncbi.nlm.nih.gov/2334780/) and [a review of shoulder muscle activity](https://pmc.ncbi.nlm.nih.gov/articles/PMC9121296/) inform the closed-chain support pose. In the Yard, the body moves into reach using Nell’s shoulder, elbow and wrist spans. The clavicle attachment stays on the torso. The elbow keeps some flexion. The existing articulated torso and finger controls supply deformation. This is a kinematic approximation. The solver does not estimate individual muscle forces.

[Fingertip compression research](https://pubmed.ncbi.nlm.nih.gov/16880157/) distinguishes the soft tissue response from the rigid bone and nail. Each wrist’s own loading curve drives the Blender-derived finger spread, extension and knuckle deformation. Check for fingers extending on the balancing arm or snapping closed on release. The contact test measures wrist anchors and boot and skirt clearance. It cannot establish pressure at each finger pad or glove surface.

- Run `Tools/nell-yard-context.sh --context` for four 3.5-second takes at 60 Hz. The capture keeps the previous movie in `Previews/Reviews/Previous`.
- Run `python3 -B Tools/check-nell-vault.py` to inspect the logged support intervals after scene-level floor correction. Each take must have the expected gesture, at least seven consecutive loaded frames, at most one centimetre of planted wrist error and no bracing by a free hand. The fast passes also require measured rail clearance for the boots and skirt.
- The tests in `OrraTraversalTests.inl` include repeated free-hand passes through the gameplay solver. They exercise selection, release and the counter independently of the edited film cuts.
