# Sprint transfer review

I read [Rig.cpp](Rig.cpp) at SHA-256 prefix `c5e3e0d0fd0d` and the existing logs. [Plant38](../Saved/OrraMetal/Plant38.log) reports 85 full-input releases each at 0 and +0.14 rad/s, minimum hip height 73.875 cm and maximum continuous tread excursion 0.007 cm on the level fixture. The planted forward heel and a zeroed transfer clock address the earlier trailing-foot collapse. The log predates DashTrial39. [DashTrial39](../Saved/OrraMetal/DashTrial39.log) covers sustained Shift at landing +24 and a tap at +4 followed by sustained Shift at +32. Its marker checks alone cannot establish a planted tread.

## Risks to probe

1. **Interrupted acceleration.** After capturing the walking heel, hold Shift for 20, 21, 22 or 23 ticks early and late in stance. At 120 Hz, 21 ticks leave 0.175 s of the 0.18 s transfer. On release that clock can unwind even above 180 cm/s. At 22 ticks the walk may already have retired. Check both leads through the following two steps for a returning rear anchor, hip drop and tread motion.
2. **Low input.** Hold forward magnitude 0.05 with Shift from rest, then release Shift at steady speed. A nonzero speed bypasses the gather. A small positive body weight below 0.45 can clear both sprint contacts while keeping run recovery latched, blocking the walk initializer. Require a receiving heel and alternating support through several metres. Provide a low-speed transfer independent of sprint contact availability.
3. **Persistent mixed gait.** Request 150–175 cm/s after an ordinary walk and again after a captured heel. The transfer clock can stay full or empty according to the entry path. The request is below the 180 cm/s threshold, walking intent is capped at 118 and the sprint contacts are cleared while walking. Check convergence to the same support pattern. Choose gait from achievable travel and align handoff timing with actual momentum.

These are code predictions. Fractional inputs exercise the rig API. Current keyboard directions are digital. Retest alongside [PlantTest](tests/PlantTest.cpp) with its 22 world-space tread samples, the existing hip bounds and a gate on continuous drift. Log the affected boot, point and adjacent ticks to distinguish loaded slide from release.

## Retest through CheckAB6

I reviewed [Rig.cpp](Rig.cpp) `9e81b3b02e16`, [PlantTest.cpp](tests/PlantTest.cpp) `b4eca9f6abb6` and the [saved run, lines 1043–1057](../Saved/OrraMetal/CheckAB6.log#L1043-L1057). On an eligible travelling step, `Walk::launchPhase` maps shared support and swing to the incoming stride. `SprintContact::update` inherits the previous footprint. Starts, active jumps and braking can take other paths.

| Earlier concern | Retested | Still open |
|---|---|---|
| Interrupted acceleration | 600 straight branches, Shift for 20–23 ticks at every offset 105–254 after release. Each ran 420 ticks. The separate release sweep covered 85 phases each straight and turning at +0.14 rad/s. Minimum hip height there was 73.875 cm. | The pulse sweep excludes the first 105 ticks, steering, landing and braking. Dash exits 4 and 5 check adjacent markers after interrupted jumps. They do not measure loaded tread drift. |
| Low input | Magnitude 0.05 from rest and after 255 walking ticks following a sprint. Shift held for 180 ticks, then released for 240. Both finished at 5.9 cm/s with support recorded on both sides. | Support totals after release cannot establish alternating heel strikes over several metres or support throughout the Shift interval. |
| Mixed gait | Magnitude 0.30 from those same entries reached 162 cm/s and finished at 35.4 cm/s. Cadence now scales above 118 cm/s and the requested speed selects the gait. | The fixture does not compare settled patterns from both entries, sweep across 180 cm/s or exercise sustained fatigue. |

Across all 604 pace branches the minimum hip height was 67.879 cm. Maximum vertical hip change was 1.687 cm per tick, ankle movement 9.799 cm per tick and recorded tread excursion 0.007 cm. These are CPU results on flat ground.

**Next check the first transfer tick.** In `changePace`, the old markers are sampled before input, but each tread patch first samples after the command. A foot that shifts during that first handoff and then holds could report zero excursion. Seed the 22 patches from the pre-command pose. Verify detection with a horizontal offset introduced on the first tick and held through the same support interval, then repeat the clean sweep.
