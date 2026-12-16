# Static contact tiles

14 December 2026 · [TileTest](tests/TileTest.cpp) matched 6,718 brute-force comparisons, including 6,400 cells in one 80 × 80 m sweep. See the [integration ledger](Environment.md) for the conditions and performance limits. The source fingerprints at the end identify the design baseline.

## What the query returns

One metre in XY selects every physical boundary whose **closed** XY projection touches that tile, including edges and corners. The result contains the original local centre, half extents, Z, matter and lamp exclusion height. A segment of canal, its bed, an underground drain, paving, bridge deck and an upper rail can all occupy the same horizontal metre. Consumers apply their own Z interval and material tests.

`City::forEachBoundary(tile, visit)` supplies `(const Parcel&, uint32_t index, const Boundary&)`. The index is zero-based in `city.boundaries(parcel)`. The order is the committed row-major parcel sequence and then source order within each parcel, independent of cache slot and worker completion order. A query outside the world, outside the committed page or before the first stream is empty. A miss in an unloaded region says nothing about permanent absence.

**Scope matches Physics/District.hpp.** Include only committed LOD 0 and 1 physical source records. Keep water and solids. Rendering, weather cover, movement-only walls, dynamic bodies and effects have other owners. A distant paving proxy at LOD 2 or 3 cannot become a physical hit by entering the frustum. Lighting may independently index visible detail at every level. The source is Mason's existing physical boxes. Decorative beams, foliage and tessellated roof triangles acquire no new contact shapes.

The builder reads the same coordinates as District. The physical origin is `(p.x, p.y) × 5000 cm`. A western or southern render mesh can use the *opposite* corner. Never apply that mesh offset to a local boundary. Never clamp to the owning 50 m square. The Bell Street fixture at local (−4020, −447) cm belongs to parcel (0, 0) even when a query at tile (−41, −5) lies outside the contiguous physical parcels.

## Edges, order and storage

- A point address uses signed floor division. A shape spanning local centimetres [a, b] touches columns from `ceil(a / 100) − 1` through `floor(b / 100)`, inclusive. For a = 0 and b = 100 the answer is −1, 0, 1. A query for a single point in that metre still has one owner. The extra incident columns belong to shape overlap.
- Compute the lower column via `−floor(−a / 100) − 1` using the same signed floor as the upper. Add the parcel's integer metre offset afterwards. This preserves the source's small local fractions at distant addresses. Clip only to the world, X [−10000, 9999] and Y [−7500, 7499]. Public integer keys outside the world are rejected before coordinate arithmetic.
- Build a page after all pending parcel writes, immediately before the active swap. First measure the envelope and total incidences. Count per cell, convert counts to exclusive ends and fill backwards from those ends in reverse source order. Each end then holds its start. A sentinel closes the final range. This limits temporary work to the result page. No list sorting, per-cell heap allocations, neighbour scan or reference-count change during query.
- One reference packs the 8-bit slot and 24-bit raw index. The current capacity is 242 slots. A static assertion guards slot growth and runtime checks reject excessive records or page offsets. These are **transient addresses**. They have no persistence across commits. The published page contains indices only. A snapshot shares the immutable page and uses its own cache for dereferencing. All pre-existing City copy costs outside this page remain.
- Let S be the physical boundary count, D the number of cells in the resident envelope and R the sum of closed footprints in cells. Build work is O(S + D + R), queried work O(1 + k) for k returned records. A sweep over an 80 × 80 cohort costs O(6400 + returned incidences). The word payload is 4(D + 1 + R) bytes. Example arithmetic for four 50 m parcels along each axis and no protruding shapes beyond the perimeter is 202 × 202 = 40,804 cells including closed outer seams, or 163,220 bytes of directory before references. Actual overhangs and orthogonal extents change this value. A global dense directory would cost 1,200,000,004 bytes just for offsets.
- Changed commits use one shared page creation and one vector resize. Checking `use_count` to mutate the old page would compromise snapshot isolation. Consecutive queries in the same window require neither allocation nor rebuild. Live old and new pages can coexist during commit and retained recordings may prolong lifetimes. Explicitly measure peak memory and time. The single rectangle assumes the current contiguous local cohort and authored finite parcel-scale inputs. A future remote satellite parcel or unusually long physical surface could make D or R grow sharply. If that becomes a real case, partition at source into local pages and measure the additional indirection.

## Physics and runtime handoff

A box spanning many cells repeats across separate calls. For a multi-cell collection, deduplicate by source parcel and raw index **within the committed snapshot**, then restore source order if constructing an ordered scene. A per-job scratch bitset or generation stamp is a candidate to measure. Do not mark immutable geometry. District currently assigns **one-based ordinals separately for water and solids before culling**. The tile's raw index must not replace those ordinals. If consumers need constant-time translation, compute the material-class prefix once per parcel at construction, preserving the existing physical keys. No persistent ID should use a cache slot.

