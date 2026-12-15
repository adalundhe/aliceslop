# Nell’s exposed facial anatomy

In the [muscle study](../Nell-Muscles.blend), use the **Craniofacial layers** collection and Workbench vertex colours. Hide the paired superficial masseters to see the deeper jaw attachments. Hide the zygomatic and upper lip elevators to inspect the convergence at each corner. Hide both orbicularis oculi layers and the palpebral margin to inspect the globe.

## Fit to Nell

The [generator](../nell_face_anatomy.py) recovers the portrait frame from four Night bind landmarks. The paired lock and temple roots were placed by [the body generator](../nell_body_rig.py) in that frame. The fitting step checks all four positions, applies the [head drop and crown adjustment](../nell.py) once and expresses every point relative to the head bone’s tail. The existing skeletal landmark retains its owner and material. Its new sections leave room for the eyes, maxilla and mandible. The four references measure the frame only. The anatomy follows the head independently of hair motion.

The sculpt uses millimetres, with +X anterior, +Y left and +Z superior. The [face controls](../nell_performance.py) put globe centres 60.904 mm apart. The study keeps the small vertical difference between the eyes, the tilted opening and the [outer sclera correction](../nell_canthi.py). The inner and outer canthi are fitted to the [sculpted lid margins](../nell_face.py). The sampled [upper and lower lip boundaries](../nell_tissue.py) meet at 21 mm on either side. They guide the inner loop, with the [lip pad profile](../nell_labial.py) guiding the next return. The nose tip and ear extents were checked against the [Nell cage](NellCage.json) after applying the facial sculpt. Blade thickness, camber, colour, fibre relief and cartilage contours are artistic estimates. The supplied frontal anatomy illustration guided readability and separation of the layers.

## Anatomical references

| Text and data reviewed | Application and limits |
| --- | --- |
| [Olszewski et al., 3D MRI of lip muscles](https://www.slicer.org/w/img_auth.php/4/45/Olszewski-IJCARS2009.pdf), pp. 350–351, results and figure captions | The authors distinguish superficial lip elevators and depressors from the deeper buccinator and levator anguli oris. The study involved one individual and several boundaries were hard to separate. Nell has a single broad zygomaticus major per side. |
| [Cadaver slices and 3 T versus 7 T MRI](https://pmc.ncbi.nlm.nih.gov/articles/PMC8846390/), Table 1, and [perioral dissection](https://pubmed.ncbi.nlm.nih.gov/16547604/) | The outer muscular loop overlaps the marginal loop. The cheek and jaw sheets converge across a region beside the lip corner. Intersecting volumes stand in for interwoven fibres. The risorius origin is approximate. |
| [Upper facial ultrasound review](https://pmc.ncbi.nlm.nih.gov/articles/PMC8878462/), upper-face table and nasal section, [brow micro-CT](https://academic.oup.com/asj/article/45/3/286/7872172) and [nasal muscle anatomy](https://pmc.ncbi.nlm.nih.gov/articles/PMC9144745/), anatomical section | The frontalis fans upward from the brow. Corrugator starts deep by the medial orbit and rises through the brow, beside the midline procerus. Separate transverse and alar sweeps cross the nasal cartilage. Individual anatomy varies. |
| [Muscles of mastication](https://www.ncbi.nlm.nih.gov/books/NBK541027/) and [external ear anatomy](https://www.ncbi.nlm.nih.gov/books/NBK470359/) | The temporalis narrows beneath the zygomatic arch toward the coronoid process. Two visible masseter sheets group the intermediate fibres with their neighbours. A folded helix surrounds the conchal cup. The auricle is simplified. |

## What to inspect

The layers are rigid anatomical illustrations on the body rig. The original [facial performance](Face.md) remains separate. These shapes have no independent blink, gaze, jaw glide or recruitment, and contribute no muscle mass, force or motion to the Yard. Their dimensions describe this character and illustration. No athlete-specific force or latency is inferred.

From the front, check that both iris margins pass under the lids, that the two lip pads keep a narrow seam and that the forehead stays divided above the glabella. In profile inspect the nose openings, coronoid under the arch, jaw angle and temple. Under head rotation the eye centres and chin should preserve their distance to the skull. A closed mesh check can detect a missing seam or reversed winding. It cannot validate the appearance of overlapping structures.

The Python geometry check found paired edges and positive signed volume on all 61 added meshes. Using the four original bind references and a synthetic rigid head rotation, the two globe centres and three points on the chin, forehead and nose agreed with the original portrait transform within 0.001 mm. Moving one lock reference by 1 mm caused registration to fail. These checks cover the generated geometry before Blender evaluation. Inspect the evaluated head separately.
