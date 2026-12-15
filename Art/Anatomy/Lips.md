# Nell’s lips in motion

[Speech close-up](../../Previews/Nell-Night-Lips.mp4) · [Front and three-quarter views](../../Previews/Nell-Night-Lips.png) · [Earlier and revised at frame 155](../../Previews/Nell-Night-Lip-Fit.png) · [Editable dialogue](../Nell-Night.blend)

Watch the lower lip just before it meets the upper one. A short glint crosses several ridges. At contact the surface gathers beside the glint and the shadow under the upper pad changes shape. The three-second test uses the original guide track and frames 41–112 of the dialogue take. The lens follows the skull so that a turn of the head cannot masquerade as a change in projection.

## Reading the references

The [PixelicaCG Blender study](https://www.youtube.com/watch?v=CTq_Djl38FU) is useful for checking the order of decisions. I sampled the sculpt from the initial sphere through the final views.

| Study | Check on Nell |
| --- | --- |
| [0:24–0:48](https://www.youtube.com/watch?v=CTq_Djl38FU&t=24s) | Establish the opening first. Follow the seam from the darker corners through the centre and check its depth from below. |
| [1:00–1:12](https://www.youtube.com/watch?v=CTq_Djl38FU&t=60s) | Watch how the two peaks sit over one central upper pad. Keep the lower border softer. |
| [1:24–1:36](https://www.youtube.com/watch?v=CTq_Djl38FU&t=84s) | In profile, look for the turn under the upper lip, the lower pad rolling forward, and the shallow hollow above the chin. |
| [1:48–2:36](https://www.youtube.com/watch?v=CTq_Djl38FU&t=108s) | Follow how the surrounding face supports the corners. Nell needs much less inflation than the isolated demonstration. Check the result against the nose and chin in a full portrait. |

I compared six photographed and labelled views. Lighting, pose and makeup differ between them. Use the location and motion of landmarks rather than borrowing a particular person’s proportions.

- In the [freckled frontal portrait](https://www.elle.com/tw/beauty/skin/g45148667/lipcare-3ways/), the centre projects below the two peaks. The highlight breaks across the lower pad. In [Tima Miroshnichenko’s smiling portrait](https://thelekkercompany.com/blogs/personal-care/5-tips-om-van-je-lippenbalsem-verslaving-af-te-komen), the corners draw out and the visible red surface thins near the ends. These are two separate people and expressions.
- The [Grazia close-up](https://www.grazia.it/foto-gallery/rosy-lips-natural-lips) shows small lines that fan diagonally, stop and fork. The [closed-mouth photograph](https://cdn.mos.cms.futurecdn.net/9zDNtMmVxaYBjX2BjJe5s8.jpg) has a distinct central crease and a much softer transition into the chin. Keep some quieter areas between groups of short lines.
- Compare the [labelled upper margin](https://pocketdentistry.com/lip-augmentation-2/) and [paired lower pads](https://seamistmedspa.com/types-of-lips/). Use these illustrations for landmark names. For tissue structure see the [vermilion and mucosal transition](https://pmc.ncbi.nlm.nih.gov/articles/PMC11651870/) and the [upper lip muscle study](https://pubmed.ncbi.nlm.nih.gov/36161795/). The exposed red lip, surrounding facial skin and moist inner return have distinct surfaces.

## Direct the response

Open [the live rig](../../Open%20Nell%20Rig.command). In the 3D Viewport use **N → Nell → Lip tissue**. Use the existing **Lips**, **Mouth corners** and **Speech** controls for the action. Adjust the five response settings separately.

| Control | Starting value | Effect |
| --- | ---: | --- |
| Vermilion profile | 0.94 | Shapes the central pad, upper wings, philtrum, lower pair, corners and hollow together. |
| Upper pad yield | 0.62 | Sets how the upper lip thickens and turns under load. Left and right take their own inputs. |
| Lower pad yield | 0.69 | Controls the two lower pads during pressure, tuck and lateral draw. |
| Lip furrows | 0.89 | Sets the depth of short folds in the mesh. Compare pressure and spread at the same gain. |
| Inner lip moisture | 0.76 | Narrows and brightens the reflection on the moist edge independently of rain. |

## What the rig computes

[The fitting pass](../nell_labial.py) applies a continuous three-dimensional field to both meshes in skull space. Local pad shapes read contact, pressure, rounding, tuck, opening and lateral pull. They leave the narrow contact strip free to close. The [attachment solver](../nell_membrane.py) uses the resting area and neighbouring points to redistribute skin movement, with more mobile thickness over the pads. The [strain pass](../nell_strain.py) measures local triangle area changes after posing.

The final geometry modifier moves vertices along the current normal. Short paths and their branches are defined in material coordinates. They travel with the points, spread during extension, and deepen where neighbouring tissue compresses. The narrow meeting edge stays protected. A matching pass brings 1,554 shared vertices to the deformed facial boundary and shares its normal. The wet margin affects the coat and roughness separately. This is a calibrated approximation of soft tissue. The model does not simulate saliva transport or individual muscle fibres.

[The geometry check](../check_nell_labial.py) toggles relief at the same frame and compares actual vertex displacement with the local strain response. Across eight dialogue poses the largest measured change in relief was 0.093 mm. The shared boundary matched to the precision of the stored coordinates. The [speech checks](../check_nell_expression.py) found no visible opening at five sampled locations on frames 53, 54, 128 and 129. Inspect the whole seam and the silhouette after retargeting.

