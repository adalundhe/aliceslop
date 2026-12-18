# Submitted measurements for 07

[Actor comparison](../Passage433/Actor.json) · [Triangle summary](../Passage433/Geometry.json) · [Raw pairs](../Passage433/RunA/Clearance.csv) · [Verification record](../Passage433/Passed.sha256)

## What changed

All 1,146 commands with travel speed above zero matched the old controller in body, palette, blade, shield and digit data. Of the 1,680 commands, 429 changed the right upper arm, forearm and hand. Zero-based command ranges were 0–73, 95–159 and 1390–1679. These cover the 215 changed arm positions presented at F0–36, F47–79 and F695–839. No change in the lower body, each of 22 tread locations per command, eyes, left hand or shield. As before, all sampled tread sites exceeded 1 mm above support in eleven intervals at the brisk pace. Peak height of the nearer tread was 3.63930 cm at command 660.

Only the right shoulder chain opens, peaking at 11.3271 degrees on command 53. Maximum distances from 06 were 5.23 cm at the elbow, 9.68 cm at the wrist and 25.07 cm at the measured blade tip. Shoulder centre stayed within 0.000124 cm. Forearm angle against the middle knuckle changed under 0.00085 degree, and elbow flexion changed under 0.00029 degree. Existing wrist bend is preserved. In particular that comparison cannot establish that the existing bend is desirable.

[Crosscheck.json](Crosscheck.json) records all measured changes. At the early return to standing, the peak single-command wrist translation rose from 3.640 to 3.827 cm at t1410. The corresponding peak tip travel rose from 4.421 to 4.492 cm at t1411. The next segment t1424–1447 reduced the peak second difference of tip position from 1.151 to 0.382 cm. All are raw changes in Nell's facing frame, before screen projection. Inspect F704–706 and F712–724 on both camera sides.

## What cleared

The street observer submitted the fully dressed pose and read back final Metal positions. It checked both directions of each triangle intersection. The 269 tested poses include all 215 changed arm presentations, every pose previously tested on 06, all of F0–79 and all of F695–839. At common positions, 297,573 strictly crossing triangle pairs on 39 old poses reduced to zero. There were zero crossings on the 157 additional poses too. The raw count depends on mesh tessellation. The number of distinct affected poses is more informative.

For every hand or tool feature with a footprint overlapping the gown in forward/up projection, the observer finds how far the feature could move towards Nell's centre before touching the garment. The numbers below are that one-axis margin in cm. A negative number means the item is already on the wrong side. The margin is not a shortest-path 3D distance. Inward/outward shifts of 0.02 cm around each predicted touch produced intersections on one side and no intersections on the other for all 1,757 measured footprints. Entirely disjoint footprints have no finite one-axis margin. The limiting feature often changes between takes.

| Picture | 06 margin | 07 margin | Nearest 07 pair |
| --- | ---: | ---: | --- |
| 0 | −10.19 | 2.36 | Nail and pleat |
| 24 | −10.95 | 2.48 | Guard and skirt |
| 32 | −4.04 | 1.91 | Nail and pleat |
| 33 | Unmeasured | 1.42 | Nail and pleat |
| 91 | 22.04 | 22.04 | Pommel and skirt |
| 164 | 4.15 | 4.15 | Pommel and skirt |
| 365 | 11.55 | 11.55 | Pommel and skirt |
| 705 | −3.43 | 10.10 | Pommel and skirt |
| 712 | 5.28 | 7.77 | Pommel and loop |
| 723 | 0.77 | 7.34 | Guard and pleat |
| 724 | −1.43 | 6.10 | Guard and pleat |
| 839 | −9.39 | 2.20 | Guard and skirt |

The hand and tool footprints at F310, F332, F355, F434 and F448–453 were completely separate from the garment in this projection. Twenty-three of the 269 poses were entirely disjoint.

## Limits and history

Motor and pose hashes differ between versions on all 1,680 commands. They include persistent systems, among them cloth. [SurfaceDelta.json](SurfaceDelta.json) pairs matching Metal vertex identifiers at 46 old and new poses that have identical bone matrices. The 268,529 paired right hand, guard, blade and equipment observations have identical coordinates. Among 205,362 paired garment observations near the wrist, the largest offset was 8.11 mm on a mobile pleat at F40. From F80 through F694 the maximum observed was 3.16 mm on a loop at F332. This check is limited to retained facing-side surface samples. Use the full triangle test for contacts. Within each version, the actual recording must match its own signed loaded commands including all dependent systems.

This measures the right hand, weapon and mount against garment regions. It cannot clear every other costume pair, all 571 unsampled poses or the swept intervals between commands. Live presentation still needs an available unlocked display.

