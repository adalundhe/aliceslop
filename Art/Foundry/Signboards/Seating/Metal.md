# Long raised inscriptions

Run `python3 -B inscription.py ..` from this directory to check the metal seats against the current board and writing code.

The original cap repair required the first failing triangle to have a usable neighbour on the first attempt. Both 290 × 48 cm fascias violate this assumption. In one CLOCK MAKERS letter a rear triangle had signed doubled area −1.35 × 10⁻⁸ cm², becoming +2.37 × 10⁻⁷ at float32. Another on the same board changed from −7.29 × 10⁻⁷ to +1.62 × 10⁻⁵. An absolute threshold misses long nearly collinear runs with a third vertex barely off the diagonal. [Shewchuk's orientation notes](https://www.cs.cmu.edu/~quake/robust.html) explain the determinant sign failure. Here stored coordinates themselves change, so more precise predicates on the drawing alone cannot solve it.

The new test checks both coordinate sets against the backing's existing solid threshold and an altitude margin proportional to the coordinate range of the letter. The extra margin of 2⁻²² times that range and the 10⁻⁶ cm lower bound are authoring choices. Only accepted flips between triangles sharing an interior edge can propagate. Every one replaces at least one failing triangle with two sound triangles. No movement, deletion, serration, counters filled or tolerance relaxation. A collapse with no admissible diagonal still raises.

| Commission | Bodies | Counters | Supports | Body and support triangles |
|---|---:|---:|---:|---:|
| 1607 LetterRail | 33 | 9 | 66 | 18402 |
| 1616 Italianate | 24 | 9 | 48 | 13770 |
| 719 CountingHouse | 26 | 10 | 52 | 12244 |
| 718 Arcade | 21 | 7 | 41 | 7844 |
| 748 LetterRail | 15 | 6 | 30 | 7454 |
| 587 Italianate | 35 | 9 | 70 | 15414 |

All six passed ordinary Python on the supplied Sign104 snapshot, including the backing agent's solid check, support and seat tests and independent signed cap areas against the actual front and back ring groups, again after float32 conversion. The first two show clearances of 2.66–3.12 and 2.66–3.75 mm above two real planks. Opposing pins span at least 83% of each applicable letter's longest axis. The proof rejects a gap above 1.125 pin diameters on these six samples. That ratio describes this sample and does not constrain other commissioned fits. No new gap or fit rules. The caller selects the final surface stock. No Maya, renderer or world timing ran here.

