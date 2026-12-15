# Renderer measurements and controls

Use [the display and movie protocol](Review.md) together with the table. The light transport tests need both a physics control and a visibility control. Every run in this log uses native 3840 × 2160, four MSAA samples, temporal jitter over eight phases, and hybrid lighting except where explicitly marked. The target machine is the M5 Max. Timing below is in milliseconds.

## Which part of the frame changed?

[Apple’s Metal counter discussion](https://developer.apple.com/videos/play/tech-talks/10001/) distinguishes timestamp samples by device granularity. [The M5 profiling guide](https://developer.apple.com/videos/play/tech-talks/111431/) distinguishes register pressure, level-one cache pressure, decompression and low ALU utilization. Check each before attributing a slow shader to a particular cause. [Function specialization](https://developer.apple.com/videos/play/wwdc2023/10127/) gives the compiler the fixed parameters of a material variant. Our hypothesis is that inline ray evaluation keeps extra state live on pixels that never make a query. Command-stage measurements cannot prove register spills. They can test a program change and its pixel result.

In `--profile`, CPU waits between command buffers. Each stage includes its own scheduling overhead. The sum below refers to the distribution of *per-frame sums*. Summing marginal medians gives a different statistic. Native draw counter availability was checked in [Capabilities.log](../../../Saved/OrraMetal/Lighting/Capabilities.log). Live command duration includes time that can overlap other buffers. A submitted or completed buffer is not evidence of a displayed frame.

### One frozen input

The experiment used a private source snapshot at build `be3ad6bb`. All trials rendered the same `--player-route return --frames 360 --profile` into proof-checked 60 Hz files. Physics ran in every trial and produced 48 births and 48 solid contacts. Each changed exactly the indicated code in the private snapshot, followed by an ordinary verified build. None of the disabling experiments are runtime delivery options. This precedes the corrected contact witness. It is unsuitable for adjudicating a successful response. Logs and movies are temporary working data under `/private/tmp/orra-lighting-ref/lab/Saved/OrraMetal/Lighting`.

| Trial | Build | GPU median / p95 / max | Opaque median / p95 | Hair median | Resolve median | Over 33⅓ |
| --- | --- | --- | --- | --- | --- | --- |
| ReturnControl | be3ad6bb | 32.621 / 38.567 / 68.409 | 21.560 / 26.983 | 4.006 | 3.278 | 153 |
| NoSolid, skip solid particle draw | 01c52060 | 31.287 / 36.489 / 61.345 | 20.361 / 25.839 | 3.979 | 3.274 | 101 |
| NoParticles, skip both draws | c28a89a7 | 31.254 / 36.339 / 65.614 | 20.230 / 25.487 | 3.963 | 3.272 | 105 |
| NoVolume, skip translucent particle draw | 33206f72 | 31.366 / 36.406 / 60.963 | 20.294 / 25.442 | 4.010 | 3.274 | 100 |
| ReturnRepeat | be3ad6bb | 31.450 / 36.203 / 62.905 | 20.341 / 25.222 | 4.021 | 3.274 | 97 |
| Point, bypass the finite street response | 9f77b7d4 | 31.384 / 37.105 / 64.447 | 20.435 / 25.688 | 4.048 | 3.284 | 108 |
| NoGas, empty only the surface lamp loop | df10b5cf | 23.549 / 26.488 / 50.445 | 12.554 / 15.341 | 4.022 | 3.277 | 1 |
| ReturnHot, final control | be3ad6bb | 35.560 / 41.280 / 77.599 | 24.350 / 30.190 | 4.120 | 3.285 | 275 |

Repeating the unmodified trial moved the median by 4.110 ms. This is larger than the differences between particle controls and the nearest baseline. The 7.787 ms opaque difference between NoGas and ReturnRepeat motivates work on the full light loop. It includes the effect of compiler dead-code elimination. There is no justification here for removing an emitter, reducing coverage or silently switching to point sources. Keep the skip inside the volumes draw after the ready-page signal so producer and consumer fences still operate.

### One source, two traversal implementations

The optical and traversal equations are described in [Transport](Transport.md) and [Area and traversal](AreaAndTraversal.md). Arrival at the same triangle, at the same frame and under the same light is the key control. Use `--traverse --site 9 --climate 2180 --width 3840` and an explicit `--rays` argument. At build `ce0cb7e9`, API validation enabled, `--frames 9 --capture-from 8`, software median 17.161, hardware 39.926, disabled 13.869. Of 8,294,400 [software](../../../Saved/OrraMetal/Lighting/L07a-Water-software/0008.png) vs [hardware](../../../Saved/OrraMetal/Lighting/L07a-Water-hardware/0008.png) pixels, 25 differed by at most one RGB code per channel. Hardware vs [disabled](../../../Saved/OrraMetal/Lighting/L07a-Water-off/0008.png) differed at 1,139,187 pixels with maximum channel difference 98. The bridge reflection is visible on both backends. Water is still unnaturally calm and lacks reflections of moving people.

Repeat with API validation unset at `9a9a3e3c` using `--frames 72 --capture-from 71 --profile`. The scene has 234,636 near triangles across 12 built parcels. The frame-71 pair differed at 36 pixels by at most one code. Whole-frame mean absolute difference per channel was 0.00000161 code. This is evidence for this view and this phase. Slivers, shared edges, distance limits, long cast shadows and fast motion each need separate tests.

| Backend | GPU median / p95 / max | Opaque median / p95 | Late | Acceleration bytes | Metal / sampled process MiB |
| --- | --- | --- | --- | --- | --- |
| [Hardware](../../../Saved/OrraMetal/Lighting/L07q-hardware.log) | 42.408 / 44.991 / 67.572 | 32.933 / 34.463 | 72 | 25,694,288 | 2628.5 / 6031.3 |
| [Software](../../../Saved/OrraMetal/Lighting/L07q-software.log) | 18.515 / 19.966 / 40.708 | 8.653 / 9.984 | 1 | 4,900,112 | 2595.4 / 4985.0 |
| [Disabled](../../../Saved/OrraMetal/Lighting/L07q-off.log) | 14.270 / 15.707 / 37.037 | 4.644 / 6.160 | 1 | 0 | 2590.7 / 4960.2 |

In the second scene, `ad6d0258 --creature 21 --yaw -.91 --zoom 1.12 --ev .41 --width 3840 --frames 165 --capture-from 163 --profile`, validation enabled in both runs. [Disabled](../../../Saved/OrraMetal/Lighting/L07a-Palm-off.log) GPU 23.244 / 28.259 / 52.539, one late. [Hardware](../../../Saved/OrraMetal/Lighting/L07a-Palm-hardware.log) 54.176 / 57.177 / 83.050, 165 late. Opaque median rose from 12.016 to 42.914. Hair 4.348 to 4.269 and resolve 3.358 to 3.362 were comparable. A one-time acceleration build cannot explain the sustained median. Subsequent automatic selection uses the compact software tree. Explicit hardware remains testable and must never quietly execute the software path.

### Repeat the image check

Verify the PNG set with [Still.py](../../tests/Still.py) against the SHA-256 printed by the engine at launch. Retain the proof and launch pin in the sibling log. Then use [LightCompare.py](../../tests/LightCompare.py) on a matching frame.

```sh
python3 -B OrraMetal/tests/LightCompare.py Saved/OrraMetal/Lighting/L07q-hardware Saved/OrraMetal/Lighting/L07q-software 71
```

The comparator requires the same build, device, asset table, shot settings except one named switch and the same take state, including input stamps. It verifies the named frame in each receipt and decodes the original RGB samples. Deliberately pairing a different camera, time, build or take should fail before computing a metric. The proof establishes the inputs and output bytes. It does not establish physical correctness or speed.

## Street, water, moving cloth and the camera, 15 December

All runs in this section use the M5 Max at 3840 × 2160, four spatial coverage samples, eight-phase temporal reconstruction, software street rays, dynamic direct light and static diffuse bounce. The native camera has no prescribed pathway through the droplets. [The front filter](FrontGlass.md) receives the relative weather flux. In [the visual notes](LightStudy.md) actual footage is separated from numerical verification.

| Run | Source revision | Activity | GPU median / p95 ms | Evidence |
| --- | --- | --- | ---: | --- |
| [L29c](../../../Saved/OrraMetal/Lighting/L29c-Storm.log) | bdc869a7 | 180 scripted pictures, profile | 55.058 / 72.587 | 180 of 180 late. Worst 82.932. Opaque 35.230 / 53.008, hair and volume 11.606 / 13.358, grade including cover 0.747 / 0.796. |
| [L31 turn](../../../Saved/OrraMetal/Lighting/L31-beauty.log) | d78e0554 | 480 route frames, profile | 34.951 / 38.646 | 2,805.3 MiB Metal, 5,547.9 MiB sampled process peak. Use [245–249](../../../Saved/OrraMetal/Lighting/L31-beauty/0247.png) to examine the moving skirt. |
| [L32 quay](../../../Saved/OrraMetal/Lighting/L32-Quay.log) | 3687484a | 42 scripted pictures | 37.481 / 52.900 | All late. [32](../../../Saved/OrraMetal/Lighting/L32-Quay/0032.png) still has a bright strip to the right of the cargo and [41](../../../Saved/OrraMetal/Lighting/L32-Quay/0041.png) loses the near figure against dark water. |
| [L32 live storm](../../../Saved/OrraMetal/Lighting/L32-LiveStorm.log) | 3687484a | 112 window drawables | 89.967 / 109.332 | 112 submitted, 112 completed, 112 drops with zero presentation time. All GPU commands over 33.33 ms, peak 133.869. No live rate. |

[The scripted street movie](../../../Previews/Reviews/Lighting/L29c-Storm.mp4) has 180 consecutive 60 Hz pictures, 144,000 stereo samples and SHA-256 `f117260c507e878e145c6566a1e6aaad5c9e677d74653a345437836f7f60f565`. The source is `bdc869a753061c6529a5d90ee81427ce15f7f91f1b55e1a39b0a241a87ba1811`. Options were `--width 3840 --walk --climate 104 --frames 180 --rays software --profile`. The profile path waits between passes. It cannot be compared directly with an overlapped live command. Roof and street flow changed after the recording. During the discharge, sharp strokes diminished, while over-bright paving, uninterrupted soft diagonals and the dark mass behind the head were still objectionable.

The inspection range `--capture-from 245 --capture-through 249` accepts inclusive endpoints and changes which PNGs are written. All 480 inputs and all preceding temporal samples still execute in `--player-route turns --width 3840 --frames 480 --profile`. L31 uses the frozen executable `d78e05547b6fbef8654dbda8eb9e9e6009ccb5ebacd52785fbb49bade11c8a00`. In [pigment](../../../Saved/OrraMetal/Lighting/L31-pigment/0247.png) the cloth dye is continuous. [Shadows](../../../Saved/OrraMetal/Lighting/L31-shadows/0247.png) encode weighted local source visibility, directional visibility and pane visibility in RGB order. [Gas](../../../Saved/OrraMetal/Lighting/L31-gas/0247.png) shows live light in blue. The oblique lower edge of the blue patch follows the local projector. The near-vertical cutoff belongs to the directional contribution. Reproduce on both sides of the transition and under a different emitter before attributing any residual to a seam.

The [L32 CPU oracle](../../../Saved/OrraMetal/Lighting/L32-WaterColumnTest.log) exposed an over-bright bed term in a two-metre channel. Under unit overcast the previous incident return before Fresnel was (0.258, 0.457, 0.530). The revised angular model gives (0.0081, 0.0184, 0.0216). The 0.1 cm film is a separate thin-limit control. A direct subtraction lost significant digits in that limit. The [GPU test](../../../Saved/OrraMetal/Lighting/L32-WaterColumnGpu.log) compares 43,632 values per signal and measures peak sky absolute difference 1.19e−7 and directional difference 1.04e−6 normalized by one plus the reference. These controls do not test which material is actually visible at the far bank. The water channel in [Tackle15](../../../Previews/Reviews/Environment/Tackle15-Sewer/0008.png) warrants a reflection and indirect-light audit even with the new transport.

