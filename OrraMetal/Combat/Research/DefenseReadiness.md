# Can the player tell when the next defense is available?

15 December 2026. Text, source and CPU review. [The policy test](../../tests/CombatPolicyTest.cpp) passed in the isolated CourtV02 build (2cc8a346). The input-to-presentation interval still needs a live measurement.

## What the games document

| Source and scope | Observed rule | Falsifiable Orra criterion |
|---|---|---|
| [Ragnarök combat guide, Blocking and Guard breaks](https://www.playstation.com/en-us/games/god-of-war-ragnarok/god-of-war-combat-refresher-course/) and [Santa Monica Studio, New Game Plus, Spartan Aspis](https://blog.playstation.com/2023/04/05/god-of-war-ragnarok-new-game-plus-is-available-now/) | A yellow warning can precede a successful timed reversal or a broken hold. The NG+ option narrows timing and increases reward. | At identical approach and contact, distinguish retained support, a successful return and loss of support after a successful return. Verify the last case even when life loss is zero. |
| [Capcom’s Matt Edwards, style switching and Royalguard](https://news.xbox.com/en-us/2019/03/20/capcom-shares-secrets-devil-may-cry-5/amp/) and [director Hideaki Itsuno, 60 FPS and camera questions](https://news.xbox.com/en-us/2018/09/07/diving-deep-into-devil-may-cry-5-with-game-designer-hideaki-itsuno/amp/) | Capcom describes distinct defensive and follow-up actions. Itsuno names responsiveness at 1/60 s as a goal and links animation transitions to that goal. | On separate runs, issue a fresh input on the last denied and first admitted opportunity. The first must leave no delayed action. The next must start once even as the previous pose settles. Measure input to presented motion separately from simulated readiness. |
| [Ubisoft, Shadows, Defense Basics, Flurry and Unstoppable Attacks](https://www.ubisoft.com/en-us/game/assassins-creed/news/1zutGco21KjZ5PUe6EYnpf/assassins-creed-shadows-combat-gameplay-overview) and [1.0.6, Nightmare](https://www.ubisoft.com/en-us/game/assassins-creed/news/5qj66bYuntViG1YiqYlNJn/ac-shadows-title-update-106-release-notes) | One defense need not stop a sequence. Mitigation can coincide with a break. Nightmare changes imperfect defense and removes automatic vulnerability after parries or dodges. | Resolve each contact on its own evidence. Reverse two arrivals in the same batch. A protected contact cannot hide a second exposed one. A retained guard cannot confer a second timed success. |

These examples disagree about opportunity after a successful defense. None supplies Orra’s numerical thresholds, exact recovery duration or real-world physical parameters.

## Existing visual record

I reread the project viewing logs. [Weight](Weight.md) records [Ragnarök 4:34.301–4:35.001](https://www.youtube.com/watch?v=_pOv4ovN-dM&t=274s) with the meeting hidden by light and the opposing arms opening afterwards. [DMC5 0:19.585–0:20.402](https://www.youtube.com/watch?v=kBbb-XXRIwM&t=19s) separates two moving figures vertically before an edit removes the recovery. [ResponseTiming](ResponseTiming.md) records [Shadows 100.0–104.7 s](https://www.youtube.com/watch?v=O9WaSSfPboM&t=100s) with space opening and the pair closing again during a camera turn. No input latency can be inferred. [Countermotion](Countermotion.md) reports C03 open and returned silhouettes too similar at 110–114 and 220–224, with the nearer body hiding the upper chain at 52–59. These are earlier routes, with different delivered crops.

## First failure found in source

In [Sequence](../../Combat.hpp), finish retains the held bit while retiring the timed offer. At H age 73 and O age 63 a mixed batch enters Interrupted. One local interval later, after the transition to Rest, the same failed hold previously cleared for only the contact sample. The next clear, supported interval could present guard again. The successful-hold boundary loop in [CombatPolicyTest](../../tests/CombatPolicyTest.cpp) missed this discrepancy. Its failed cases began during the initial rise.

Pressure20 reuses Interrupted for a failed sustained hold identified by [settled moving receipts](../../Perception.hpp). The previous presented side owns the result. A release, lingering pressure or lost readiness by itself cannot create an interruption. With no command in progress, [targetPose](../../CombatPose.hpp) contributes no directed goal. [Brace](../../Brace.inl) still releases the previous guard through its existing signals. A missing directed trajectory must still fail.

## Adversarial acceptance

1. Test H and O at end minus one, end and end plus one. Feed a protected cuff and an exposed contact in both orders. Require the existing 46-sample recovery including the contact sample. Hold continuously, then repeat with a new edge during recovery. Neither may grant an early return, issue a new cost or bank a retry. Controls include a clean block, a caller change without a receipt and a release.
2. At the first available interval vary arm capacity independently. [Rig](../../Rig.cpp) reads bilateral capacity and [Admission](../Admission.hpp) requires arms above 0.44 for H or 0.39 for O under this profile. The CPU case checks equality, one representable value above it and full readiness. It also compares the fresh caller’s confirmed receipt with the held-only path. Recheck actual measured paths, asymmetry, form and burst on the loaded character.
3. Keep [receiver-side timed overload](../../NellInjury.inl) separate from a mixed failed hold. Confirm one typed credit and one load against its serial, the actual contact side and both supports. Preserve the single effort integration in Rig and retain the committed motion even when the stance fails. Ordinary held contacts use protection after wear. Extending the timed overload graph to every block would change this policy.
4. Review the same input sequence in live play and the native replay at normal distance. Mute audio, hide labels and ask which side yielded, whether the defense held, and when the first new action began. Compare answers with contact serial, guard mask, loss, actor motion, readiness and the actual presentation timestamp. Record occluded cases as unreadable. A discrepancy that only becomes apparent from debug text remains a visual failure.

## Result and open visual question

The same isolated test receipt (normal impulse 32.559 N·s) produced 617 lost points exposed, 130 with passive coverage, 39 on a held block and 617 with failed protection. The mixed series cleared only after the existing 46 samples. This is game policy at the authored profile, independent of physiological response time. The timed return has a separate credit and mechanical response.

In [TrialC04 J](../../../Previews/Reviews/Combat/TrialC04/applause-j.mp4) versus [no input](../../../Previews/Reviews/Combat/TrialC04/applause-none.mp4), sampling odd frames 53 through 75, the hand clears the opponent’s face earlier on J. A diagonal forearm lingers on the idle side. Both silhouettes still suggest raised arms afterwards. These recordings predate the held-response fix and concern a different input. They show why the result still needs review at ordinary scale.
