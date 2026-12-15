# P03 · One physical result per passive contact

**Pre-fix observation.** In `Exchange::commit`, a passive crossing can queue the incoming contact and immediately publish a reversed graze with the same serial. The reverse path changes the moving mass and coupled mass. Each call to `Damage.hpp` also selects friction and restitution from its own receiver. Reversing the vectors preserves closing speed but can produce two different impulse magnitudes and two independent work budgets. A shared serial alone cannot enforce reciprocity.

### Physical evidence and scope

- [Baraff, SIGGRAPH 1997, equations 8–7 to 8–18 and Fig. 24](https://www.cs.cmu.edu/~baraff/sigcourse/notesd2.pdf#page=14) applies one impulse with opposite signs at a common point. Angular response enters through the lever arms and inverse inertia. [Peraire and Widnall, MIT 16.07, pp. 8–10](https://ocw.mit.edu/courses/16-07-dynamics-fall-2009/a867999737497c79fd8ffe97641c503f_MIT16_07F09_Lec09.pdf#page=10) derive the scalar reduced mass, momentum exchange and kinetic energy loss for a central two-particle collision.
- [Box2D 3.1.1, contact solver lines 277–329](https://github.com/erincatto/box2d/blob/v3.1.1/src/contact_solver.c#L277-L329) limits tangential impulse by normal load and applies both impulses to the two bodies with opposite signs. [Box2D’s material rules](https://box2d.org/documentation/md_simulation.html) and `Physics/RigidSolver.hpp` both use geometric mean friction and maximum restitution. These mixing rules are engine choices. Box2D solves in two dimensions.
- [Jolt’s collision estimate](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Collision/EstimateCollisionResponse.h#L26-L37) warns that an isolated estimate misses concurrent collisions. For an actual solved `physics::Collision`, consume its net impulse and nonnegative `dissipatedJ` once. Its impulse acts on `a`. A negative work field marks an unsolved query. `Physics/RigidSolver.hpp` sums signed work before the final pair clamp. Moving supports and simultaneous contacts prevent treating that value as the whole scene’s kinetic energy change.

### A sampled pair

Keep one `impact::resolve` call. For an arriving feature A and receiving site B, use the original moving mass and B’s coupled mass. Mix the two authored material responses once. The current per-site profiles come from anatomical tables. The shared gameplay point scale is a UUID resource. The reflected description supplies local presentation and response rules only. Resolve profiles at binding, pin their revision through delivery and reject missing resources. Keep each actor’s mutable state on its own components.

Let `v = vA − vB` at the crossing and unit normal `n` point into B. Skip separating contacts and stationary overlap. For positive closing speed the existing scalar model gives

```text
u = dot(v, n)                         s = v − u n
m = 1 / (1/mA + 1/mB)                 Jn = m (1 + e) u
Jt = min(μ Jn, m |s|)                 J = Jn n + Jt unit(s)
vAfter = v − J/m                      W = ½ dot(J, v + vAfter)
```

Use zero tangent at zero slip. The work identity follows by subtracting the post-contact relative kinetic energy from the initial value. With finite positive masses, nonnegative friction and restitution in [0, 1], `0 ≤ W ≤ ½ m |v|²`. This scalar approximation omits rotational coupling. Test conservation before movement caps, support constraints and collision clipping.

1. Issue immutable endpoint views from the solve. B gets `+J` and A gets `−J`. Both retain the common serial, point and contact fraction, with separate local sites, normals and slide charts. Split consumable work equally by default, assigning the remainder to the second endpoint. The split is authored policy. Pair telemetry counts W once. Never halve momentum along with work.
2. Carry the solved view with the queued record through `acceptContact` sorting. Forward it through `Entity::send` and `ContactRequest`. Compose read-only validation with `provide` and `zip`, check both endpoint generations and queue capacity before publication, then let each owner publish once. Recheck the delayed address and discard a stale delivery. A zero local response can suppress gameplay output without invalidating the pair impulse.
3. Separate physical resolution from local response in `evaluate`. Make `Observe`, `Procession`, encounter drives and `NellInjury.inl` read the solved view. Include it in replay digests. Preserve single-recipient, directed, timed-return and detached paths. No global tick or polling. Only active motion needs local integration.

### Regression checks and further work

- **Independent arithmetic.** Use two game blocks of 3 and 6 kg, `v = (4, 3, 0)` m/s, `n = (1, 0, 0)`, `e = 0.5`, `μ = 0.25`. Expect `J = (12, 3, 0)` N·s on B, the exact negative on A and `vAfter = (−2, 1.5, 0)` m/s. Work is 18.75 J total, or 9.375 J per endpoint. Swap endpoints with their physical masses and reverse the frame. Only the signed vector changes.
- **Limits.** Repeat with zero slip, sticking, sliding, separation and stationary overlap. Frictionless elastic contact has nonzero impulse and zero loss. Compare W to the independently reconstructed two-body kinetic energy difference and verify the friction bound.
- **Delivery.** Extend the passive case in `CombatRigTest` through the delayed receiver. Use unequal profiles, reverse job completion, insert a detached arrival and repeat a serial. Require one solve, opposite impulses, bounded summed work, no passive credit and identical digests. Reject stale generations, missing profiles and exhausted queues before partial publication. Confirm no second impulse from pose, preview or replay.

See [verification](../Verification.md) for the executed rigid-block, paired contact and P04 recording checks. Coverage of every scheduling permutation, every material and arbitrary simultaneous manifolds remains open.
