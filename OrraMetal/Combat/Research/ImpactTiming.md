# When should a contact sound?

December 14, 2026 · LandDry1 · Source trace and sampled pictures

## Confirmed counterexamples

At 48 kHz two consecutive 1/120 s intervals contain 400 samples each. A quarter of the way through each gives sample 100 and sample 500, counting from zero. The old [track](../ImpactAudio.hpp) subtracted the last publication time. The [mixer](../../Sound.hpp) interpreted that difference from its next callback. Publication and consumption can be at different positions.

| Before the fix | Consequence | Required first sample |
|---|---|---|
| Two publications of the first pose before a read | A second snapshot changed 100 to 0. | 100 |
| Next publication after 81 rendered samples | The second cue began at 181, 319 samples early. | 500 |
| Next publication after 447 samples | The second cue began at 547. | 500 |
| Next publication after 560 samples | The second cue waited until 660 despite being overdue. | 560 |
| Second interval at 144 Hz, fraction 0.75 | Rounding 333⅓ and 666⅔ to endpoints before interpolation gave 584. | 583 |

These are arithmetic counterexamples from the earlier code. The [fixture](../../tests/ImpactAudioTest.cpp) compares split stereo buffers with one continuous mix. It includes an overwritten publication, two reads with no simulation step, a held pose, a whole late interval subdivided twice, a delayed lower ID and a fresh take after 96,000 samples. The staged correction carries fractional endpoint errors through interpolation. The receiving DSP spends actual output sample counts. Only a newly published hold caps progress at the source endpoint. The latest 65,535 samples of timing fit around a moving origin. Earlier retained notes become due immediately. Each note stays at eight bytes. The mix gains two 64-bit reader positions, bringing the current room snapshot to 200 bytes.

## Ownership audit

* [Exchange](../../Exchange.hpp) preserves a shared contact serial even when earlier arrivals displace unobserved detached records. [Observation](../../Observe.hpp) passes the prior incoming batch to [Nell's commit](../../NellInjury.inl). [Runtime](../../Runtime.mm) reads that result, the current outgoing batch and a possible [detached return](../Delivery.hpp) before eviction. Only the first valid endpoint of a shared serial can sound. The 64-ID window admits a delayed lower serial. Duplicate and older IDs remain suppressed. The retained history holds 16 notes. No defect in normal one-interval ID delivery was established.
* The camera still receives the typed event and the receiver supplies its placement. An offer from [Cast](../../Cast.cpp) or [Procession](../../Procession.cpp) can ring a separate eligibility bell. It has its own counter and latch. No path from a contact ID to a second bell was found. The fixture holds a real bell open with the same number as the first contact. Audibility and masking remain listening questions.
* Live publication uses the latest triple-buffered view. The device consumes arbitrary block lengths. [Movie planning](../../Runtime.mm) observes a copy of the simulation. [Capture](../../Capture.hpp) compares each listener value with the plan and renders 800 samples per 60 Hz picture. Independently check onset in decoded output and on a real device. A late incoming commit cannot change already rendered samples. A final contact exactly at the output endpoint requires a later sample to be heard.

## Primary timing evidence

[Unity's PlayScheduled description](https://docs.unity3d.com/es/530/ScriptReference/AudioSource.PlayScheduled.html) uses an absolute audio timeline independent of picture rate. [Apple QA1715](https://developer.apple.com/library/archive/qa/qa1715/_index.html) explains the callback time limit and blocking risks. Neither specifies this engine's hold policy. [Van Eijk et al., method and discussion](https://link.springer.com/content/pdf/10.3758/PP.70.6.955.pdf) compared flash and click with a bouncing ball and impact. Judging order and judging synchrony produced different evidence. Ask whether the contact looked and sounded simultaneous separately from which came first. Their tests set no universal timing allowance for this game.

## Picture checks for the next comparison

I inspected local sampled images from AC95m3 and the reference excerpts. I have no new LandDry1 movie or captured audio. At 60 Hz the [Return](../../../Previews/Reviews/Player/Nell-Return-AC95m3.mp4) foreground wrist competes with a different hand near Nell at F47–58 (0.78–0.97 s). The cuff is hidden near her head at F108–119 (1.80–1.98 s). In [Linked](../../../Previews/Reviews/Player/Nell-Linked-AC95m3.mp4) F217–228 (3.62–3.80 s) a gap opens beside the raised hand. F274–285 (4.57–4.75 s) hides the head. In both closing strips around 5.6–6.0 s the silhouettes settle with very little apparent separation. Check the accepted source point, first change of direction, channel balance and sound onset together. A camera overlap or a lingering pose must earn no extra cue.

| Sample reviewed | Specific next comparison |
|---|---|
| [Sekiro, 113.50–114.67 s](https://www.youtube.com/watch?v=YN-29FGcDik&t=113s) shows two bright beats before separation. [Lies of P, 34.00–35.17 s](https://www.youtube.com/watch?v=E1N_8A6VjPM&t=34s) has a compact accent and trailing electrical detail. | Keep distinct contacts distinct. Secondary effects alone earn no extra sound. |
| [Bloodborne, 6689.55–6690.72 s](https://www.youtube.com/watch?v=tzWLaQjMhPw&t=6689s) loses an approaching figure in dark overlap. [Shadows, 439.46–440.86 s](https://www.youtube.com/watch?v=O9WaSSfPboM&t=439s) closes then opens a gap across a change of framing. | Test which side listeners identify at full distance. Repeat muted to expose invisible reactions. |
| [Ragnarök audio cues](https://www.playstation.com/en-us/games/god-of-war-ragnarok/accessibility/) identify available actions. [Devil May Cry 5 demo notes](https://news.xbox.com/en-us/2018/12/06/eradicate-demons-devil-may-cry-5-demo-out-now-exclusively-on-xbox-one/) describe rank-responsive music. Text only for both. | Ask listeners to distinguish an opportunity from a committed contact while ambience is audible. No visual or audio comparison for these two titles is claimed. |

The supplied [Syndicate climb near 203 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=203s) and [Shadows roof crest near 61 s](https://www.youtube.com/watch?v=xsEZiv8DMfo&t=61s) show the torso passing the roof edge while the legs gather. They provide traversal controls against false contact sounds. Excerpt timings are approximate. At each ten-minute review record the actual build, take, frame, receipt ID, predicted sample, observed sample and first visible error. No compile, test run, listening, new capture or ten-minute play session was performed in this pass.
