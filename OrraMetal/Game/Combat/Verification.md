# Combat verification · 14 December 2026

These are checks of the standalone macOS game and its C++ simulation on the shared Apple silicon workspace. They are a work in progress. The checks exercise CPU state, physical geometry, fixed-step input routes and replay. None establishes presentation latency or the quality of a finished animation.

## What changed under test

| Failure or question | Evidence | Result or remaining work |
|---|---|---|
| Can an ineligible confirmation start a link? | The initial sequence failed the out-of-window assertion in [CombatLinksTest](../tests/CombatLinksTest.cpp). Fixing the window exposed a queued action surviving loss of support. | Both boundaries, neighboring samples, first queued edge, wrong IDs, fatigue on the follow-up and interruption now pass. A second F press is denied for the first 84 local samples after an F return. Alternating H and O have a separate earlier handoff under [CombatTest](../tests/CombatTest.cpp). |
| Does passive or held protection hide the underlying contact? | [CombatPolicyTest](../tests/CombatPolicyTest.cpp) varied only protection on one synthetic contact. | Open 617, passively covered 130, held 39, broken 617 game points lost. The normal impulse stayed 32.559 N·s. Repeating a serial produced no second change. |
| Do statuses expire at the right boundary? | Compare a literal one-unit implementation with 16 effect subsets, four losses, two guard states and 1,442 elapsed intervals from 0 through 1,441. | 184,576 prefix comparisons passed. Deadline tests include an actor without active work, a short fractional interval, depletion, recovery and a long sleep. |
| Can a distant effect harm its emitter through a local block? | [CombatDeliveryTest](../tests/CombatDeliveryTest.cpp) checks 72 combinations of channel, receiving surface, held side and timed target. | Zero unintended remote contact. Three kinds of cover, equal fractions, translated origins, expiry, full queue, change of focus, missed path and mixed direct contacts are checked separately. A hex left the control rig’s joint matrices unchanged. Matching spell and ordinary projectile controls cover all four afflictions. |
| Is displacement applied once? | [CombatRigTest](../tests/CombatRigTest.cpp) uses the current rig, a mirrored synthetic contact, an unchanged separating control, an unblocked street and a wall. Duplicate deliveries and extra 60 Hz pose reads are compared with an independent copy. | Initial player speed 74.170 cm/s, first step 0.618 cm, settled travel 14.074 cm. Blocked motion stayed clipped and the tangent survived. |
| Does the enemy move in the encounter itself? | The same test runs the loaded Court mesh against synthetic receiving sites using all three held-side cases and a receiver-absent control. | One reciprocal event in each contact case, 1.40825 cm peak root displacement after the paired solve, previously 0.66830 cm and zero with no receiver. [RecoilTest](../tests/RecoilTest.cpp) separately measured 3.1245 cm in a mobile fixture and checked an anchored base, opposite impulses, press exclusion and replay. Root motion is currently authored for the Court and Kiln profiles. Verify sole contact and clearance visually. |
| Does the original return path still work? | [ParryTest](../tests/ParryTest.cpp) with the actual opposed route and body histories. | The earlier route reported closest separations of 1.4354, 1.2849, 1.0739 and 1.2058 cm. A stricter first-contact test invalidated three of the four credited answers. This earlier pass cannot stand as evidence of four actual equipment interceptions. |
| Can a partial interval be saved? | [CastTest](../tests/CastTest.cpp) pins byte layout independently. An early v8 test advanced pre-existing physical rows and incorrectly expected them to remain byte identical. Inspection found the correct fractional field and changed physical values. | The revised fixture derives the partial time independently, keeps the prior physical rows, compares the complete file and continues both copies through the remaining half interval. Test corrupt fractions with a valid checksum as well. |

## Entity migration and shared work

* Before the migration, collecting under ID 1 and then selecting ID 2 before commitment credited ID 2. Repeating one collected crossing produced two incoming hits and two reciprocal events. Invalid material and a 33rd active recipient each left one incoming contact queued after rejection. The same reproducer after the change leaves both lists and the digest unchanged in every rejection. A control still yields exactly one result on each side. The regression also changes focus away and back, advances the sampling interval, reuses an entity slot, resolves two independent simultaneous channels and checks the recipient after a prior dismissal.
* The shared graph has 16,900 cases from 65 levels each of armor and wear, with the two values of disability and held state. Compare ordinary evaluation and inspect mode with the prior formula, including zero and 50 percent coverage. The binary test checks the UUID, each field, size, schema and checksum, and a deliberately changed byte in memory. Mutating one of two bodies backed by the same resource must leave the second unchanged.
* [Physical work and evidence](Research/Pair.md) describes the regression found in a filmed encounter. The CPU test also covers a standalone elastic control, separation and the independent two-block example. The connected tests compare both signs, summed work, local area and the reconstructed kinetic energy difference across three materials, both defense states and three transverse velocities.

