# Waking a resting support when traction changes

## Observed gap

[Active contacts](RigidSolver.hpp#L250) ask the coating ledger for the current dry-friction multiplier. [The inactive path](Rigid.hpp#L210) can legitimately skip an asleep island. Changing only that multiplier therefore provides no route back to the active solve. A dry block resting on a slope can remain motionless even if its current wet contact would no longer support the tangential load. The earlier [incline control](../tests/RigidTest.cpp#L1139) explicitly woke a spatial region before testing wet sliding. That established the moving solve but could not verify automatically changed exposure.

## Evidence and adoption

- [Drake’s dry friction model](https://drake.mit.edu/doxygen_cxx/group__friction__model.html) gives the static Coulomb bound on tangential force for a known normal load. Integrating both over the same short interval gives the same inequality for impulses under fixed contact orientation. An equilibrium contact already inside the new friction cone can remain asleep. Exceeding the cone calls for another full solve. A limiting impulse alone does not prove motion, since a multi-point support can redistribute its traction.
- [Widnall and Peraire, Work and Energy, pp. 4–5](https://ocw.mit.edu/courses/16-07-dynamics-fall-2009/6c3adbdf48feaf3580731511ee9cb776_MIT16_07F09_Lec12.pdf#page=4) separate gravity, support and friction for an inclined block. Our control below the dry limit compares subsequent speed against g × (sin θ − μ cos θ) × elapsed seconds. The slope is a measurement fixture. The runtime criterion never assumes a world-up axis.
- [Catto, Simulation Islands, Sleeping and Waking](https://box2d.org/posts/2023/10/simulation-islands/) describes propagating activation throughout a connected component. [Jolt’s TwoBodyConstraint](../../../JoltPhysics/Jolt/Physics/Constraints/TwoBodyConstraint.cpp#L23) joins affected dynamic bodies and excludes a shared static or kinematic anchor from connecting unrelated towers. [Jolt’s material setter](../../../JoltPhysics/Jolt/Physics/Body/BodyInterface.cpp#L936) changes the body’s friction field. [Its shape-change API](../../../JoltPhysics/Jolt/Physics/Body/BodyInterface.cpp#L328) separately handles cache invalidation, bounds and optional activation. We use the existing island wake for an invalid load and preserve independent sleepers on a shared floor.
- [The earlier coating research](SurfaceResearch.md#friction-water-and-loose-solids) records the limits of wet and particulate multipliers. These are authored response factors. A real rough interface has local pressure variation, drainage, hysteresis and distinct static and kinetic response. The solver currently uses one effective Coulomb coefficient.

## Support and event data

[The solver](Rigid.hpp#L19) exposes final remembered contact impulses only on a new sleep edge. A support contains both local arm vectors in m, the world normal and a contact impulse J in N·s. [Capture](Grip.hpp#L249) reconstructs the signed receiver charts and obtains their current material, exposure and wet film. A changed origin alone cannot invalidate those local keys. A loaded contact with normal n and positive reaction N = J · n needs a coefficient at least |J − Nn| / N. Our active multiplier uses a geometric mean of two receiver ratios. For dry friction coefficients μₐ and μᵦ and ratios rₐ and rᵦ, the comparison becomes

```text
demand = |(J − Nn)/N|² / (μₐ μᵦ)
available = rₐ × rᵦ
```

The stored demand is capped by the contact's original available response. A change below this level, allowing a small relative float tolerance, wakes its island. No force, velocity or displacement gets injected by this test. The regular solver receives the actual film and friction after waking. Doubling mass alone cancels out of the ratio. Incoming water momentum and changing inertia remain separate [porous mechanics events](PorosityResearch.md).

The [lower bound](Grip.hpp#L113) multiplies the minimum possible finish, wear and loose-material factors on each side. A site with insufficient demand to exceed that bound cannot be unseated by a coating change and creates no persistent entry. Flat unloaded contacts are the common control. Pitched members, externally loaded contacts and a stack with lateral demand all use the same branch. Exposure can change only a site open to weather. Shelter geometry changes require a scene wake and recapture.

[Committed deposits](Coating.hpp#L92) and [mechanical changes](Coating.hpp#L146) report a changed chart. A bounded lookup [matches that exact key](Grip.hpp#L188) before queuing a support. Multiple changes before the next solve consolidate to one read of the final retained layer. An unrelated nearby mark does not wake the island. [The pre-solve barrier](Coating.hpp#L45) reads only queued charts unless weather changed for exposed contacts. No global simulation job advances a waiting support. Unchanged weather without pending edits performs constant work.

Capacity covers four points for each of 1,536 simultaneous contact pairs. Across independently sleeping regions a full cache can retain overflow member IDs, reported by [untracked()](Grip.hpp#L177). Those IDs receive a conservative wake at the next relevant edit or exterior change. There is no unbounded queue. Dormant chart anchors are rebuilt on new sleep edges. The cache is part of the material state copied for replay. Its digest covers point identity, exposure, loading threshold and pending data. A transient contact cache and an enduring [surface deposit](SettlementResearch.md) have different lifetimes.

### Pressure and shear on a contact patch

The original isolated run failed the light-rain control. The dry 45% grade used an imposed dry coefficient of 0.5. A film fraction of 0.01 on the two glass faces gives 0.49805, still above 0.45. The first criterion treated the final impulse at each contact corner as an indispensable local force. Sequential contact solves can leave self-equilibrated shear around a pressure patch. Losing the ability to carry that one distribution does not establish that the contact lost its ability to carry the same force and moment.

[Caron, Pham and Nakamura, Proposition 1 and Fig. 2](https://arxiv.org/pdf/1501.04719#page=7) show the relation between distributed traction and vertex forces on a convex polygon. [Proposition 2 and Eqs. 13–14](https://arxiv.org/pdf/1501.04719#page=8) distinguish constraints on total shear, pressure location and twist for a rectangular surface with linearized cones. [Jolt’s planar friction update](../../../JoltPhysics/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L1722) likewise treats a friction budget for the patch and a separate angular constraint. Our contacts can have different local grip factors and circular Coulomb bounds. We use one constructive alternative that keeps every normal reaction and the resultant force and moment fixed. It need not find the best distribution possible.

Let pᵢ be the positive normal impulses, tᵢ the tangential impulses, and rᵢ the signed offsets from a reference point in the plane. Set c = Σpᵢrᵢ/Σpᵢ, m = Σtᵢ/Σpᵢ, aᵢ = n × (rᵢ − c). Seek alternative tangential impulses

```text
w = Σ aᵢ · (tᵢ − pᵢm) / Σ pᵢ|aᵢ|²
tᵢ′ = pᵢ(m + w aᵢ)
```

Here w has units of m⁻¹. The pressure-weighted offsets sum to zero. The first term therefore carries the same linear impulse and the second term carries the same torsional impulse about c. Planarity rules out a changed tipping moment. Keep the original witness for a nonplanar patch, a degenerate moment arm or a candidate exceeding an original pointwise friction bound. The alternative changes only the threshold for waking the solver. No stored contact reaction, integrated momentum, wear or work changes.

A point at the bound can still require a conservative wake before the entire support would slide, particularly with unequal grip. The new control narrows a uniform wetting threshold to ±0.005 in wet fraction. At 45% grade on glass, a uniform glass receiver should reach the limit near 0.25641 film. Changing the body to iron changes that crossing. Full wet exposure remains an independent kinetic check.

## Controls

[A synthetic pressure patch](../tests/SettlementTest.cpp#L372) separates self-equilibrated radial forces from applied torsion and rejects a warped patch. [The slope test](../tests/SettlementTest.cpp#L448) exercises signed local coordinates and the real World-facing coat, solver and Registry. A control changing only the friction callback receives zero active queries after sleep. Flat ground sees 101 film levels. A covered slope, full snow cover, a light wet change and a copied pending exposure remain separate cases. The same 45% grade and 0.5 dry coefficient are exercised on two different bodies and a glass support. [The chart test](../tests/SettlementTest.cpp#L533) changes one remote patch on the same receiver, then loads the real sleeping footprint. Both copies must react identically to the pending edit. These numerical checks do not establish integrated World delivery, recorded motion or frame time.

The isolated Apple Clang C++20 unit ran with `-O3 -Wall -Wextra -Werror`. It includes the new cases, unchanged earlier deposit and contact controls, and all 35 rigid groups.

```text
traction radial 0.080000006 to 0, torsion 0.25999999 to 0.18000001, warped rejected
traction demanded raw 0.999998569, balanced 0.810000062, alternative 1
traction threshold wet 0.25640869, stable 0.2514087, moving 0.2614125
traction material 12, 4 vulnerable points, wet expected 0.25943255 m/s measured 0.25943258 m/s
traction demanded raw 0.999998927, balanced 0.809999824, alternative 1
traction threshold wet 0.277668, stable 0.272668, moving 0.28267181
traction material 13, 4 vulnerable points, wet expected 0.23322402 m/s measured 0.23322399 m/s
traction local notices 4, dust speed 0.000541307032 m/s, cache 362544 B
```
