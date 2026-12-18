## Hearing a physical contact

The original movie check compared a receipt with `handSound()`, an event code. The earlier room listener mixed the reply bell and environmental sound. A correct receipt and an audio track can still leave the impact unheard.

### Research and choices

I reviewed the Cornell project abstracts for [modal contact sound](https://www.cs.cornell.edu/projects/Sound/mc/) and [acceleration noise](https://www.cs.cornell.edu/projects/Sound/impact/). They describe contact damping, limitations of rigid contact for vibration and complementary noise at impact. The game uses an original, inexpensive approximation with two material resonances, a lower mode and a brief filtered noise onset. Frequencies, decay, level and character are authored design choices. There is no acoustic field solve, recorded sample or physical material calibration. [Apple QA1715](https://developer.apple.com/library/archive/qa/qa1715/_index.html) explains why allocation and blocking work must stay outside a render callback.

### Signal path

* Only committed events feed the camera’s typed `HearImpact` effect. The arriving object class selects an authored source medium. The struck surface comes from the accepted part. This cannot distinguish two source materials with the same object code. The `ImpactAccent` graph bounds the response to work and impulse, combines listener-relative position and signed lateral impulse, and accounts for slip and local stress. Severe outcomes change the accent at publication. Delayed exertion feedback cannot retroactively change it.
* A 64-bit receipt history accepts lower serials arriving one interval late. Paired endpoints share one onset. The first endpoint supplies the immediate character. Its work is doubled for the current equal division and its impulse is used once. Hexes, invalid events, receding pairs and duplicates are quiet.
* The listener projects the contact fraction into local 48 kHz samples. If a delayed receipt predates the prior publication it starts at the next available sample. Overwritten snapshots retain the latest 16 onsets. At 16 concurrent voices another onset replaces the oldest active voice. The room snapshot grows from 32 to 176 bytes. The existing triple buffer, stereo mixer, reflections, limiter, movie planner and replay comparison carry the same accents. Draw and device stalls can affect presentation time.

### Verification

`ImpactAudioTest` exercises mixed serial order, delayed and duplicate events, changed intervals, material and outcome differences, range limits, invalid input, onset and sample equality with uneven callback blocks. Check unchanged ambient output with `SoundTest`. Compare separate miss, return, held and full incoming takes with live play. Measure event-to-sample offset, clipped peaks, skipped pulses under load and callback cost. Verify classification with and without sound. Source review only in this pass. Build, device, encoded output and listening results remain open.