The [initial reproducer](../../Saved/OrraMetal/Combat/Run-PreEffects.log), [component checks](../../Saved/OrraMetal/Combat/Run-Effects.log), [paired work checks](../../Saved/OrraMetal/Combat/Run-Pair.log) and [wider build and tests](../../Saved/OrraMetal/Combat/Run-Profile.log) are separate checkpoints. A later outcome supersedes an earlier one for the same fixture. Inspect the actual status of each test.

## Recorded evidence

The [P03 log](../../Saved/OrraMetal/Physics/Palm-P03.log) records 266.6374 J and 418.1708 J from independently evaluated sides of the same event. The normal impulses differ, 23.3440 and 52.8933 N·s. After the pair change the [P04 log](../../Saved/OrraMetal/Physics/Palm-P04.log) records opposite normals and 52.8933 N·s on both sides at 104.0362 local samples. Each consumes 223.4980 J from the 446.9960 J total. The physical solver mixes the two materials, so preserving the sum of the previous independent estimates would be incorrect. A second contact at 225.1411 has one recipient. The actor has moved by then.

[Unopposed Palm P04](../../Previews/Reviews/Physics/Palm-P04.mp4) is a joint diagnostic from build `c8c6be6c`, before the resource conversion. It is a scripted creature 21 take, 165 pictures at 60 Hz, 3840 × 2160 on M5 Max. The offline GPU median was 26.390 ms, p95 31.924 ms, one frame above 33.33 ms, export time 9.833 s, peak Metal residency 2603.3 MiB and peak process sample 3798.8 MiB. Inspection used a [local overview](../../Saved/OrraMetal/Combat/P04.jpg) including first and last frames and native crops of frames [51–54](../../Saved/OrraMetal/Combat/P04-51.png) and [111–114](../../Saved/OrraMetal/Combat/P04-111.png). Around 0.87 s Nell folds her arm against the open palm. The hand withdraws. Around 1.88 s the oncoming fist overlaps the raised guard in projection, while the receipt names the hand. The view partly hides that hand. The final frame shows the players separated. The cropped frames cannot prove surface depth, identify the exact chart from color alone or establish full-speed readability. The route has no player parry input.

The earlier [P02 window log](../../Saved/OrraMetal/Physics/Returns-P02-live.log) reports 147 of 150 presented, three dropped, presentation median 41.667 ms and p95 58.333 ms. It missed the 30 Hz floor. The earlier P02 success count also predates the stricter equipment requirement. Under the strict rule the first return succeeded, followed by contacts on the left hand at samples 224, 442 and 555 in build `be3ad6bb`. Keep the original taps and the stricter first surface rule while the player controller is corrected. No film speed establishes the latest live frame rate.

## Reproduction

From the project root use the [shared lock](../../Tools/serial-unreal.py) and the [project build launcher](../build.sh). The test names below correspond to Makefile targets under `Saved/OrraMetal/`. Run each binary from the project root under the same lock. They use disposable files or an in-memory simulation.

```sh
python3 -B Tools/serial-unreal.py python3 -B OrraMetal/Resources/compile.py CombatAction CombatProfile
python3 -B Tools/serial-unreal.py python3 -B OrraMetal/Graph/compile.py CombatCover
python3 -B Tools/serial-unreal.py bash OrraMetal/build.sh Saved/OrraMetal/CombatPolicyTest Saved/OrraMetal/CombatLinksTest Saved/OrraMetal/CombatRigTest Saved/OrraMetal/CombatDeliveryTest
python3 -B Tools/serial-unreal.py Saved/OrraMetal/CombatPolicyTest
python3 -B Tools/serial-unreal.py Saved/OrraMetal/CombatLinksTest
python3 -B Tools/serial-unreal.py Saved/OrraMetal/CombatRigTest
python3 -B Tools/serial-unreal.py Saved/OrraMetal/CombatDeliveryTest
```

## C03, 15 December

The [paired review](Research/Countermotion.md) separates the two full 4K60 films, 720-stamp replay and real presentation intervals. Open loss 2,983. Four timed turns, zero loss and a final guard break. Poor visual distinction remains at frames 110–114 and 220–224. In live play 107 of 110 display intervals missed 30 Hz.

## What still needs a live pass

* Compare a defended pair with the same caller, a different caller and a genuine mistimed edge. Record the first visible response, the first accepted new input and the first eligible new contact independently. Inspect the face, hands, feet, surface marks, equipment and garment drift in consecutive frames.
* Compare a cold and a warm street, a crowded streaming boundary and a water crossing. Measure simulation CPU, memory, native 4K presentation intervals, GPU duration, stalls and dropped frames per quality level. No live 4K30 or film performance conclusion follows from this CPU pass.
* The release API has scripted coverage. Add authored actions, visible travel, cues, outgoing target binding and input recording before evaluating a player-facing magic or firearm encounter. Check that the attack remains legible without color or audio.
* Keep the current small active limits visible in the measurements. Profile the linear cover sweeps, contact capacity and persistent case budget before increasing scene density. The full engine’s scheduling migration is coordinated separately.
