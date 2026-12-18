# Dodge, guard, block and parry

**Guard is an ongoing commitment. A block is a contact result.** A dodge can fail to clear contact. A parry can succeed without interrupting the next action. Keep mitigation, loss of guard and the opponent’s opening independently observable.

## Where the games differ

| Official source inspected | Relevant distinction |
|---|---|
| **Sekiro** · [FromSoftware manual, 弾き and HPと体幹, Japanese](https://www.fromsoftware.jp/manual/sekiroshadowsdietwice/ps4/basic.html) and [Activision, Safety Roll](https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics) | Guard accelerates posture recovery. Timed deflection pressures the opponent’s posture. After a break or knockdown a separate recovery input can shorten exposure. |
| **Lies of P** · [1.3.0.0, Balance and Content Improvements and Bug Fixes](https://www.liesofp.com/en-us/news/patch-notes-version-1-3-0-0) | Rising Dodge became a default ability. The update extended some enemy stance breaks and fixed trap contacts that bypassed guard. One dodge modifier combination had restored stamina too early. These changes concern three different recovery rules. |
| **Assassin’s Creed Shadows** · [Dodge, Block and Unstoppable Attacks](https://www.ubisoft.com/en-us/game/assassins-creed/news/1zutGco21KjZ5PUe6EYnpf/assassins-creed-shadows-combat-gameplay-overview) and [1.0.6, Nightmare](https://www.ubisoft.com/en-us/game/assassins-creed/news/5qj66bYuntViG1YiqYlNJn/ac-shadows-title-update-106-release-notes) | Only Yasuke has sustained block and a delay after the second dodge. An unstoppable event can lose force yet break guard. A perfect dodge can create vulnerability in the overview. Nightmare removes vulnerability from dodges and parries and gives imperfect parries partial mitigation. |
| **God of War Ragnarök** · [Blocking and dodging](https://www.playstation.com/en-us/games/god-of-war-ragnarok/god-of-war-combat-refresher-course/) | A yellow cue permits a parry but breaks an ordinary block. Red and double blue exclude both. The guide distinguishes a sidestep from a roll and calls out reduced mobility while guarding. |
| **Bloodborne** · [Combat Strategies, Build a combo](https://blog.playstation.com/2015/03/23/bloodborne-24-tips-for-survival/) | A hop or roll counts as a move in a combo and changes which follow-up is available. |
| **Devil May Cry 5** · [Capcom, Dante’s styles](https://news.xbox.com/en-us/2019/03/20/capcom-shares-secrets-devil-may-cry-5/amp/) | Trickster provides displacement. Royalguard separates blocking and timed defense from a subsequent release. The article gives no numeric costs or input windows. |

## Decisions and contrary cases

A fresh edge can request a timed return. A held side can maintain a guard. When two threats arrive, the first qualifying surface settles the single offer. Incoming contacts that remain in the batch keep their own effect, site and serial. A bare hand meeting the caller before an available cuff denies that return. A detached spell or moving projectile has a source identity but no adjacent attacker to push back. A successful turn of such a contact cancels only the intercepted payload. The fictional firearm and hex deliveries require a different defense.

A successful parry can break support in this game. That is a deliberate difference from the reliable posture protection players can earn through repeated accurate deflections in Sekiro. Preserve the player's success on the contact already won. The consequence belongs to the stance going into the next action. Check that a weak or tired guard visibly gives way, that the forced recovery ends, and that the next input has a fair independent chance. If an ordinary well-supported return consistently costs the next unavoidable hit, revisit both the pressure distribution and the attack cadence before changing one opponent.

[GuardLoad](../../Graph/GuardLoad.json) consumes the impulse magnitude, supported mass, arm and leg capacities, effort form and burst, equipment integrity and support. [GuardResponse](../../Resources/GuardResponse.json) holds authored tuning. Newton seconds divided by kilograms gives a speed scale. A nonlinear load response and its interruption threshold are design choices. Only the physical integration consumes the signed impulse. Suppressing a downward movement while planted still records constrained momentum. The force through the arm need not disappear when the feet hold.

[Catto, Solver2D](https://box2d.org/posts/2024/02/solver2d/) separates velocity impulses from positional correction. [The Doom 3 BFG rigid body implementation](https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/d3xp/physics/Physics_RigidBody.cpp#L996-L1002) provides a source-level comparison for applying a reaction to the other participant. Our authored, suspended hands have their own moving pivot and may be displaced by player action. The player's recoil is accumulated once alongside ongoing movement. A cap applies to the new velocity change. The full input, constrained and limited shares remain measurable. The particle, audio and pose consumers cannot inject the impact again.

[Adaptation to slips in professional dancers](https://pubmed.ncbi.nlm.nih.gov/37027960/) and [anticipated versus unanticipated cutting](https://pubmed.ncbi.nlm.nih.gov/31179836/) inform the need to test support and redirection independently. They do not calibrate a human injury threshold or authorize an automatic dodge. [Evasion](../Evasion.hpp) admits a request against support, current activity, equipment and existing muscle capacity. Authored roll and step lengths are 112 and 69 local 120 Hz samples, approximately 0.93 and 0.575 s. Actual evasion depends on the path, clearance, recovery and the moving geometry. A successful admission alone confers no invulnerability.

## Pre-refinement controls

These measurements belong to the earlier sampled surfaces. Preserve them as historical controls. A change of the first touching surface can change all later motion.

| CPU route | Returns | Incoming | Peak root travel in cm | Player health out of 10,000 | Other health |
|---|---:|---:|---:|---:|---:|
| [G2, unopposed](../../../Saved/OrraMetal/Combat/Interception/G2.log) | 0 | 4 | 18.655 | 6,963 | 8,138 |
| G2, F on each approach | 4 | 0 | 15.716 | 10,000 | 3,008 |
| G2, H O O H | 4 | 0 | 2.474 | 10,000 | 3,528 |
| [G3, held focus with H O O H](../../../Saved/OrraMetal/Combat/Interception/G3.log) | 4 | 0 | 1.967 | 10,000 | 3,721 |

The final vertical component for G2 F was −83.485 N·s. The guard broke on that accepted return. The G3 focused route first struck the carried surface near (70.56, 41.69, 124.01) cm. Freezing the same input without the focus interval would test a different approach. The health result alone cannot distinguish a well-read impact from an apparent miss.

[RecoilTest](../../tests/RecoilTest.cpp) checks grounded and airborne accounting, a reversed impulse and pre-existing motion. [ParryTest](../../tests/ParryTest.cpp) checks independent histories, confirmed return and no residual drift. [CombatDeliveryTest](../../tests/CombatDeliveryTest.cpp) checks direct and detached outcomes. [CombatAdmissionTest](../../tests/CombatAdmissionTest.cpp) checks admission. Measure full-body support, recovery and loss of contact in actual play separately.
