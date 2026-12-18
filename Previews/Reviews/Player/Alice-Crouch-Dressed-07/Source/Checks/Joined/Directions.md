# Side steps, diagonals and backward travel

The forward movie uses its own timing. These seven additional tests measure the whole sword side of the rig through changes of speed in the other bearings. Values run from 04 to 07. A turn adds the shortest rotation between consecutive three-dimensional orientations, including twist. Pitch range measures the difference between the highest and lowest inclination of the blade. Both are in degrees.

The central interval covers simulation ticks 310–387. The longer interval includes entry and release from 250 through 479. The rig runs at 120 Hz. The tick numbers here belong to each direction’s individual run.

| Direction | Central arm turn | Central blade turn | Central pitch range | Full arm turn | Full pitch range |
|---|---:|---:|---:|---:|---:|
| Front left | 153.38° → 35.43° | 123.23° → 32.87° | 46.72° → 6.18° | 327.37° → 148.10° | 46.95° → 30.90° |
| Front right | 112.75° → 30.79° | 95.59° → 28.75° | 37.74° → 6.57° | 237.36° → 116.95° | 37.74° → 29.44° |
| Left | 97.40° → 32.10° | 72.93° → 33.57° | 15.43° → 9.34° | 213.25° → 133.93° | 16.05° → 22.02° |
| Right | 37.39° → 24.27° | 38.52° → 22.48° | 5.97° → 4.75° | 68.44° → 73.99° | 16.50° → 14.88° |
| Back left | 116.09° → 41.06° | 82.67° → 43.70° | 25.96° → 10.96° | 229.10° → 117.12° | 34.11° → 19.01° |
| Back right | 68.99° → 32.83° | 43.73° → 40.38° | 18.77° → 10.28° | 141.05° → 97.82° | 21.80° → 26.63° |
| Back | 74.82° → 26.45° | 57.13° → 33.34° | 24.27° → 10.93° | 146.32° → 88.47° | 28.25° → 31.34° |

In all seven central intervals the upper arm and blade rotate less. The blade also travels through a smaller pitch range. During changes of speed the blade moves through a wider pitch range on the left, backward and back right. On the right the arm turns farther over the full interval, even with the smaller central motion. [The two original records](Control434.json) retain the boundary intervals separately.

I tried [four alternate profiles](Proposals.json) through the same registry. The “lower” test moved the forearm knots by six degrees. It reduced the full pitch range in seven directions, but increased the upper arm rotation in every one. The “out” test changed the shoulder and forearm opening. The “blend” test combined both changes. The “soft” test used smaller offsets. Those three added rotation to the upper arm in six of the seven longer intervals, with mixed results for the blade. I retained 07. [All six sets of results](Results.json) include the original controls. These profiles apply only to crossing steps.

The [73 routes](../Breadth433.json) contain 51,840 simulation steps and 1,140,480 shoe observations. Every crouched route kept the original shoe points. Three upright dodges had 100 slightly different shoe readings in total. Their largest displacement was under 0.000352 cm. Floor contact classifications and [action records](../Outcomes433.json) stayed the same. These data check the controller. Direct dressed inspection and garment clearance measurements cover the forward film.
