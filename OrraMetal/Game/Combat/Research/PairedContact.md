# W9 paired contact review

The [fixture](../../tests/PairedContactTest.cpp) checks the owner, time, motion and material requirements of `Exchange::paired`. The initial source review used W8. The nine focused checks in EntryB and the 21 command trials in W9liveA exercised the change on the CPU. See [the control data and visual limits](Countermotion.md) for the scope of each claim.

## Why an active action can lose or duplicate work

In W8, `Exchange::commit` suppresses a passive reciprocal for **any** Carried site during an active command. `HandReceiver::advance` can credit only eligible faces on the retained connected span. A disconnected piece of trim, an unavailable span, empty history or an already paid stroke can leave the attacking side with no reciprocal record. If the directed query succeeds on the same physical crossing, `Exchange::direct` instead solves a second standalone load with a new serial. `ApplauseFlex::receive` uses proximity in two coordinate systems to discard one load after publication. It cannot repair independent work budgets or distinguish nearby charts on identical materials.

The two queries currently observe different endpoints. `ApplauseHunt::advanceBound` gathers the incoming candidates before arrest, then updates the palm state. `Procession::inherit` observes that modified state for the outgoing query. A different answer after arrest is possible even with identical triangle data. No live incidence rate is established.

## Ownership

1. Gather at most two incoming palms and one directed winner on the same unrestrained interval. Keep the previous settled endpoint and both current roots. The attacker's coverage window, directed window, present geometry and usable geometry remain separate filters. A disabled surface can still receive a contact.
2. Use one immutable crossing for a shared entry. Carry the local sample revision, both entity generations, stroke, side, original corner offsets, receiving resource identity and entry occurrence. Revalidate at commit. A preserved instance number cannot authorize a replacement body. Keep an already paid command spent through a cut. Discard query history and pending reservations.
3. `SurfaceSweep::first` clips at the local opening time. Reconstructing a root in a different coordinate frame can change its float representation. Reuse a root from a common interval and basis. Corner equality alone cannot distinguish a second entry of a deforming pair. A reservation without a matched entry grants no credit. A missed reservation must leave independent candidates available.
4. Reduce by physical fraction, then fixed side and original feature order. Existing equal-time incoming precedence and detached arrivals retain their ordering rules. Commit on the owner only. A confirmed turn keeps its existing exclusive reply. A passive pair retains its graze. A common directed entry uses one incoming solve, one serial, opposite impulses, one split work budget and one support update. Only the outgoing endpoint carries the stroke. Reserve capacity and validate both endpoints before mutating either. Spend the stroke only after effective publication. An unrelated later arrival still receives its passive response.
5. Preserve `NellInjury.inl` ordering. Acknowledge the successful reply before applying simultaneous incoming wear. `Injuries::accepts` would reject an equal serial after the incoming write. The ordinary freshness check still permits the incoming endpoint once after confirmation. The two sites own individual marks. A single serial lets audio recognize the pair.

## Test contract and limitations

| Geometry or state | Expected result |
| --- | --- |
| One shared entry at 1/2 with tangential motion | One serial, opposite impulses, shared work, one credit, one incoming result and no repeat |
| Same command at a later independent entry, including replacement of either owner after payment | A passive graze and no new credit |
| Active command stopped 0.25 cm short of the active sheet after crossing trim | One passive contact |
| Distinct trim and active contacts at 7/16 then 1/2, or 1/2 then 9/16 | Both survive with increasing serials. Only the active one gets credit |
| Inactive or unavailable command | Passive reciprocal only |
| Either owner replaced between reservation and local palm stamping | No writes, and motion history must restart |

These times come from linear moving triangle fixtures in centimetres. `closingFaceEntry` computes each crossing, and `DirectedSpan::fit` selects the connected sheet. The test supplies only the chart data required downstream of the sweeps. It does not load an asset or exercise the live producer sort, pose capture, support integration, draw path or recording.

The later trim case represents an incoming window opening after the directed entry and before trim. The two independent-contact fixtures assume both trajectories remain valid through the sampled interval. Recheck later candidates if an earlier physical correction replaces the remainder of a trajectory. For integration replay, vary producer discovery order, include a tied second palm and an intervening detached arrival, then compare both ledgers, the support digest, and the first differing local event. A rejected reservation, stale address, or full queue must leave no partial payment.

## Engineering evidence and limits

* [Box2D Simulation, Contacts, contact point id and speculative contact](https://box2d.org/documentation/md_simulation.html) describes feature indices used to match cached points. Its solver can intentionally create separated speculative points. The local rule requires actual closing geometry before an effect can be paid.
* [Jolt ContactListener, ContactManifold and OnContactPersisted](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Collision/ContactListener.h#L104-L111) warns that changing topology can reuse a subshape ID. Retaining original submitted corner offsets is useful only with the correct resource and owner. [Unity Entities, Entity remarks and Version](https://docs.unity3d.com/Packages/com.unity.entities@1.0/api/Unity.Entities.Entity.html) documents the distinction between a slot and its current generation.
* [Erin Catto, Determinism, Multithreaded Determinism](https://box2d.org/posts/2024/08/determinism/) explains why parallel contact discovery order can vary even with synchronized appends. A stable owner reduction across the bounded candidates is a local choice. [id Software, DOOM 3 Session.cpp lines 2573–2622](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2573-L2622) applies recorded commands through the same game step and checks a consistency hash. Here the proposed comparison point is the local exchange after publication.

The choice of equal work shares, the single-credit policy and the contact windows belong to this game. These sources supply no calibration for those choices.
