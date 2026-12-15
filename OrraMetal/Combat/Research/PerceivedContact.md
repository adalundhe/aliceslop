# A hit, a miss and the last visible frame

15 December 2026 · Saint Orra · comparison build d3b6b887 · work in progress

The [earlier flight review](FlightAndSupport.md) separated input, sight, physical crossing and reaction. The next question was whether the final approach survives between simulation and drawing. A clear hit should transfer motion and leave a local response. A near miss should continue past the character. A successful timed return should change momentum and may take the stance while sparing life.

## Three native runs

These are isolated scripts on the full gameplay path with the same Court opening. Each has 360 input samples and 180 pictures. Each source passed its separate tape replay with the original assets, opening, input and recording identity. The [build digest](../../../Saved/OrraMetal/Combat/Interception/CourtV03/Build.txt) identifies the frozen integration with the terminal exposure change. The public activation of this encounter remains under review.

Each route uses `--player-route NAME --contact-trace --width 3840`. Software reflection and transmission, 4× MSAA, eight temporal phases, 3840×2160, 60 Hz export. Times below measure GPU work during export. Trace readback and encoding affect total time. No display callback timing is implied.

| Script and native film | First contact in local 120 Hz intervals | Immediate result | GPU median / p95, ms | Frames over 1/30 s | Metal / process peak sample, MiB |
|---|---|---|---:|---:|---:|
| [court-wait](../../../Previews/Reviews/Combat/CourtV03/court-wait.mp4) | [280.938784, left cuff](../../../Saved/OrraMetal/Combat/Interception/CourtV03/court-wait-source.log) | Passive equipment coverage. 37 lost, 9,963 left, 12.1383 cm/s, no curse or held block | 29.880 / 32.638 | 7 / 180 | 2,831.5 / 5,666.1 |
| [court-return](../../../Previews/Reviews/Combat/CourtV03/court-return.mp4) | [281.928401, head](../../../Saved/OrraMetal/Combat/Interception/CourtV03/court-return-source.log) | Early F. 523 lost, 9,477 left, 17.0201 cm/s, 959 curse units at picture 141 | 30.118 / 33.325 | 9 / 180 | 2,826.5 / 5,679.8 |
| [court-cross](../../../Previews/Reviews/Combat/CourtV03/court-cross.mp4) | [No contact](../../../Saved/OrraMetal/Combat/Interception/CourtV03/court-cross-source.log) | Lateral movement. No impulse, no loss | 30.099 / 33.355 | 10 / 180 | 2,826.5 / 5,654.6 |

The source camera is unaltered. The held contact and the early exposure cannot be inferred from the command name. Use the contact fraction, surface and actual result. The serial is local to the simulation. The picture index below is zero-based.

* **Early F.** [V02](../../../Previews/Reviews/Combat/CourtV02/court-return.mp4) showed a violet shape at 139 and nothing at 140. The new film at 137–148 reaches the forearm silhouette at 140. The final interval ends at fraction 0.92840129. Of 384 paths, 376 contributed. Of the projected sphere samples, 12,052 were occluded and 36,386 clear. The visible chord fraction was 0.788887. The physical point at pixel (2221.858,844.667) was 23.10 cm behind the nearest surface at the receipt in 141. Picture 141 still looks blank. Points appear below the elbow at 142–148 while the trim remains over the hand. An occluded centre and a visible extent can coexist. No reliable violet transfer on the nearby wrist, face or hair is apparent.
* **Neutral.** At 137–140 the shape approaches and overlaps the rim. The point projects 18.97 cm behind the foreground. At 140 the field reports 14 particles and four potentially visible centres. At 145–148 a regular pattern of spots is visible. At 149–171 the far head rises and the near wrist stays high. The dark hair reads as one mass. The small reaction is hard to see in a wide phone view.
* **Cross.** At 143–146 the moving source crosses the back in projection. The 384 paths contribute in all four pictures. All sphere samples in those pictures are clear. The nearest reported fitted surface sample was 26.63 cm away at 139 after subtracting the radius. This is a sample on the fitted subset. The swept solver owns continuous contact. No impact, flinch, damage or deflection may be added to improve this picture.

The next visual test must preserve the real extent through compression and release, follow the exposed receiver and separate the moving fragments. Keep the same source ID, world sample, time and work. A second impulse or an extra hold frame would invalidate the comparison.

## Why a successful input can feel random

An [earlier loaded input sweep](../../../Saved/OrraMetal/Combat/Interception/CourtV03/Timing23.log) branched from identical prepared state. It used 29 single edges per F, H and O, two sustained holds and two neutral controls. This was a frozen CPU test. It did not measure human reaction or the displayed frame.

| Zero-based edge | First physical surface | Outcome |
|---|---|---|
| F 255 | Head at 281.92840 | Active through 280. Late contact cost 523 points |
| F 261 | Left hand at 280.63815 | 180 lost |
| F 262 | Left cuff at 278.94480 | Only timed receipt in the sweep. Zero life lost, one guard load of 0.08823, impulse (−6.74013, −3.33115, 1.65747) N·s, 1.14018 cm root travel at the end of the probe |
| F 263 | Left hand at 278.13185 | 370 lost |
| H 280 | Left cuff at 280.93959 | Guard credit and only 11 lost in the first sample |
| O 280 | Left cuff at 280.94336 | Wrong side, 37 lost |
| Neutral | Left cuff at 280.93878 | Passive coverage, 37 lost |

