# Nell · Directing a look

The launcher now opens the [Quiet revision](Nell-Quiet.md). Both versions share the gaze and posture controls described below. The original files are still linked here.

[Revised take with sound](../Previews/Nell-Admission.mp4) · [Compare takes](../Previews/Nell-Admission-Comparison.mp4) · [Eyes at half speed](../Previews/Nell-Eyeline.mp4) · [Still](../Previews/Nell-Admission.png)

Nell has already lied to the coroner. The latch catches and she sees the person she owes an apology. Can she keep looking at them long enough to tell the truth?

The [editable shot](Nell-Admission.blend) runs for eight seconds at 24 fps. It has a temporary synthetic voice and timeline markers. The comparison places the earlier take on the left and the revision on the right. Both use the same camera move and lens. The revision shifts the framing slightly for the higher crown and changes the eye reflection, fill and skin shading. The silent close-up plays all 192 frames at 12 fps.

## Try the rig

1. On macOS, double-click [Open Nell Rig.command](../Open%20Nell%20Rig.command). Press **N** in the 3D Viewport and select **Nell**. The launcher loads the sidebar for this session. Save a working copy of the [current unkeyed rig](Nell-Quiet-Live.blend) for a new performance.
2. Place **Gaze target** on a visible point of interest in front of Nell. Use the location fields or select the sphere and move it with **G**. Key the target, then change **Face turn**, **Nod** and **Shift** while leaving the target still. Both pupils should keep looking at the same point. Move the camera independently to check the profile.
3. Key the next point of interest. For a quick glance, hold the old location until two or three frames before the new one. Give the neck and torso their own timing. To follow someone walking, animate the target along with them. Keep it within a comfortable range and let her turn for large changes.
4. Use **Key group** for the relevant regions. **L** and **R** follow Nell’s sides. Set lid aperture, lower lid and tension independently of the blink. The four gaze values are driven readouts. Try changing the lower lid with the target held steady before adding brow or mouth motion.
5. Use **Body armature** and **Pose body** for local adjustments. **Shift**, **Yield**, **Inhale**, **Brace** and **Recovery** distribute a pose across multiple bones and shape keys. Shoulder, reach, curl and twist are independent on each side. Check the planted feet when combining large changes.
6. Once the primary motion is keyed, set the scene frame range and choose **Bake follow-through**. This replaces the hair, wind, skirt, earring and neck pull keys in the range. Save any hand edits to those channels in a separate copy first. Bake again after changing the movement. The station shot uses crosswind 0.54, damping 0.94, inertia 1.08 and neck tension 0.35.

Opening either Blender file directly also works. The target and pose drivers use Blender’s native evaluation. Look under **Object Properties → Custom Properties** on `Nell · Posture`, `Nell | Face controls` and `Nell · Performance`. To enable the sidebar and bake operator, run the embedded [nell_controls.py](nell_controls.py) in Blender’s Text Editor once.

![Three poses with a stationary camera and a single fixed gaze target](../Previews/Nell-Control-Focus.png)

[The same poses through the hips](../Previews/Nell-Control-Pose.png) · [Earlier and revised clay, earlier on top](../Previews/Nell-Oval.png)

## Timing and references

In the [Death Stranding 2 reference around 0:35](https://www.youtube.com/watch?v=rzDKuOuq6Mg&t=35s), follow where the eyes are directed as the head and view change. In [Pride & Prejudice around 2:42](https://www.youtube.com/watch?v=WeCBoYbixEk&t=162s), watch the interval between hearing a line and answering it. For a new performance, write down what the character sees and what makes them look away. Block those beats with the audio muted, then check them against the words. More [reference passages and observations](Nell-Performance.md) are in the earlier study.

| Time in the revised shot | Direction |
| --- | --- |
| 0.62–1.35 s | The latch catches. The eyes find the listener over about a tenth of a second. The chin and rib cage keep turning after the eyes arrive. |
| 1.35–2.70 s | Look between the listener’s eyes during “Forgive me.” Hold the gaze through the last sound. |
| 2.70–3.84 s | Break contact, look lower, swallow and draw breath. |
| 3.84–4.45 s | Find the listener’s mouth first. Return to an eye as Nell reaches “knew.” |
| 5.07–6.79 s | Search the other eye, finish “breathing,” then wait for a response before looking down. |

The [shot script](nell_admission.py) mixes small relative variations from two [CREMA-D timing tables with licensing and attribution](Anatomy/Timing/README.md) into the authored poses. No actor performed this line for Nell. The script integrates damped responses at 240 Hz and keys the result at 24 fps. The head, neck, ribs, supporting hip and arms each settle at a different rate.

## Reuse and limits

- [Gaze](nell_fixation.py) measures the pupil locations on the bound eye surfaces and solves each globe against the same world point. Recalibrate the pupil samples and bone pivots for a different eye mesh or atlas. Check the convergence at several depths, including an oblique view. Accurate geometry alone cannot tell us whether the acting is convincing.
- [Facial and skull changes](nell_admission_fit.py) include a higher crown, a refitted hairline and local shapes for lid tension, brow, cheek, nose, jaw, chin, lip edges and throat. [Posture](nell_posture.py) adds coordinated motion over the existing bones. These controls approximate tissue compression and effort. They do not simulate muscle fibres, fascia, friction or fatigue.
- [Hair and costume](nell_load.py) use moving sections and a separate set of 127 free strands with 28 points each. The [bake](nell_controls.py) uses head acceleration, gravity, wind, bending resistance and length constraints. Each earring swings from its own attachment. Face avoidance is approximate. Inspect the hair around the collar and cheeks after strong turns. Individual collisions throughout the groom remain unsolved.
- These files are Blender studies. The Unreal character has its earlier controls.

## Verification and rebuilding

The saved take was checked across 192 frames. On 164 fully open frames the largest computed pupil aim error was under 0.001 mm. The upper teeth moved less than 0.002 mm relative to the skull. Five samples across the lips closed at frames 53–54 and 128–129. Free strand roots stayed fixed and tip excursions ranged from about 14 to 28 mm. These are checks on the evaluated rig in this shot.

Run the checks from the project root with Blender 5.3. The live test keys an unsaved copy and runs two bakes with different wind settings.

```bash
blender_bin=/Applications/Blender.app/Contents/MacOS/Blender
"$blender_bin" -b Art/Nell-Live.blend --disable-autoexec --python-exit-code 1 -P Art/check_nell_live.py
for check in check_nell_load check_nell_arch check_nell_expression
do
    "$blender_bin" -b Art/Nell-Admission.blend --disable-autoexec --python-exit-code 1 -P "Art/$check.py" || exit 1
done
```

[Rebuild the rig and shot](../Tools/render-nell-admission.sh) with `bash Tools/render-nell-admission.sh` on the Metal render machine. This regenerates both Blender files from the earlier inquest and replaces their previews. Preserve edited copies under different filenames. Use `--encode` to reuse existing PNG frames and audio. [Rebuild the pose and clay sheets](../Tools/nell-rig-studies.sh) with `bash Tools/nell-rig-studies.sh`.
