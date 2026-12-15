# Status sources and recovery policy

14 December 2026. This pass traces the checkout and the separate Loaded15A candidate in source. A route to settlement is evidence of eligibility. It leaves the frequency, visibility and success of each encounter unmeasured.

## Which effects reach the recipient?

[CampaignType and Procession](../../Procession.cpp) select these encounter routes. The actual contacting feature matters.

| Effect | Authored route | Consequence at 120 local units per second |
|---|---|---|
| Poison | 4, [Ash](../../AshContact.hpp) and [its tagged feature](../../AshAnatomy.hpp) | 6 s, loses 2 points per unit |
| Vampirism | 3, [Vow](../../VowDrive.hpp) through [encounter contact](../../EncounterContact.hpp) | 12 s, loses 1 per unit. A confirmed reply can additionally recover one third of actual opposing loss, capped at 500. |
| Curse | 22, [Court mask](../../CourtContact.hpp) | 8 s, suppresses ordinary reply gain. Quiet recovery remains available. |
| Chill | 30, [Ferry wave](../../FerryContact.hpp) in a basin | 5 s, quiet gain falls from 3 to 1 per unit. |

An effective new hit passes through [Injuries](../../Injuries.hpp) and [settlement](../../Damage.hpp). [CombatCover](../../Graph/CombatCover.json) reads protection after wear. A braced block or sufficient remaining coverage suppresses the tag. A tag can arrive even if points round to zero. A repeated tag refreshes its own timer. Distinct timers coexist and both drains add. Quiet gain waits for both drains and the quiet delay to end. Positive life requires rest for passive gain. Zero can earn one get-up quantum under pressure.

[Nell](../../NellInjury.inl) sends a typed credit request before consuming the new incoming packet. A fresh confirmation can spend prior credit once. Only [a turned spell](../Delivery.hpp) supplies resonance. A matching active tag clears alone and spends the opportunity without healing, even if Curse would have vetoed a normal gain. Ordinary contact returns lack resonance. [Environmental arrivals](../../Impact.hpp) explicitly exclude tags.

No live detached spell or hex producer was found in the reviewed checkout. The separate Loaded15A candidate's Combat/Courier.hpp authors a Curse spell. That opens a potential Curse cleanse only. Poison, Vampirism and Chill lack matching authored returns. [Detached controls](../../tests/CombatDeliveryTest.cpp) exercise synthetic branches. No player-facing indication of the four individual timers or redeemable points was established here.

## Policy and checks

[CombatVitality](../../Resources/CombatVitality.json) supplies the current values through one read-only native UUID record. [Vitality](../Vitality.hpp) uses the same rates for local deadlines and aggregate settlement. The 10,000 point scale, 120 units per second, 65,536 subdivisions and [ORCP](../../Cast.cpp) field order stay fixed. The eight vitality words and separate fractional remainder contain no resource pointer. Changing values later can invalidate timers or alter replays and needs a compatibility review.

Retain the independent literal rates in [the prefix oracle](../../tests/CombatPolicyTest.cpp). Check all 16 combinations, refresh one unit before expiry, repeated serial, full blocked versus half ordinary credit, and the 500-point cap. Compare a turned matching Curse under simultaneous Vampirism with a mismatched return and a later valid reply. Compare [rest across reload](../../tests/RestResumeTest.cpp) with uninterrupted play at fractional boundaries. See the isolated owner checks below. The loaded motion and clarity of each cue require separate review.

The exact digest comparison uses quarter units. At 144 Hz the first interval advances 54,613⅓ subdivisions. The owner retains the rounding remainder internally while ORCP 8 stores 54,613. By arithmetic, two such intervals can leave 43,691 subdivisions continuously versus 43,690 across a save. This pre-existing limit motivates a one-subdivision bound for that fixture. The analysis gives no general equivalence guarantee for arbitrary intervals.

## References reviewed as text

Revisited [id Software's session replay, lines 2589–2622](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2589-L2622). It checks a saved consistency hash against a frame's result. [The mixed-effect fixture](../../tests/VitalityResourceTest.cpp) checks Orra's digest at credit expiry and pins independent expected words so a shared arithmetic error cannot hide behind equal digests. It reconstructs only the vitality fields and fractional phase in memory. [CastTest](../../tests/CastTest.cpp) owns the file envelope and checksum. Only Standard is authored. Run it alongside the independent prefix oracle.

[PlayStation, Bloodborne, The best defense](https://blog.playstation.com/2015/03/23/bloodborne-24-tips-for-survival/) describes a brief chance to regain points through successful contact. [Ubisoft, Shadows, Afflictions](https://www.ubisoft.com/en-us/game/assassins-creed/news/1uXFMBPEpXS1vSH7lPICnN/assassins-creed-shadows-deep-dive-into-progression) describes buildup before activation. Immediate refresh here can suppress rest indefinitely. Measure repeated exposure before adding a buildup rule. [Square Enix, White Mage, Esuna](https://na.finalfantasyxiv.com/jobguide/whitemage/) describes single-effect removal. Orra's matching return, forfeited credit and numerical values are original gameplay choices.

## Natural expiry and earned phase

15 December 2026. Follow the deadline and the authority to rest separately. [ns-3 events](https://www.nsnam.org/docs/manual/html/events.html) describes advancing simulation time to the next event, distinct from the cost of running the event. [id Software’s consistency check](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2589-L2623) motivates comparing the saved result as well as the immediately visible state. Neither defines an Orra rate.

Deny rest with 1,000 points lost and Poison. Compare 6.03125 seconds with six seconds followed by 15 intervals of 1/480 s. Both schedules end with 7,560 points. Before the correction the larger step kept 49,152 subdivisions of a local unit from the unused tail. After rest began, the first 1/480 s then gave one schedule three extra points. Clear the unearned remainder when the final deadline expires. A pause commanded while rest was actually contributing preserves the earned phase.

[RestPartitionTest](../../tests/RestPartitionTest.cpp) checks poison, the quiet delay, recovery from depletion, rounding and an interrupted earned fraction. The version with ORRA_REST_CHECKPOINT also uses Cast to reload the original ORCP 7 and 8 layouts in a private directory. No new saved field is required. An older checkpoint cannot distinguish the origin of an already saved fraction. Subdivision rounding compensation below the stored precision remains transient. See [recorded logs](../../../Saved/OrraMetal/Combat/Interception/Read23A) for the executed cases.