The field labelled `paid` in this older log counts subsequent guard loads. It cannot measure effort paid for an action. The one-sample result does not describe the length of the eligibility window. The moving hand arrived before the cuff on either side of F 262. A system that widens the window cannot resolve those physical misses. Test a physically presented response to observed motion, actual support, skin, worn equipment and transitions. Retain the wrong-side, late, obscured and unsupported controls.

In a separate [frozen R4 pose study](../../../Saved/OrraMetal/Combat/Interception/CourtV03/Look25.log) the first left request lost 235 at 102.34745711 on the occupied trim. In that interval the trim moved 12.1333 cm at its fastest sampled vertex. The left wrist moved only 0.6505 cm. Later contacts at 228.36990345, 443.37699071 and 555.32190740 were accepted. On the last, load reached one, the stance broke and life stayed at 9,765. The four accepted ordinary F returns ended at 10,000 with a broken stance too. The directional route failed its four-return requirement. The first failure stands. The interleaved standard error line at 229 cannot be interpreted as a complete receipt.

## Tests that must fail on the previous code

1. [Fresh hold](../../../Saved/OrraMetal/Combat/Interception/CourtV03/ControlGuardOnsetTest.log). The left edge earned held protection after only 0.140098 cm of cuff motion. Test the arm's actual contribution at the fractional entry, side by side. Require the button and an available matching surface. Release revokes credit immediately. More than half contribution is an authored dominance rule for the blend. The timed return remains a separate decision.
2. [Blocked observation](../../../Saved/OrraMetal/Combat/Interception/CourtV03/ControlFlightSightRayTest.log). An opaque moving fixture blocked the eye but left the physical path clear. Warning remained 0.996646 whether pinned or free. Compare current opaque geometry against the eye ray. Test low cover, transparent material, an oncoming and departing body, and a shifted origin independently.
3. [Two fronts](../../../Saved/OrraMetal/Combat/Interception/CourtV03/ControlFlightOfferIdentityTest.log). A hidden second front from the same owner borrowed the first one's return. The different-owner control was denied. Tie the visual opportunity, gesture, first surface and acknowledgment to the same carrier. The fixture uses the public release path. Overlapping launches from one caster have not been demonstrated on the three ordinary routes.

The intended fixes do not create a new timer, command, renderer grant, hurt proxy or initial visibility allowance. Keep the final exposure in the replay digest until its publication expires. Check a clean retained response, an overloaded response, an interrupted offer and a fully supported fresh follow-up separately. Physical recoil continues on the one signed load.

## Sources for the decisions

* [idActor::CanSee, lines 1367–1393](https://github.com/id-Software/DOOM-3/blob/master/neo/game/Actor.cpp#L1367-L1393) checks aim and an opaque eye trace. [Unreal's trace response table](https://dev.epicgames.com/documentation/en-us/unreal-engine/collision-response-reference-in-unreal-engine) separates visibility from camera queries. [PhysX scene queries, Any hit](https://nvidia-omniverse.github.io/PhysX/physx/5.5.0/docs/SceneQueries.html) motivates exiting after the first valid optical blocker. The flight still needs the earliest physical crossing. This project uses its own physics geometry and material classification.
* [FromSoftware's manual under 斬り返し](https://www.fromsoftware.jp/manual/sekiroshadowsdietwice/ps4/basic.html) describes an immediate deliberate follow-up. [Lies of P 1.3.0.0](https://www.liesofp.com/en-us/news/patch-notes-version-1-3-0-0) records accidental repeated perfect guards and recovery corrections. These inform separate fresh-input and held controls. Our 16 local receiving samples, transition weights and thresholds are authored game choices.
* [Ubisoft La Forge on animation transitions](https://www.ubisoft.com/en-us/studio/laforge/news/6xXL85Q3bF2vEj76xmnmIu/introducing-learned-motion-matching) cautions that a large pose jump cannot be hidden by assuming a short blend. Inspect hand placement, socket continuity, support and velocity for each transition. [Recovery from an unexpected standing-slip in professional ballet dancers](https://pubmed.ncbi.nlm.nih.gov/36356442/) reports group separation by touchdown with no significant difference at onset or liftoff. Examine recovery through support transfer before attributing anything to training.
* [Intercepting moving targets](https://link.springer.com/article/10.1007/s00221-026-07264-3) reports a 114 ms correction to perturbations with 22 participants in two specific tasks. Separate immediate momentum, sensory evidence, online corrections, intentional command and recovery. This experiment supplies no admission or blocking delay for the game.
* [DOOM 3 session consistency](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2589-L2623) informs explicit divergence checks. [The C++ associative container requirements](https://eel.is/c++draft/associative.reqmts) and [general container requirements](https://eel.is/c++draft/container.reqmts) inform the pending persistent-recipient experiment. Snapshot restoration, a binding replaced at a barrier and a local state moved to a new ledger must each retain the correct owner. The prior 32-record ceiling was reached by the 33rd damaged resident. Tests of campaign growth must also check idle work and copy cost.

See the [movement comparison log](ContactReadback.md) for observations and limits.
