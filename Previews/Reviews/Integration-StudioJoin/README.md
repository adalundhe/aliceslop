# Saint Orra · Studio integration checks

The [shared file list](Shared.json) gives the SHA-256 before and after each source edit. A null first hash means the file was new. The [native checks](verify.log) ran against these changes in isolation, with the Studio dependencies that had just landed. The abort in the first test is intentional.

## Input at quit

The [previous loop](Controls/old-results.log) failed after a drawable gap longer than the 120-second recording limit. The [replacement](Controls/new-results.log) takes one cutoff before audio shutdown, finishes remote input at that time and processes controls in the same bounded batches as play. A late start recorded 61 ticks. Batch sizes of 1, 30 and 67 produced the same results. A callback that failed to consume the whole batch was rejected. Each recording still has its own duration limit. This test simulates a long pause in the game clock. Timed window runs bypass ordinary quit.

## Shader streaming and camera

The [Metal test](Rendering/Pipelines.log) used the same resident program cache for game and camera requests. Three requests reused existing states and both entries in the warm archive hit. There were zero fallbacks. Runtime keeps its four fibre modes. The [camera cut](Camera/Cut.log) now applies the requested custom pose at zero elapsed time. The position error in the extreme-coordinate fixture fell from 4,582,289.5 cm to zero. The default transition, invalid handle and deactivation tests passed.

The [profile test](Camera/scene.log) and [registry test](Camera/settings.log) used a private camera configuration. A 36 to 48 mm session change took the projection from 1280 to 1706.6669 pixels. Clearing the change restored 1280. An invalid focal length and [missing framing file](Camera/missing.log) both failed. The shared Studio game still needs a camera host and profile cutover, including a resize and a replay check.

## Street shading

In the [native Metal probe](Rendering/Check.log), the earlier shader treated a level socket as proof of fitted geometry and discarded the neighbouring stones’ gradients. All 144 affected crossings failed. With explicit geometry identity, all 144 passed and the fitted controls stayed within tolerance. Removing the paving source stopped the probe. Its two command buffers took 2.120875 and 1.384125 ms. Their duration does not measure the full game.

The [five-file patch](Rendering/Overlay.patch) combines the explicit fitted marker with Lighting’s contact placement and ray hit identity. Its [hashes](Rendering/Paths.json) are relative to the frozen d0a3458e survey. The [source checks](Join.log) cover the interfaces with the other camera changes. The [previous street recording](../Integration-d0a3458e/street-again.mp4) predates this patch. The shared street still uses different geometry and material sources.

## After Studio connected the remote pause

[Shared checks](Shared.log) exercised the nine installed changes on the project sources. A later [boundary regression](Controls/Before.log) found an input arriving at the last consumed timestamp. [Two more file revisions](Controls/Paths.json) accept that callback, retain the next representable future event for a later interval and rebase the clock on a genuine pause. The [joined check](Controls/Joined.log) includes both shutdown cases. Studio reported zero unintended ticks on resume after a 600-second gap, versus 72,030 without the guard. No live user review was paused or closed to run this test.

## Bell Street field tests

The [first recording](../Integration-2f379f96/Paving.html) includes the fitted marker, wet surface contact and transmitted hit changes. All 180 raw frames, 180 decoded pictures and 141 stereo blocks agree between capture and replay. The [four contrast steps](../Integration-2f379f96/Transition.tsv) remain unchanged from d0a3458e. The five launches submitted [475 GPU commands in 33,216.197 ms](../Integration-2f379f96/GPU.log) and 486 Metal I/O commands in 407.011298 ms to callback. In three seconds the window presented 46 of 48 submissions with a 58.333 ms median and 79.166 ms p95.

The next [survey patch](Rendering/Feather/Overlay.patch) carries the mesh's fraction of authored relief to the dry, water and ray paths. A socket can be surveyed even at zero relief. Previously [101 of 103](Rendering/Feather/CPU-Before.log) sampled positions lost the weight at each of two distance settings. [Both now pass](Rendering/Feather/CPU-After.log). The [ray test](Rendering/Feather/Ray.log) exercised the new field on software and hardware, including 1,600 surveyed, 800 level and 1,600 unrelated hits per path. It used 121 query buffers and 25 acceleration buffers in 43.485209 and 14.057707 ms respectively.

