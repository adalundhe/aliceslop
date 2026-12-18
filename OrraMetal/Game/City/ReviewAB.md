# AB recording review · 14 December 2026

**Live shutdown remains unverified.** I reviewed source and existing logs against the [id Tech review](IdTech.md#14-december--reproducibility-audit-y) and the [released DOOM 3 tick consistency check](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2570-L2623). I ran no builds, tests or captures.

## Recorded evidence

- [CheckAB4](../Saved/OrraMetal/CheckAB4.log) reports five rejected [build claims](tests/BuildClaim.py). Matching product hashes reached the deliberately missing asset. [Shot](Shot.hpp#L230) checks the manifest, executable and shader library before loading Metal and rechecks file identity after load. This verifies local consistency. The receipts provide no independent signature.
- The [serial suite](Makefile#L56) reached the later Python fixtures after [ShotTest](tests/ShotTest.cpp) and [ControlsTest](tests/ControlsTest.cpp#L425). The take hash now covers the opening encounter and every recorded tick, including reply timing, eligibility and movement flags. The [Stride AB log](../Saved/OrraMetal/Stride-AB.log) and [take](../Saved/OrraMetal/Takes/25c91eef8c9098d5d52db6b76d985a1e3442e4d1821c9ac44337368a8b761120.json) report 720 scripted ticks and 360 exported pictures. Live presentation remains unmeasured. Replaying a live session later requires the original commands and initial state, which the hashes cannot reconstruct.

## Last partial tick

[ControlsTest](tests/ControlsTest.cpp#L456) demonstrates the earlier loss mechanism. At 12 ms ordinary admission leaves the second tick pending. Shutdown admits it once, accepts E at 11.9 ms and R at 12 ms, and excludes E at 12.1 ms. The backlog fixture preserves the cutoff across a simulated export pause. Neither fixture runs AppKit.

**Open by inspection.** Start with recording off. Queue R at 11 ms and quit at 12 ms after tick zero. [Runtime](Runtime.mm#L1293) advances tick one before starting the take. [Exit](Runtime.mm#L1347) immediately attempts export, which [rejects zero inputs](Runtime.mm#L1047). A stop edge on an existing take includes that last tick. Exercise both cases in the window. Explicitly cancel a start with zero available ticks, report it, preserve the checkpoint and keep genuine export failures fatal. Verify the stop case with an odd tick count and check the final picture.
