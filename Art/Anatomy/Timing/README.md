# Timing data

Contains information derived from the [CREMA-D database](https://github.com/CheyneyComputerScience/CREMA-D#license) by Cao, Cooper, Keutmann, Gur, Nenkova and Verma (2014), made available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The individual contents are provided under the [Database Contents License 1.0](https://opendatacommons.org/licenses/dbcl/1-0/). The adapted data tables in this folder are offered under the same ODbL.

| Table | Source identifier | Samples |
| --- | --- | ---: |
| [fear.csv](fear.csv) | 1002_IEO_FEA_MD | 58 |
| [sad.csv](sad.csv) | 1003_TAI_SAD_XX | 100 |

Each row records time in seconds, estimated yaw, pitch and roll in degrees and 51 expression coefficients from MediaPipe Face Landmarker. The values are estimates from video. Lighting, partial occlusion and head rotation can change them. No source footage, speech, identity mesh or facial textures are included here.

[The inquest](../../nell_inquest.py) smooths each track, subtracts its initial value, and samples a subset of the deltas underneath an original keyframed performance. Replace the tables and recheck the timing, amplitudes and directions for each new character. See [the character notes](../../Nell-Performance.md).