In a repeated isolated surface test a correct horizontal slope could come back with zero vertical slope. The [coverage sum](Rendering/Feather/Sum/Overlay.patch) accumulates colour, squared microfacet alpha and normal slope with the same coverage, leaving rejected samples with the centre. [Two readout methods](Rendering/Feather/Sum.log) show 61 wrong samples across 11 of 12 previous runs and zero in 10,368 after. The GPU sums were 38.588334 and 44.021874 ms. The [original joint check](Rendering/Feather/Control.log) incorrectly compared a 64 cm footprint to one finish. Both implementations failed that assertion. The [area reference](Rendering/Feather/JointArea.mm) covers the three exposed strips at distance, keeping the original near criteria. [Both passed](Rendering/Feather/JointArea.log), including 460 near transitions. The [independent coarse test](Rendering/Feather/Coarse-Sum.log) retained the 512 near controls. [Missing paving](Rendering/Feather/Missing.log) stopped the test. The [61 material submissions](Rendering/Feather/Probe-GPU.tsv), including failed controls, totaled 196.800249 ms. Durations may overlap.

A separate 25-image hold with only the survey and stamp patches used 27 GPU commands in 1,931.605 ms and 64 I/O requests in 33.496027 ms including startup. It was recorded under b22be94d before the coverage sum was admitted.

The [combined survey trial](../Integration-bc3c67be/Paving.html) uses bc3c67be, including the coverage sum. Compare the [native motion](../Integration-bc3c67be/Motion.tsv), [band](../Integration-bc3c67be/Transition.tsv), [stationary results](../Integration-bc3c67be/still-street.txt) and [all submissions](../Integration-bc3c67be/GPU.log). Hold.log describes the b22be94d pilot. Pair.log includes the new build, repeated hold, live run and replay. The [previous trial](../Integration-2f379f96/Paving.html) and the [Studio camera work](Camera/Host/Paths.json) use separate source sets.

The [first private camera check](Camera/Host/Check-a.log) used the frozen Studio game. It found an obsolete reference to the retired aperture buffer in the Studio texture panel. The [next revision](Camera/Host/Overlay.patch) registers the standard and Frontier textures in that inventory. All six independent native controls and the Metal shader assembly passed on the first revision. The [history probe](Camera/Host/VolumeHistory.log) took seven GPU commands and approximately 1.467 ms.

## Moving highlights and the Studio camera, 17 December

The [sample coverage test](../Integration-bc3c67be/Coverage/Run.log) ran the same 4× MSAA draws on a level patch and a split one. Explicit lane integration passed the sample identity checks but increased adjacent phase variation on the split patch. It cost 73 submissions totaling 471.186 ms for the complete experiment. This approach is excluded from the game.

On the Studio camera branch, the [refreshed host](Camera/Host/Refresh/New.json) preserved the new spectral and liquid definitions. All nine 1280 × 720 pictures matched the earlier private host at 36, 48 and 36 mm. The [three launches](Camera/Host/Refresh/hold-b.log) issued 12 GPU submissions totaling 335.565 ms. The final guard stopped at the shared Makefile because its test list gained 28 registrations. No files were installed by that check. This branch uses the Studio street, which lacks the comparison build’s surveyed paving.

The previous Studio host [rejected recording a timed live walk](Camera/Host/Refresh/live-tape-rejected.log) before the window opened. It only allowed the standalone replay route. The next trial limits the new eligibility to timed walks, preserves file and output checks, and measures the actual encoder input when tracing is enabled.

### Shared camera, 17 December

[21d4a82a](../Integration-21d4a82a/README.md) is the shared build. Its [Studio replay](../Integration-21d4a82a/Shared/studio-again.mp4) matched all 180 frames and 141 stereo blocks. The window test ran while locked and confirmed no presentations. [The moving lamp comparison](../Integration-54d3b732/Walk.html) uses the separate surveyed paving. Its frame 125 corresponds to the reported lamp copy beside the small post.
