# Ashmouth anatomy

This is an original, enlarged supernatural blowfly flight. The [anatomical source](../../orra_ashmouth.py) generates the exact centimetre-space surfaces, attachment coordinates and optional editable Blender inspection scene. The [encounter study](../../../OrraMetal/Atelier/Ashmouth.md) covers staging, reference frames and interaction.

## Observations and decisions

| Inspected text | Use in this design | Limit |
|---|---|---|
| [University of Florida, Lucilia sericata, Adults](https://ask.ifas.ufl.edu/publication/IN903) | Green to copper chitin, darker bristles over the back, paler mouthparts, bare lobes at the wing roots. Preserve differences between dull facial dust, wet eyes, dry hair and worn plates under the same light. | The common adult is on the order of 8–10 mm. Every fly here is enlarged. |
| [Schilstra and van Hateren, 1999, thorax kinematics](https://pure.rug.nl/ws/files/34217020/1999JExpBiolSchilstra.pdf) | A bank precedes a change of direction. The torso rotates in a different rhythm from the course of the centre of mass. Separate initial bank, heading change, braking and return. | Text and figure descriptions for Calliphora vicina. The study's cage and physical scale do not describe this creature. |
| [van Hateren and Schilstra, 1999, head movements](https://research.rug.nl/en/publications/blowfly-flight-and-optic-flow-ii-head-movements-during-flight/) | Counter-roll at the neck steadies the compound eyes during a bank. Every bristle or lens on the head follows the result. | Abstract. The factor used for compensation is an animation choice. |
| [Control of wing kinematics by two steering muscles](https://pubmed.ncbi.nlm.nih.gov/8667294/) | Separate sustained recruitment and a transient steering response, with opposed dorsal and longitudinal deformation. | Tethered blowfly abstract. The game model groups muscles. It reproduces neither firing patterns nor aerodynamic forces. |

No flight footage or force measurements were taken from these studies. The agitation, attack timing and leg folding are artistic choices. The displayed stroke rates are intentionally slow enough for a sampled 60 Hz image. Flight amplitude, fatigue, haltere feedback, body proportions and local compression are fictional. No human anatomy solver runs on an insect.

## Anatomy on the wire

Each of 30 groups has a leader and five followers. Fixed anatomy belongs to the animal regardless of camera distance. A normalised body is about 11.4 cm long. At full size the gameplay factors run from 0.357 to 2.14. The last answer disperses and scales them away together. The authored materials are linear RGB.

| Animals | Triangles | Persistent detail |
|---:|---:|---|
| 3 largest | 60,570 | Convex individual lens caps on both corneas, facial pads, mouth lobes, paired feelers, raised thoracic and abdominal plates, spiracles, a dense bristle field, full vein and margin network, bristled tibiae, five visible tarsal sections and paired terminal hooks. |
| 27 other leaders | 94,716 | Two compound eye domes, ocelli, facial and dorsal structure, a simpler thorax, fewer bristles, three raised veins on each membrane, a calypter and a haltere at each root. The tarsus moves as a single segment. |
| 150 followers | 114,600 | Lower resolution thorax, head, abdomen, two eye domes, two articulated membranes with two raised veins each, two moving halteres, six legs. The small flies omit the fine bristles, raised lens field, calypters and individual tarsal sections. |

The skin solve drives all six legs through a proximal joint, a knee and an ankle. Checking socket coincidences is important because the separate surfaces share a transformed boundary. A span-dependent rotation and trailing-edge bend change the membrane. The inverse-transpose derivative carries its normal through the twist. The veins and marginal hairs are placed on indexed triangles before deformation. The wing material uses backlighting, grazing reflection and a bounded interference tint. The current opaque geometry pass cannot transmit an actual image of the street through a wing. The two corneas have distinct shape, wear and reflection. They counter-roll with the cervical plate, with no independent eyeball rotation.

| Field | Meaning |
|---|---|
| Vertex position W | 50 cuticle, 51 eyes, 52 membrane, 53 vein and bristle, 54 facial dust and paler sockets |
| Normal W | Local roughness before the finish shader |
| Colour W | Signed attachment. Zero for rigid tissue. For wings and halteres the sign chooses the side. For legs the absolute code 1–9 selects row and segment. The vertex pass clears the code before emitting light. |
| UV XY | Membrane span and chord or local part chart |
| UV Z | Integer insect index from 0 to 179 |
| UV W | 0 thorax and halteres, 1 head, 2 wings, 3 legs, 4 abdomen |

The [loader](../../../OrraMetal/AshSurface.hpp) requires the ASH1 header, count, exact byte lengths, checksum and reachable, consistently bound triangles. It validates both eye fields, membranes, veins, halteres, all 18 limb segments and the high-detail corneal populations. It rejects bad input and rolls back the append. There is no built-in substitute. The [sites](../../../OrraMetal/AshSites.h) and [skin](../../../OrraMetal/AshSkin.h) have one definition for Metal and CPU.

## Rebuilding the data

Run the following at the repository root with Python 3.11 or later. The script depends only on the standard library unless a Blender output is requested.

```sh
python3 -B Art/orra_ashmouth.py
```

To inspect the source in Blender, use the shared launcher. Keep the source and socket outputs from this separate inspection in scratch if comparing against the checked files.

```sh
python3 Tools/serial-unreal.py /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --disable-autoexec -t 3 --python-exit-code 1 -P Art/orra_ashmouth.py -- --surface /private/tmp/Flight-check.orra --sites /private/tmp/AshSites-check.h --blend /private/tmp/Ashmouth-source.blend
```

The optional gallery uses native Blender nodes. It separates the animals for inspection at local scale. It is an authoring aid. The runtime consumes the generated ASH1 asset and shared sockets directly. Surface edits must be made in the generator to reach the build.

## Source verification

The revised source creates 182,322 indexed vertices and 269,886 triangles. A source pass found five reversed triangles along torn margins. The revision transports vein sections by minimum rotation across the local tangent and places contacts barycentrically on the emitted membrane. A subsequent full index and normal check found zero unreachable rows, degenerate triangles or opposing mean normals at bind. The smallest triangle area at bind is approximately 0.000660 square centimetres. This result says nothing about clipping in flight.

The generated binary is 14,907,260 bytes. Its CRC32 is `4b3e79ea` for the packed payload. The complete file SHA-256 is `4c76330174c909ecf1ef95efbac6872728d421fe78c1f208aebe23bc3cecd90d`. Record the rendering, departure, timing and omission checks separately in the project log.

