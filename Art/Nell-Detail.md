# Nell · Skin during dialogue

[The eight-second take](../Previews/Nell-Detail.mp4) · [Earlier take on the left, revision on the right](../Previews/Nell-Detail-Comparison.mp4) · [Skull space study](../Previews/Nell-Grid.mp4) · [Four pairs of close-ups](../Previews/Nell-Folds.png)

The performance is the [same admission](Nell-Live.md). Nell catches the listener’s eye, attempts an apology, swallows and says what she knew. The goal was to make the effort of holding back visible in the skin. The camera, light animation, head turn, eye targets, breathing, blink timing, jaw action and synthetic guide voice carry over from the earlier take.

![Earlier at left and revised at right. Inner brow lift, brow contraction, upper lip coverage.](../Previews/Nell-Detail-Comparison.png)

## What to watch

Times refer to the original clips. The small features in the compressed film and game footage are easiest to judge by following a highlight or the edge of a shadow through a short sequence. Use the close-up rig demonstration for finer surface detail. The larger anatomical studies below inform direction and coupling. The amount of movement is an artistic decision for Nell.

| Reference passage | Observations | Choice for Nell |
| --- | --- | --- |
| [Pride & Prejudice, 3:18.8–3:21.3](https://www.youtube.com/watch?v=WeCBoYbixEk&t=198s) | Elizabeth’s teeth become visible as the lip spreads, then less exposed while her eyes remain intent. Across the cut, Darcy’s mouth narrows quickly after a broader flash of teeth. | Look at the edges of the opening as well as its height. Keep tooth positions fixed. Ease the upper margin down slightly through small sounds. |
| [Same exchange, 3:33.9–3:38.4](https://www.youtube.com/watch?v=WeCBoYbixEk&t=214s) | Teeth are prominent, covered, then visible again in less than two seconds. The area beside the nose changes shape with the upper lip. The brow carries the thought through several mouth changes. | Give lip lift a short upper cheek fold. Avoid making a deep line down to the mouth on every syllable. This is a much stronger delivery than Nell’s. |
| [Death Stranding 2, 12:15.8–12:17.2](https://www.youtube.com/watch?v=Xzz3ggHOXro&t=735s) | The listener registers the line with very little mouth motion. The side light separates the lower eyelid from the cheek. | Hold Nell’s mouth quiet at the end. Let the lid and cheek gather while she waits for the response. |
| [Death Stranding 2, 24:55.6–24:59.8](https://www.youtube.com/watch?v=Xzz3ggHOXro&t=1495s) | During the exchange the listener’s lips part, the mouth corners rise and the cheek pushes up under the eye. A broader band of teeth appears later, as the smile opens. | The brief attempt at a smile can engage one cheek more than the other. A downturn should release that fold. |
| [Rafa’s Blender comparison, 0:00–0:01.3](https://www.youtube.com/shorts/y5_LVJAU940) | In the lower view the skin between the brows is bunched at about 0.79 s. Most of the vertical relief has gone by 0.99 s. The mouth stays nearly still. | Keep the central pinch separate from the horizontal folds of a raised brow. Avoid easing every facial control over the same long interval. |
| [Rafa’s grid and wire view, 0:03.9–0:06.5](https://www.youtube.com/shorts/y5_LVJAU940) | The inner brows compress locally. The lid edges travel much farther over the eye than the surrounding cheek moves. The clip shows the result and topology but leaves the internal driver maths unspecified. | Review motion in head coordinates using a surface grid. Check a plain blink separately from a sustained squint. |
| [CREMA-D excerpts and credits](Anatomy/Timing/README.md) | In 1003_TAI_SAD_XX, compare the upper lip and cheek near 0.92, 1.32 and 1.72 s. The mouth rounds, spreads, then rounds again. In 1002_IEO_FEA_MD compare 0.79 and 1.79 s. The mouth closes while the eyes remain engaged. | Use these to check transitions. The original [Nell performance](nell_admission.py) already uses small relative changes from these tracks. This revision preserves those keys. |

## Evidence behind the choices

- [The Carnegie Mellon FACS reference](https://www.cs.cmu.edu/~face/facs.htm) distinguishes inner and outer brow raising, lowering, cheek raising, lid tightening, upper lip raising and nasolabial deepening. This is useful vocabulary for separating controls. It does not specify a character’s performance.
- [Kwon and colleagues’ study of forehead displacement](https://pmc.ncbi.nlm.nih.gov/articles/PMC10307676/) shows how much the direction and extent of movement varied across individuals during maximal brow raises. This prompted a short, asymmetrical response low on Nell’s forehead. [A study of associated facial movements](https://pmc.ncbi.nlm.nih.gov/articles/PMC6002558/) also reports stronger movement at the lower lid on the side of a raised mouth corner. Nell’s response is lightly coupled on that side.
- [Research on conversational facial signals](https://www.mdpi.com/2076-3425/11/8/1017) looks at onsets relative to speech. Check what happens while the other person is still speaking. Keep anticipation and release separate from the phonemes. [Video analysis of tooth display in speech](https://pubmed.ncbi.nlm.nih.gov/23142950/) documents individual variation. The amount of coverage here was chosen for this particular take.
- [Disney Research on dynamic wrinkles](https://studios.disneyresearch.com/2024/04/26/fast-dynamic-facial-wrinkles/) describes changes in wrinkle shape under directional compression and stretch. [Gotardo et al., figures 8–11](https://la.disneyresearch.com/wp-content/uploads/Practical-Dynamic-Facial-Appearance-Modeling-and-Acquisition-Paper1.pdf#page=9) separate colour, reflectance and surface relief. The example of a shallow scar is especially relevant to the mark above Nell’s brow.
- [The facial animation team on inFAMOUS Second Son](https://www.fxguide.com/fxfeatured/facing-second-son/) describes mapping local stretch and compression to surface detail. Nell uses regional expression controls as a proxy for strain. She does not measure triangle deformation at runtime or simulate tissue mechanics.

## Directing the rig

[Open Nell Rig.command](../Open%20Nell%20Rig.command) now loads [Quiet](Nell-Quiet.md). For the earlier Detail files, open them directly and run the embedded sidebar to use **N → Nell**. The [unkeyed rig](Nell-Detail-Live.blend) and [editable shot](Nell-Detail.blend) have native Blender drivers. The embedded [sidebar](nell_controls.py) is optional. In either file the same controls live in the custom properties on `Nell | Face controls`. The shared [pose and follow-through instructions](Nell-Live.md#try-the-rig) still apply.

Start by posing the face. The new controls adjust how strongly the skin responds to that pose. Each side has a separate gain in **Skin**. Zero restores the earlier response in that region. The default is 0.88, leaving some headroom. L and R follow Nell’s anatomy.

| Control | Drives it | Check in the take |
| --- | --- | --- |
| Forehead gather | Inner brow, brow and outer brow lift | Frames 105–107. The low arcs appear while she looks up. |
| Bridge gather | Knit and the upper nose | Frames 72–77. The inner brows come together during the swallow while the raised-brow arcs disappear. |
| Lid fold | Sustained lid tension, cheek and positive corner movement | Frames 155–156. The lower lid tightens after speech. The initial blink alone leaves the new folds quiet. |
| Cheek roll | Muzzle movement, lift, raised corner, smile and nose compression, eased by rounding | Frames 41–47. Nell’s left side works harder. A downturned corner alone leaves the fold relaxed. |
| Lip coverage, under **Lips** | Jaw opening, vowels, spread, labiodentals and the existing seal | Frames 40–41, 51, 58 and 135–136. Default 0.47. Zero gives the previous upper lip. Maximum displacement at this setting is under 0.25 mm vertically in bind space. |

## How it is built

[The detail builder](nell_detail.py) works on a copy of either original Blender file. The broader banks of a fold are local shape keys on the skinned surface. The finer grooves are two packed, four-channel height maps registered to a separate bind chart. The same eased controls drive the broad shapes and the material. The original pores remain connected beneath the bump layer. The small forehead mark used to sit on a separate raised strip. Its replacement is bound to the moving skin with a shallow profile and muted pigment.

The [grid movie](../Previews/Nell-Grid.mp4) disables the body deformation stage and uses a fixed front camera in the head’s coordinate frame. Its lines are spaced at 5 mm on a planar chart in the original sculpt. They show projected movement of the skin. They are not the mesh edges, geodesic distances or measured tissue stresses. The eyes retain their animated rotations relative to the head. This diagnostic uses simplified shading.

## Repeating the checks

Both the original and revised shots use 192 frames at 24 fps. With the lip control off and on, [the visibility test](check_nell_visibility.py) casts the same camera rays through a skull-fixed plane at the upper incisors. First hits on those teeth went from 59,819 to 53,365 across the shot, about 10.8% fewer. Frames with a labiodental control above 0.45 went from 8,855 to 8,332, about 5.9% fewer. This estimates visual coverage in this camera. It measures neither tooth length nor a universal speech target.

All five sampled points closed on M and B at frames 53–54 and 128–129. Upper-arch movement relative to the skull stayed below 0.002 mm. The [skin tests](check_nell_detail.py) check that every shape and material input agree on every frame. They also test each side in isolation, a blink, a downturned corner and lip closure. Play the shot at normal speed to judge the acting.

Run from the project root on the Metal render machine. The first three commands rebuild the derivative files and previews. Save personal edits under separate names first.

```bash
bash Tools/render-nell-detail.sh
bash Tools/nell-detail-grid.sh
bash Tools/nell-fold-studies.sh
blender_bin=/Applications/Blender.app/Contents/MacOS/Blender
for check in check_nell_live check_nell_detail
do
    "$blender_bin" -b Art/Nell-Detail-Live.blend --disable-autoexec --python-exit-code 1 -P "Art/$check.py" || exit 1
done
for check in check_nell_detail check_nell_expression check_nell_arch check_nell_visibility check_nell_load
do
    "$blender_bin" -b Art/Nell-Detail.blend --disable-autoexec --python-exit-code 1 -P "Art/$check.py" || exit 1
done
```
