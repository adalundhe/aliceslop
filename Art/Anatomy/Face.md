# Facial anatomy for a reusable Blender rig

For the current Night implementation, see [Lip motion](Lips.md) and the [spoken close-up](../../Previews/Nell-Night-Lips.mp4).

A character can prepare to say “moon” while the lips are still touching. The corners begin to narrow, the lower lip bears against the upper lip, and the jaw can move behind the seal. How far the lips advance in profile is a separate choice. This is a useful first test of a rig that must handle speech and silent reactions with the same controls.

## What the evidence supports

### Muscle attachments and sliding tissue

- **Mouth corners.** The modiolus is a region of interwoven muscle beside each corner. A [dissection and reconstruction study](https://pubmed.ncbi.nlm.nih.gov/41945314/) identified fibres from orbicularis oris, buccinator, zygomaticus major and the muscles that raise and lower the corner. The detailed reconstruction came from one specimen. Give each corner a distributed attachment. Let an upward and outward pull move the adjacent cheek, taper along the lip and meet resistance from lip closure. A sharp horizontal cleft continuing across the cheek is a reason to inspect the deformation weights.
- **Lip body and chin.** [Upper lip micro-CT](https://pubmed.ncbi.nlm.nih.gov/36161795/) traces fibres from the elevators into the lip. [Mentalis dissections](https://pubmed.ncbi.nlm.nih.gov/23524754/) describe its connection to lower lip support. Try holding the corners nearly still while lifting one side of the upper lip. Then press the lower lip upward and look for a change in the chin pad and the groove beneath the lip.
- **Brow and orbit.** A [review of brow anatomy](https://pubmed.ncbi.nlm.nih.gov/28005653/) describes how the corrugator passes through adjoining muscles to a skin attachment whose extent varies across specimens. [Micro-CT of the lid–cheek junction](https://pubmed.ncbi.nlm.nih.gov/35139056/) shows connective tissue anchoring part of this region to the orbital rim. A brow can gather inward while its tail remains lifted. A rising cheek can crowd the lower lid while the upper lid remains open.
- **Layer mobility.** [Layered dissections, histology and mechanical tests](https://pmc.ncbi.nlm.nih.gov/articles/PMC11195933/) show distributed connective fibres supporting the skin and deeper tissue, with stronger attachments in particular regions. [Measurements on living faces](https://pmc.ncbi.nlm.nih.gov/articles/PMC10004410/) found regional differences in laxity and viscoelastic response. Mark the mobile cheek, firmer attachments and transitions separately. Compare paired regions during a smile and a pucker as in [dynamic 3D measurements of facial strain](https://pubmed.ncbi.nlm.nih.gov/25426394/). The laboratory measurements depend on site, subject and loading method. They supply no universal Blender stiffness value.

### Motion and timing

**Opening the jaw.** [Tracked jaw movements](https://pubmed.ncbi.nlm.nih.gov/8209212/) combine rotation and forward travel at the joints, with substantial variation across people and sides. Use a rigid mandible with an adjustable opening path. Fit the chin point and lower incisors together in profile. Keep each dental arch rigid within its own frame. Large opening studies give limited guidance on the excursion of a quiet syllable.

**Speaking.** In a [lower lip perturbation experiment](https://pubmed.ncbi.nlm.nih.gov/7085994/) the upper lip and jaw helped recover a two-lip closure. In [English and French vowel transitions](https://pmc.ncbi.nlm.nih.gov/articles/PMC3055290/), reduction of the opening between the lips tracked anticipatory rounding more consistently than forward protrusion did. Check the aperture from the front and projection from the side. Let the next vowel affect the approach to a consonant while maintaining the required contact.

**Reacting.** [Recorded smiles](https://pmc.ncbi.nlm.nih.gov/articles/PMC2668537/) differed in onset and release speed between deliberate and spontaneous conditions. Asymmetry alone did not distinguish them reliably. [High-speed blink recordings](https://pubmed.ncbi.nlm.nih.gov/32524240/) found faster closure than reopening and timing differences between voluntary and spontaneous blinks. Match the rise, peak, interruption and release of each movement to a particular performance. Avoid giving every feature the same easing curve or a fixed delay.

**Folding around the eye.** [Photographs of young adults in several expressions](https://pmc.ncbi.nlm.nih.gov/articles/PMC12042157/) show distinct upper, lower, inner and outer wrinkle patterns. Some inner corners show little pattern. Use the same individual at rest, blinking, squinting and smiling to decide where a roll appears. A quick blink need not recruit a full fan of lines at the temple.

### Pigment, pores and light

[Freckle research](https://pubmed.ncbi.nlm.nih.gov/24517859/) distinguishes ephelides from solar lentigines. For a flat freckle, vary pigment locally and carry the mark with the skin. Give a raised lesion its own relief only when the reference warrants it. [Polarized cheek images](https://pubmed.ncbi.nlm.nih.gov/25733918/) show variation in visible pore size, density and coverage. A camera's detection threshold describes that study's sampling. Use close references for each region before choosing pore spacing or depth.

[Layered reflectance measurements](https://www.cs.columbia.edu/cg/hskin/) support separate control over spatially varying absorption and scattering. [Measured microstructure under strain](https://vgl.ict.usc.edu/Research/SkinStretch/) also shows directional changes in reflected highlights. A stretched cheek can look smoother along the pull while the embedded freckles retain their identity. Keep pigmentation, blood colour, surface grain, oil and wet lip reflections independently inspectable.

## Quiet baseline

The [Night scene](../Nell-Night.md) builds on these deformation layers with independent response gains, trims and weather.

This baseline describes the [Quiet Blender scenes](../Nell-Quiet.md). The project uses an original sculpt fitted to the [documented head topology](README.md).

| System | Current behavior and limits |
| --- | --- |
| Jaw and speech | The [face armature](../nell_performance.py) rotates the mandible. The [jaw slide shape](../nell_admission_fit.py) offsets soft tissue. The joint path still needs a separate translation model. [Speech effort](../nell_restraint.py) reduces broad movements while preserving seals. [Corner correction](../nell_soft_mouth.py) tapers the upper and lower lip split into the cheek. |
| Eyes | [Fixation](../nell_fixation.py) aims both pupils at a world point. [Blink shapes](../nell_blink.py) carry the lid edges, wet rims and lash roots. The fit at the corners still deserves inspection during combined gaze and closure. |
| Tissue | [Quiet preparation](../nell_unlined.py) replaces several driven grooves with wider pad motion. [Attached skin](../nell_membrane.py) measures area and four local distances after skinning. It approximates tissue slide and changes in thickness. It has no time history, separate sliding volumes or general collision solver. |
| Surface | [Pigment and detail generation](../nell_dermis.py) separates spots, flush, lip colour and optical response. Quiet uses a rebuilt grain and pore normal. [Local strain](../nell_strain.py) adjusts the surface response by area. Equal-area shear can change directions while leaving this scalar unchanged. |

## Proposed controls and acceptance tests

Fit these per character. Mark the joint centres, tooth edges, lip contact curves, eye centres, lid margins, brow attachment regions and jaw–neck transition in the neutral mesh. Capture a turn with a fixed lens, then orbit around a frozen pose to separate camera perspective from head motion. Compare clay, pigment alone and complete shading under a moving side light.

| Control to develop | Test on a new character |
| --- | --- |
| Jaw glide, aperture and lip projection | Say “me, moon, five” with a quiet and a projected voice. Plot lip gap at the centre and on both sides, forward travel of each lip and motion of both corners. Check both M seals, lower lip contact with upper teeth on F and V, and constant spacing within each arch. Extend [aperture](../check_nell_expression.py) and [dental](../check_nell_arch.py) checks to intermediate samples. |
| Corner lift, lower lip support and cheek resistance | Begin a one-sided smile, interrupt it with a pressed-lip pause, then resume speaking. The mouth should close even if one corner stays raised. Track the chin, both cheek pads and the end of the visible mouth seam. Inspect for a hard crease ending abruptly or a second burst of rounding when controls overlap. |
| Orbital squeeze and lid follow | Hold a near gaze while turning, blink, then squint without shifting fixation. Check each lid against the globe and each lash against its root in profile. Track cheek lift separately from lid closure. Repeat with a distant target. |
| Directional elasticity and recovery | Apply a temporary pull beside a cheek attachment in two directions. Compare local movement, neighbouring movement and return to rest. Add a hold and release at different speeds if a history-dependent solver is introduced. [Contact-induced wrinkling research](https://arxiv.org/abs/2607.04768) offers a simulation reference. |
| Directional grain and moisture | Track a pore and freckle through a cheek stretch under grazing light. Rotate the light with the pose frozen. Pigment should stay registered while the glint moves. Check both at dialogue distance and at gameplay resolution for shimmer. |

Rebind after changing topology, scale, first pose or underlying weights. Check for zero added motion in the reference pose, then repeat the [independent pull test](../check_nell_quiet.py). Record the source take, viewing angle, scale, pose and measured excursions with the character. Nell's distances and gain settings belong to her rig.
