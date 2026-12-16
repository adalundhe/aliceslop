# Bell Street R · input and capture review

14 December 2026. Independent review of the source before repairs. I traced the input queue, simulation, recorder, sound planning and display callbacks. I checked the timing examples and walk lengths arithmetically. I ran no build, game, capture, test executable or profiler. The reproductions below are proposed regression tests.

The [DOOM 3 session loop](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2573-L2623) feeds recorded and local commands to the same game step and stops at a consistency failure. [The released game](https://github.com/id-Software/DOOM-3/blob/master/neo/game/Game_local.cpp#L2175-L2178) returns zero in that field. The example establishes where to compare. Saint Orra must choose and verify its own evidence. The [BFG renderer interface](https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/renderer/RenderSystem.h#L237-L255) closes one frame’s commands and separates timing by stage. Keep command checks, rendered frames and presentation receipts distinct. See [IdTech.md](IdTech.md) and [the prior review](ReviewN.md) for context.

## P1 · A delayed drag can hold W for 18 extra ticks

[Controls::excludeExport](Controls.hpp#L82-L92) shifts queued events by the pause. [push](Controls.hpp#L256-L279) clamps a newly delivered callback to the end of the pause, then inserts it by its original timestamp. [consume](Controls.hpp#L121-L145) stops at the first ineligible event. These two orderings disagree when the simulation still has a backlog.

1. Start at zero. Queue W down at 0.010 s and W up at 0.350 s. At 0.500 s the first batch admits commands 0–29 of 60.
2. During this batch simulate a recording stop with `excludeExport(0.500, 2.500)`. Finish the batch. The release is now eligible at 2.350 s.
3. Deliver a delayed drag stamped 0.300 s. Its eligibility is 2.500 s, but it sorts ahead of the release. Call `due(2.510, 30)` and consume commands 30–59.

The release should reach command 41, whose endpoint is 2.350 s. In this revision both events reach command 59. The extra 18 commanded steps equal 150 ms. Order by eligibility first and original timestamp second, preserving ties. Keep original timestamps for supersession. Compare the W commands with and without the drag. Repeat with a delayed key press older than its release and with focus loss.

## P1 · The recording location depends on draw cadence

[PlayView::keyDown](Runtime.mm#L1193-L1224) queues R but moves the player immediately on a review shortcut. The recording guard therefore observes the state of the last processed draw. [The tick loop](Runtime.mm#L1109-L1119) starts or stops recording after advancing the corresponding command.

Begin in review at Bell Street. Press R at 78 ms, release at 83 ms and press 2 at 90 ms. At 120 draws/s the 83.33 ms draw has already started the take after command 9. The shortcut is ignored. At 10 draws/s the shortcut relocates the player to Lantern Steps before the 100 ms draw processes any commands. The take begins at the other location. A preceding movement or response can also execute at the wrong site.

Queue review changes on the simulation clock and evaluate the recording guard when they are consumed. Compare the starting position, command sequence and final position at 10, 30, 60 and 120 draws/s. Reverse the order of R and 2, repeat with bracket selection, then try a shortcut immediately after stopping. A review session must leave campaign progress unchanged.

## P1 · A walk export can contain no walk

[The offline script](Runtime.mm#L883-L905) asks for forward motion only when the frame index exceeds 15 and is below both 140 and the length minus 25. [PNG-only output](Runtime.mm#L1538-L1547) defaults to a single frame. With a new destination, `--walk --capture <directory>` therefore exports one stationary image. Even an explicit `--walk --frames 41 --movie <file.mp4>` requests zero forward ticks. The camera still turns.

| Pictures | Forward ticks at 120 Hz |
| ---: | ---: |
| 1 | 0 |
| 41 | 0 |
| 42 | 2 |
| 60 | 38 |
| 240 | 248 |

Use a walk-length default for both formats. Reject lengths that cannot demonstrate the requested action before opening an output. Count achieved root movement and inspect the stop through the final frame. Two forward ticks alone cannot establish a visible walk. Check `--walk --tour`, `--walk --bestiary` and `--site 2 --creature 0` as well. [The parser](Runtime.mm#L1474-L1501) admits overlapping selectors, and the last example replaces the site with Bell Street. Reject ambiguous combinations and check for untouched output and progress files.

## P2 · Route tests skip the live input scheduler

[driveTest](Runtime.mm#L1027-L1049) sets yaw directly and advances every due tick in one call. [The windowed test](Runtime.mm#L1264-L1271) takes that same shortcut. With a 500 ms gap the script simulates all 60 ticks, while [ordinary controls](Controls.hpp#L94-L119) admit 30 and retain 30. Both scripts can agree while the live release in the first finding fails.

Drive a common fixture through timestamped control events and the ordinary consumer, including a short tap, a turn and a release. Compare command indices, deferred ticks and state after catch-up, then check the last submitted and presented tick separately. Keep the direct scripted route labeled if it remains useful. Scripted review also omits live audio output and campaign checkpoint costs.

## P2 · A wrong camera can pass every replay check

[Take::exportMovie](Runtime.mm#L982-L1024) checks the root, gait, pupil, rig, witness and apparition states. It assigns the recorded pitch, zoom and cut without checking the result. [Audio planning](Runtime.mm#L856-L873) and picture generation share that assignment. [The listener](Sound.hpp#L95-L126) uses yaw and ignores pitch, zoom and cuts.

On an otherwise stationary emitted tick, omit a pitch change during replay. The selected state checks and listener comparison still agree while the camera points elsewhere. Separately alter a stored zoom value and drop a mid-take cut. Retain independent expected command and camera values, check them before rendering, and require the first absolute tick and take index on failure. Check the actual temporal reset at the next emitted frame. A first-frame reset is already required by the isolated replay. Repeat for an odd-length take to exercise its final single tick.

## P2 · A complete answer prompt can fall between title updates

[PlayView](Runtime.mm#L1295-L1304) refreshes the written prompt with the frame-rate report after more than 650 ms. [Witness 2](Cast.cpp#L372-L378) allows 560 ms. [Apparitions 9 and 32](Procession.cpp#L14-L26) allow 620 ms. A window opening 10 ms after a report and closing 560 ms later can pass without a written prompt. A previously displayed prompt can also outlive eligibility. The glow and bell have separate paths.

Refresh the cue when its state changes. Keep the FPS sampling interval independent. Place opening and closing edges just after an FPS refresh and check the next visible draw for each change. Test a missed reply, an accepted response and resumption after a blocking export.

### Source identity

SHA-256 prefixes at inspection were `f77900a41002` for the root instructions, `fe9be5912db1` for the standalone instructions, `c72bc4d31708` for Runtime.mm, `eaa6242a0892` for Controls.hpp, `9447299d091b` for TestRoute.hpp, `ae10e7124cf6` for Capture.hpp, `41013bc3efe0` for FrameStats.hpp, `6f2990666b1a` for Rig.cpp, `d31d9e1c8ab7` for Cast.cpp, `abdc4609628e` for Procession.cpp and `f6138ea7a36d` for Sound.hpp. Line links refer to this working snapshot. Later fixes need a separate retest.

## First repair review · 14 December 2026

**The amended source addresses the six original examples.** This is a second source inspection and arithmetic check. Builds, executable fixtures, Metal images and live timing require separate evidence from the coordinator.

| Original example | What changed and what the check covers |
| --- | --- |
| Delayed drag | [Queue insertion](Controls.hpp#L274-L287) now compares eligibility first, retaining raw timestamps to break ties. [delayedPointer](tests/ControlsTest.cpp#L308-L328) checks command 41 both ways. The different pause duration below still matters. |
| R and location selection | [Key handling](Runtime.mm#L1248-L1258) queues review changes. [The consumer](Controls.hpp#L165-L170) ignores shortcuts after an R edge within that tick, and [reviewMark](Runtime.mm#L474-L492) rejects changes while a tape is attached. [recordingLocations](tests/ControlsTest.cpp#L282-L306) checks four rates including both orders inside the start tick. The fixture uses a substitute place number. Brackets and the actual initial pose still need integration checks. |
| Empty walk | [Argument checks](Runtime.mm#L1523-L1530) reject explicit lengths below 60 and the conflicting selectors above. [Both defaults](Runtime.mm#L1589-L1598) now give 240 pictures. The minimum requests 38 forward ticks and only 50 ticks of release. [Arguments.py](tests/Arguments.py#L8-L16) covers invalid inputs. Check both sides of the 59/60 boundary and the final boot positions before using the minimum as evidence of recovery. |
| Scripted input bypass | [driveTest](Runtime.mm#L1061-L1087) now uses the same 30-tick cap. [TestRoute](TestRoute.hpp#L16-L27) sends movement and drag events through the consumer. [inputRoute](tests/ControlsTest.cpp#L329-L349) checks the stall. Events are injected just before consumption, so callback delays and queue pressure still require separate fixtures. [EngineTest](tests/EngineTest.cpp#L44-L59) still tests the older uncapped `TestRoute::due`, unused by either runtime route. |
| Camera divergence | [The recording stamp](Runtime.mm#L535-L541) covers the command, tick and lens. [Replay](Runtime.mm#L1008-L1056) checks assigned values before advancing, then compares the expected cut against the history uniform at emission. [The fixture](tests/EngineTest.cpp#L10-L24) exercises hashes and odd-length history. A deliberately damaged take still needs to exercise the actual error and publication paths. |
| Missed answer prompt | [The title](Runtime.mm#L1328-L1349) now checks active and departing cues independently of the FPS interval. [Cast::announcing](Cast.hpp#L42-L44) covers both an active witness and subsequent feedback. An export can still leave the title cache stale as described below. |

### Additional cases found during readback

**P2 · A pause can still move a boundary release by one command.** Start at 1 s. Queue W down at 1.010 s and up at 1.350 s. Admit the first 30 commands at 1.500 s and exclude an export from 1.500 to 1.700 s during that batch. In binary64, [the shifted release](Controls.hpp#L83-L93) is `1.55`, while [the recomputed endpoint](Controls.hpp#L130-L131) for command 41 is `1.5499999999999998`. The release moves to command 42. Preserve the eligible tick of already scheduled events across a pause. Compare with the unpaused result, including timestamps one representable value either side of the boundary.

**P2 · The isolated movie inherits live jitter.** [Take](Runtime.mm#L995-L1003) starts with fresh history but copies the live frame count. With an initial draw at zero and R at 78 ms, the engine has submitted one frame at 10 draws/s and ten at 120 draws/s. [The first replay projection](Runtime.mm#L573-L577) uses offset 1 or 2 respectively. The camera stamp agrees even though the projections differ. Initialize the isolated replay’s frame counter consistently and compare the first eight projection offsets and uncompressed images at identical ticks.

**P2 · The export title can survive resumption.** In a single 200 ms batch, apply R down at 78 ms, up at 83 ms and down at 156 ms. [finishCapture](Runtime.mm#L1109-L1119) writes the temporary title. The final recording state equals the initial state, the timer has just restarted, and the previous status can be unchanged. The first resumed draw can leave “Exporting” visible for another 650 ms, even over a steady cue. Invalidate the cached title and force the next update after either success or failure.

**P3 · A requested camera angle can be discarded.** With `--tour --yaw .25` or `--bestiary --yaw .25`, [main](Runtime.mm#L1599-L1606) adds the requested offset before [the first stop](Runtime.mm#L915-L921) replaces the camera. Reject the combination or apply the offset at every stop. Compare the first and seventh movie frames against a run with no offset.

The repair snapshot used Runtime.mm `73a7a47b2e08`, Controls.hpp `f027f601191e`, TestRoute.hpp `b08b30492154`, Tape.hpp `4232b54095eb`, Cast.hpp `bc31e2506946`, ControlsTest.cpp `445bcb4082f6`, Arguments.py `b82beb647778` and EngineTest.cpp `be10086084fb`.

## Second repair review

The four additional examples are addressed in Runtime.mm `a861bc0d05bf`, Controls.hpp `2d504154ac22`, ControlsTest.cpp `e0bd8ca7b21d` and Arguments.py `07eef4fa2052`. [The queue](Controls.hpp#L264-L305) assigns an integral tick at admission. [The boundary fixture](tests/ControlsTest.cpp#L350-L366) includes the next representable timestamp. [Take](Runtime.mm#L995-L1003) now resets the sampling sequence. [Export](Runtime.mm#L1109-L1119) invalidates the cached title and [the next draw](Runtime.mm#L1341-L1350) restores it. [The parser](Runtime.mm#L1525-L1531) rejects a supplied yaw for tours, the bestiary and the seam diagnostic.

**P2 · Check the draw clock at the exact resume instant.** Start at 1 s, call `due(1.2, 0)` and consume all 24 commands. Call `excludeExport(1.2, 2.4)`, then `due(2.4, 24)` without advancing wall time. The recalculated elapsed count is 23.999999999999968 and endpoint 24 is 2.4000000000000004. [The unsigned subtraction](Controls.hpp#L104-L120) of 24 from 23 wraps, allowing 30 extra commands. This is a narrow clock-boundary case demonstrated arithmetically. Require the due result to remain 24 with no outstanding ticks. Keep the target at least as large as the committed tick before subtracting.

## Exact resume retest · 14 December

[Controls::due](Controls.hpp) now clamps the target to the already committed tick before unsigned subtraction. [ControlsTest](tests/ControlsTest.cpp) drives the 1.0 → 1.2 → 2.4 case with 24 commands and requires 24 with an empty backlog. It distinguishes the exact export boundary from the next representable event too. The [U check](../Saved/OrraMetal/CheckU3.log) passed these assertions. The independent [four-second replay](../Saved/OrraMetal/ReplayU.log) preserved 240 frames and 192,000 stereo samples.

