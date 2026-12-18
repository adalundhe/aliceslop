# Standalone engine work

Read [the project rules](../AGENTS.md) and [the id Tech review](IdTech.md). Follow the project’s original asset, movement, reference and job serialization rules. Keep the Unreal project independently runnable.

- Review engine changes adversarially against the public id Software sources in the review. Distinguish historical code style, published engineering principles, and local choices. This is original engine code in the orra namespace. Preserve independent interfaces and avoid vendor code, game data and branding.
- Make update order explicit. Give the simulation sole ownership of time, contacts, physiology and progression. Capture input at fixed ticks, replay it through the same implementation and identify the first divergent tick. Never let tests, shortcuts or movies write live saves.
- Keep frame costs and residency bounded. Avoid hot allocations and redundant work. Profile on the target Mac at the actual resolution. Report presented intervals, GPU cost, peak memory, stalls, sample counts and discarded frames separately from export cadence. Verify changes at the worst cases, including streaming boundaries, portraits and dense streets.
- Use explicit units, const queries and small interfaces. Use the local formatting profile on C++ changes. Compile with warnings enabled. Check negative inputs, regression fixtures, the visible result and the first and last frames. Document outstanding failures with reproduction instructions.
- Share new 60 Hz movies, stills and measurable results at meaningful milestones. State the revision, rendering conditions, limitations, reductions and whether the run used live input, replay, scripted tests or a diagnostic. Keep progress and unresolved evidence in [GOAL.md](GOAL.md).

## Character review

- Every enemy and boss must be distinct. Show a lineup at a shared scale, then compare silhouettes normalized for height, unlabelled. Check anticipation, threat, contact, recovery and the response to a miss in motion. Identify the closest lookalike and record the difference in construction, support, motion and fight. Reject a design if removing its colour, trim or effects makes it interchangeable. Leave heads free of draped cloth.
- Compare enemy materials and lighting against hostile encounters in Resident Evil Requiem and Lies of P. Include Bloodborne for shape and mood. Use Death Stranding 2 as a realism and light reference. Keep protagonist portraits with Nell’s review. Evaluate each at normal play distance, in a moving close view and against shadow. State the actual references and evidence examined, the failures, changes and remaining defects. A higher triangle count or a passed build cannot establish art quality.
