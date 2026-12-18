# Saint Orra · CinemaFrontier in Studio

[Studio recording](studio-source.mp4) · [Replay](studio-again.mp4) · [Original moving lamp comparison](../Integration-54d3b732/Walk.html)

The survey comparison follows the shop lamp across the exact paving and viewpoint in the report. The Studio run uses the shared game's current city, sensor and framing. The images come from separate builds. The source of the moving patch was the camera's veiling glare. Four fixed offsets in screen coordinates produced copies of a bright source. Replacing those offsets with an energy measurement and two integrations across the sensor lets the lens spread light without drawing a second image of the lamp. Individual coating reflections, barrel streaks, the surface material and the dry road retain their own response.

## What runs

The project registry loads the [camera settings](../../../OrraMetal/Game/Config/Lighting/framing_config.json) and the sparse, manual-exposure 60 Hz project overrides. A session layer can override both. SceneCamera passes the authored framing to CameraDirector. Each rendered view uses the current pose and lens. The near and far planes feed finite aperture, depth reconstruction, contact, spray and particle paths. The game requests the prepared Frontier camera from the same resident pipeline streamer used by Studio and records through the same renderer. The default run resolved all 46 render and 24 compute states without fallback. The explicit engine filter mode remains available. The software ray path was active in this recording.

The [36 mm view](Default.png) changed on all three frames with a [48 mm session layer](Tele.png). Clearing the layer restored the [original pixels](Return.png). With [glare disabled](Controls/VeilOff.png), all three frames matched the pre-optimization camera exactly. A [0.12 spread](Controls/Wide.png) changed the three output images. [Zero spread](Controls/Invalid.log) failed at read time. The [missing framing file](../Integration-StudioJoin/Camera/Host/missing.log) test also failed at startup as expected.

## Direct Metal checks

The [first camera](../Integration-54d3b732/Optical/Red.log) copied a point to a distant pixel. The corrected [full suite](Final.log) retains 98.84% of the test energy with its centroid within 0.067 pixel of the input. The nominal 0.068 spread produced 34.814 px at 512 px. The 0.039 and 0.055 controls produced 19.989 and 28.170 px. The integration compensates for the variance contributed by sampling on both grids, including 160 × 90 and 163 × 93 views. The test rejects a stale grid and inspects both Studio textures. The [initial Studio compile error](MissingAccess.log) came from a missing texture accessor during the merge.

The first [4K Studio test](../Integration-54d3b732/Optical/HostTest.log) took 0.507 ms at the median, over the 0.50 ms budget. [Scheduling changes](Trials/result.log) missed the target. The [three-sample test](Trials/knee.log) skips the coating calculation when all channels of all three iris samples lie below the start of the existing soft knee. No sample is dropped near the knee. Both the glare calculation and the streaks use the same source sampling rule. The final test ran 303 GPU submissions in 76.795 summed ms, including setup, warmup and reads. The median 4K pass took 0.484 ms. The 99th percentile took 0.559 ms. All 14 prepared and ordinary images matched.

Lighting independently checked the [same shader](Independent/Scatter423-20261217-012715.out) across 452,736 components with a peak normalized error of 0.000460. The [independent fixture](Independent/CinemaCameraFrontierTest.mm) used 357 submissions totaling 71.653 ms. Its 4K median was 0.485 ms. The benchmark times cover only the camera.

## Input and output

The [validation](Validation.log) used the same 360 simulation records as the [windowed take](../Integration-b27a7670/studio-source.log). This run started offscreen while the session was locked. All 180 submitted frames matched the replay. The two movies decode to identical pictures and 141 identical stereo blocks. The new width compensation changed the images relative to [the previous integration](../Integration-d4e7a7b4/README.md) while keeping the commands and decoded sound unchanged. Each version was compared with its own replay.

## Shared checkout

[Watch the shared game replay](Shared/studio-again.mp4) or inspect native frames [92](Shared/0092.png), [125](Shared/0125.png) and [179](Shared/0179.png). The [38 writes](Applied.json) and four matching files produced [identical build products](Shared/Products.log) to the validated trial. The [full patch](Camera.patch) is relative to the captured working tree, which already contained staged moves and uncommitted changes. The index was preserved. The [separate three-file change](Delta.patch) contains the width, optimization and fixture work relative to the previous camera.

The [shared still control](Shared/Shared.proof) matched all three trial frames. Cold startup prepared 70 states. The [recording](Shared/studio-again.log) and [window](Shared/studio-source.log) reused all 70 without fallback. The [shared replay check](land.log) confirmed all 180 native frames, decoded images and 141 stereo blocks against the trial. The [full cost table](Full-GPU.tsv) covers ten launches. Its 662 GPU submissions totaled 12,724.598 ms with no invalid or failed command buffers. Durations can overlap. The invalid configuration failed before GPU work. The separate 4K test and independent reference are reported above.

The timed window test exited incomplete. It ran 360 ticks and completed 94 of 94 GPU frames with 145,408 live audio sample frames. The screen was locked, the window was occluded and all 94 presentation timestamps were zero. There is no display-rate result for this build. The earlier live check does not establish that this version meets the 60 Hz target.

There is still an independent contrast step beyond the paving. The weather shutter experiment and hybrid wet-surface changes have no effect in this build. The alternate surveyed stone geometry is in the earlier street comparison only.