Build slots privately in bounded parallel jobs. Join before commit, then allow concurrent const readers of a stable snapshot. The shared pointer protects page lifetime. It does not synchronize readers of a City concurrently being streamed. Do not retain a callback reference across a stream or mutate a City from its own visitor. The existing cache and stream remain under their owner's serialization.

Static geometry bypasses entity scheduling and the visual graph. Keep lightweight entities and components for interactive state. The user specifies immutable, strongly typed composable effects for communication between them, with visual graphs lowered to native C++. Emit changes at the owning consumer after publication. No global tick, polling task or per-tile actor belongs in this index. Timed integration remains local to the systems that require it. Continue researching on each change and carry these constraints into subsequent handoffs.

## Adversarial checks

Link `tests/TileTest.cpp` with City.o in the same project rule as ShelterTest. The fixture uses assertions and requires those to be enabled. The independent oracle enumerates the committed physical sources and compares each returned identity, order, matter and referenced address against closed local coordinate inequalities. It has no access to the directory. Its scan is test work only.

| Probe | Regression sought |
| --- | --- |
| First and last valid tile, signed fractions, unrepresentable inputs, invalid flat indices and outside-world neighbours | Truncation toward zero, aliasing or overflow before rejection |
| 80 × 80 around Bell Street and all four paving corners touching the origin | Missing closed edges, false duplicates, wrong physical origin west or south |
| X = ±1249 and ±1251 cm, then move to (10000, 10000) cm | Slot churn, wrong order, a missed distant overhang or a rendering-only proxy admitted as solid |
| Lily Quay tile (122, 25) and adjoining reaches | Lost iron or wood, canal and sewer collapsed into one surface, dropped matter |
| Four remote world corners then return to Bell Street while retaining an earlier copy | Incorrect clipping, stale IDs, invalid borrowed references or a previous page overwritten |

The matter probes explicitly demand Stone, Wood, Iron and Water. Glass stays available through the generic source comparison. No dedicated Glass contact was found among the decorative panes inspected. A material rendered as glass alone is insufficient evidence of a physical glass boundary.

Before accepting, run the fixture and current City, River, Shelter and Physics tests serially. Repeat the ±1250 cm streaming reversal cold and warm, densely populated streets, court and quay across LOD edges. Measure committed page bytes, peak resident footprint, worker join time, stream tail latency, per-query and batch cost with duplicates counted, and allocation count. Compare the exact ordered District collider and liquid IDs before and after consumer integration. A passing tile test alone cannot establish physical parity or frame budget. Verify the live native 3840 × 2160 path at ≥30 fps, record 60 Hz review footage independently and check frame timing, contact and continuity in gameplay and replay.

## Sources and scope

- [Lagae and Dutré, Compact, Fast and Robust Grids for Ray Tracing, §§3.1–3.2](https://graphics.cs.kuleuven.be/publications/LD08CFRGRT/LD08CFRGRT_paper.pdf#page=3) describes compact ranges and decreasing prefix offsets during construction. The adaptation here stores source identities for XY box overlap, keeping distinct Z levels. Its traversal and performance results do not measure Saint Orra.
- [id Software, DOOM 3 Clip.cpp, lines 691–774](https://github.com/id-Software/DOOM-3/blob/master/neo/game/physics/Clip.cpp#L691-L774) uses strict separation checks, broad-phase expansion and a mutable touch counter for duplicate suppression across sectors. Closed contact is appropriate here. Multi-cell duplicate state must remain local to readers to avoid writes into shared geometry.
- [Box2D, Large Worlds, Query origins](https://box2d.org/documentation/large-worlds.html) explains query-relative geometry and precision loss in large world bounds. Orra can use an integral tile offset because the physical parcels already align. No third-party physics implementation is imported.
- [NanoVDB FAQ](https://www.openvdb.org/documentation/doxygen/NanoVDB_FAQ.html) distinguishes static topology from mutable values. This smaller 2D index freezes both when published. No volumetric tree or dependency is required.
- The C++ working draft covers [contiguous vector storage](https://eel.is/c++draft/vector.overview), the [allocation recommendation for shared creation](https://eel.is/c++draft/util.smartptr.shared.create) and [shared ownership observations](https://eel.is/c++draft/util.smartptr.shared.obs). These motivate a single data vector and separate immutable publication. The number and cost of allocator calls still need target measurements.
- [Effect v4 onboarding](https://effect.website/docs/v4/onboarding) describes typed errors, structured concurrency and composability. This is a conceptual reference for the consuming system. The static C++ page has no interpreter or TypeScript dependency.

Reviewed inputs, SHA-256 prefixes before the patch. City.cpp `11b00cf39930`, City.hpp `29036f86a801`, StaticTile.hpp `be9c2f65fbf9`, Physics/District.hpp `094fef9aaa4d`. Scoped implementer, root AGENTS.md `011c49279ecf`, OrraMetal/AGENTS.md `ff1d1f600e1b`. Preserve project locking, source tracking and comparison rules during integration.
