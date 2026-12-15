# Character reference library

Start with the [Night rig and review files](../Nell-Night.md). The studies below separate observations, current implementation, and tests to use when adapting a character.

| Study | Application |
| --- | --- |
| [Rehearsal yard](Yard.md) | Playable course, camera, movement timing and review markers |
| [Muscle rig](MuscleRig.md) · [Limb recruitment](LimbRecruitment.md) | Blender attachments, playable trunk moments and surface responses |
| [Thorax and scapula](TrunkLayers.md) · [Arm](UpperLayers.md) · [Leg](LowerLayers.md) | Tissue placement, volume budgets, joint attachments and motion checks |
| [Hip fascia](HipFascia.md) · [Face](FaceLayers.md) · [Distal anatomy](DistalLayers.md) | Companion rig layers, attachment conventions and limitations |
| [Trunk and shoulder research](Trunk.md) · [Blender pose controls](YardBlender.md) | Independent pelvis, lumbar spine, ribs, sternum and shoulder motion |
| [Whole-body response](Response.md) | Muscle recruitment, jump phases, first-step preparation and impact |
| [Locomotion](Locomotion.md) · [Gamma Studio study](GammaMovement.md) | Measured cadence, direction changes and recovery |
| [Skirt under load](YardCloth.md) | Moisture, air drag, contact and resistance to movement |
| [Effort, breath and balance](Mechanics.md) | Timed film and performance references, [Nell’s attachment coordinates](Nell.json) and spine transfer |
| [Facial anatomy](Face.md) | Fixation, lip closure, facial deformation and skin detail |
| [Lip motion](Lips.md) | Shaping the lip pads, pressure, stretch, fine creases and moisture |
| [Hands and leather](Hands.md) | Proportion, joint control, folded edges and contact sampling |
| [Idle performance](Idle.md) | Watching, listening, weight transfer, silhouette tests and reference timings |
| [Upper body](UpperBody.md) | Rib expansion, clavicles and arm follow-through |
| [Lower body](LowerBody.md) | Foot support, loads and leg motion |
| [Hair](Hair.md) | Root fit, free fibres and limitations of the dry groom |

## Nell’s facial topology

NellCage.json contains the head and upper neck of the MakeHuman hm08 mesh with the adult female morph applied. The coordinates are in millimetres and use X forward and Z up. The source files identify the mesh and morph as CC0. The two SHA-256 hashes in the JSON follow the order below.

- [Base topology](https://github.com/makehumancommunity/makehuman/blob/master/makehuman/data/3dobjs/base.obj) by Data Collection AB, Joel Palmius and Jonas Hauquier.
- [Adult female shape](https://github.com/makehumancommunity/makehuman/blob/master/makehuman/data/targets/macrodetails/caucasian-female-young.target) originally by Manuel Bastioni and released by the same team.

The custom shapes, eyes, lashes, brows, complexion coordinates, groom and expressions live separately in the Nell generators and Unreal runtime.

## Shape checks

[OpenStax’s lateral skull study](https://openstax.org/books/anatomy-and-physiology-2e/pages/7-2-the-skull) shows the frontal, parietal, temporal and occipital bones around the ear canal. The mastoid process sits just behind and below the ear. The visible profile includes scalp and the muscles at the nape.

For a soft-tissue comparison I inspected sections of the small and medium surfaces in the [NIOSH anthropometric data and digital headforms](https://data.cdc.gov/National-Institute-for-Occupational-Safety-and-Hea/NIOSH-Anthropometric-Data-and-ISO-Digital-Headform/c2hx-eeis). The [study methods](https://archive.cdc.gov/www_cdc_gov/niosh/npptl/topics/respirators/headforms/default.html) describe the averaged scans. Those surfaces served as dimensional references. Nell keeps her own face, ears, skull and neck topology.

The 1,454 female records in the study give median head length and breadth of 187 and 147 mm. Nell’s approximate dimensions from the [orthographic study](../nell_ortho.py) are 180 and 145 mm. I chose a compact profile to fit the illustration. The length measurement starts at brow level and excludes the nose. The breadth measurement excludes the ears. These mesh checks only approximate the survey landmarks.

## Jaw and nape

The [jaw comparison](../../Previews/Previous/Nell-Temple/Compare-Jaw.png) and [rear comparison](../../Previews/Previous/Nell-Temple/Compare-Nape.png) document an intermediate pass before the neck was shortened. The table compares the earlier mesh with the current rest mesh. All dimensions are in millimetres. For these landmarks, source Z equals standing Z plus 32 mm.

| Rest section | X | Z | Earlier width | Revised width |
| --- | ---: | ---: | ---: | ---: |
| Cheek | 30 | 1554 | 119.63 | 119.63 |
| Lower jaw | 31 | 1510 | 97.81 | 88.95 |
| Chin | 65 | 1496 | 62.10 | 52.28 |
| Back of neck | −32 | 1480 | 72.63 | 71.16 |

At Z = 1499 the centre of the chin stays at X = 88.82 mm. The [level portrait](../../Previews/Nell-Level.png) and [corresponding clay view](../../Previews/Nell-Front.png) use one camera aligned with the two eye centres in the Unreal pose.

## Checking the neck

The [long neck](../../Previews/Previous/Nell-Column/Nell-Sculpt-Foundation.png) widened twice. A [closer crop](../../Previews/Previous/Nell-Taper/Nell-Sculpt-Foundation.png) made it difficult to judge the neck against the shoulders. [Widening the shoulders](../../Previews/Previous/Nell-Wide/Nell-Sculpt-Shoulders.png) left square ends. The [current shoulder study](../../Previews/Nell-Sculpt-Shoulders.png) has a 350.67 mm outer span, rounded deltoids and a continuous slope. Check the [front](../../Previews/Nell-Sculpt-Foundation.png) and [back](../../Previews/Nell-Sculpt-Foundation-Rear.png) before fitting sleeves.

The [section check](../check_nell_neck.py) samples 22 standing heights at 2 mm intervals from Z = 1446 down to 1404. The maximum transverse span widens from 72.91 to 180.13 mm with no reversal. Across these sections, the mesh inside the coat and the exposed study differ in span by at most 0.020 mm. Inspect the silhouette as well. The numbers alone cannot detect a visible change in slope.

The [rotatable shoulder study](../../Previews/Nell-Shoulders.usdz) ends at the upper chest. The clothed figure stops the underlying neck inside the garment so the extra shoulder geometry stays clear of the moving sleeves. See the [waist portrait](../../Previews/Nell-Waist.png) and [matched clay](../../Previews/Nell-Waist-Clay.png) for the fit of the coat.

Run Blender in background mode with `-P Art/nell_ortho.py` from the project root. Append `-- --bust` to export the [neutral Quick Look bust](../../Previews/Nell-Bust.usdz) with the same collar and shoulders. Inspect [the side view](../../Previews/Nell-Sculpt-Shoulder.png), [the collar from behind](../../Previews/Nell-Sculpt-Collar.png) and [the uncovered nape](../../Previews/Nell-Sculpt-Occiput.png). Compare the [posed profile](../../Previews/Nell-Profile.png) for twisting at the collar. Orthographic views show the neutral mesh. The posed profile comes from the Unreal capture.
