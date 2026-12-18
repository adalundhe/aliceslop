# Native 4K frame delivery

## Acceptance and measurement

The target for play and presentation is 60 frames/s. The requested floor in play is 30. One long hold is still a miss. Use 3840 × 2160 physical pixels for drawing, lighting, history and output. Report any smaller test separately. On this Apple M5 Max use the project launcher, one experiment at a time, no live saves. Keep the first and last picture. No time scaling, inserted pictures, motion blur, disabling guide motion, or reducing the requested drawable. The retained density bands use projected size. Distant hair uses fewer whole curves and straight stationary spans have a geometric chord bound. Check [the groom](HairMotion.md) separately at close and wide distances.

Run `./Play\ Saint\ Orra\ Metal.command` with these options. Each window closes itself.

| Route | Options | Purpose |
| --- | --- | --- |
| Portrait | `--live-rest 14 --yaw .065 --ev .17` | Full-density hair, expression and approach, touch, peel, partial inspection |
| Street | `--live-test 12` | Resolving and streaming at walking and running scale |
| Returns | `--live-returns 8` | Four input-timed returns against The Last Applause |

Read `FrameStats.hpp` for the actual receipt test. Elapsed time per submitted command buffer can overlap. The interval between displayed frames measures what reached the window. A passing result also needs the entire route, from tick zero to its endpoint, an unbroken simulation clock, no missing or dropped frames, and each GPU command within budget. A constant 60 Hz offline encode cannot establish any of this.

## AC92m and AC92n · Specialization by rig

The same articulated rig table assigns a pose palette, camera pipeline and depth pipeline for each supported family. Both the moving body and its departure use the same entry. Unknown four-link actors remain on the general path. Metal specializes by surface domain and rig once at startup. Geometry, material and joint data remain unchanged. Camera and shadow transforms still consume exactly the simulation poses. Generic probes exercise the dynamic dispatch path. Unique action keys are checked at compile time. This follows the [id Tech review](IdTech.md) practice of locating the cost before specializing and keeping the draw and input paths measurable.

Isolated pass experiment on the M5 Max, split submissions with a barrier after each, including the cold frame. Reproduce with the same launcher, `--profile --movie Saved/OrraMetal/name.mp4` and the indicated options. Labels m and n refer to builds 8e2786a993 and 1546b6cdb2. See `Saved/OrraMetal/Cost-AC92{m,n}-{Combat,Returns,Portrait}.log`.

| Script | Median ms m → n | p95 ms | p99 ms | Peak ms | Over 33.33 ms | Decoded YUV PSNR dB, average / minimum |
| --- | --- | --- | --- | --- | --- | --- |
| `--frames 165 --creature 21 --yaw 1.28 --zoom 1.12 --ev .41` | 32.02 → 27.14 | 41.28 → 32.34 | 42.91 → 37.11 | 63.40 → 49.37 | 56 → 6 | 71.77 / 64.66 |
| `--frames 360 --parry-route` | 35.44 → 31.39 | 41.49 → 35.82 | 47.24 → 38.07 | 75.06 → 54.66 | 256 → 91 | 70.24 / 65.07 |
| `--frames 140 --yaw .065 --ev .17` | 27.56 → 27.13 | 30.50 → 29.56 | 36.84 → 31.53 | 62.24 → 64.63 | 2 → 1 | identical decoded frames |

The four replies occurred at ticks 101, 224, 442, 554 in both executions. Over the 360 exposures total opaque time fell from 8465 to 6903 ms, against totals of 12876 and 11299 ms. Hair remained near 1.4 s total. The longest run above 33.33 ms fell from 61 to 7. The first n launch took 10.92 s, subsequent launches near four. The camera and CPU checks in TissueTest include motion, disabled anatomy, prior-pose and normal controls. PSNR compares decoded matching frame indices across entire movies. Both fight pairs contain small differences. Neither the image metric nor the passing tests constitute art approval.

### Actual windows

Sorted presentations, ms. The 99.9th percentile in these short runs is the maximum. Last two columns give the median and 95th percentile of all GPU command durations and process peak samples in MiB. Each row represents a whole run. No pooled estimates.

| Build, route | Interval count | Median | p95 | p99 | p99.9 | Long | Dropped | GPU ms | MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| m portrait | 531 | 25.00 | 33.33 | 33.33 | 50.00 | 5 | 3 | 33.50 / 42.06 | 4224 |
| m street | 634 | 16.67 | 25.00 | 33.33 | 33.33 | 0 | 3 | 19.54 / 24.78 | 4839 |
| m returns | 183 | 41.67 | 50.00 | 58.33 | 58.33 | 150 | 3 | 62.06 / 77.66 | 3676 |
| n portrait | 346 | 41.67 | 50.00 | 58.33 | 62.50 | 246 | 3 | 57.46 / 71.67 | 5476 |
| n street | 480 | 25.00 | 33.33 | 41.67 | 58.33 | 6 | 2 | 30.66 / 40.66 | 3682 |
| n returns | 240 | 33.33 | 50.00 | 54.17 | 58.33 | 44 | 2 | 45.13 / 66.48 | 4911 |
| n repeat portrait | 276 | 50.00 | 62.50 | 83.33 | 87.50 | 257 | 2 | 75.21 / 91.54 | 5460 |
| n repeat returns | 177 | 50.00 | 62.50 | 70.83 | 79.17 | 128 | 2 | 69.35 / 88.66 | 3674 |

Every run fails the strict floor. See `Saved/OrraMetal/Live-AC92{m,n,n2}-*.log`. First displayed motions begin after tick zero. The n portrait repeat shows a material difference despite unchanged build, camera, route and draw size. A background compile and busy browser renderer were observed during this period. A single process snapshot does not explain the variation. Retain the unfavorable samples. No minimum detectable live improvement can be estimated from this pair. Retest matched runs and examine drawable acquisition, host work and presentation separately. The n public returns movie was made after another renderer change, build fc2c83770c06. Use the matched diagnostic films above for timing comparisons.
