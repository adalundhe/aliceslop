# OrraMetal Collision Broadphase, Analytical SAT, 40-Core Metal GPU Collision & Scene Queries — Studio Reference Manual

> **Scope & Authority:** Complete architectural, mathematical, SIMD/Metal ABI, configuration, and production integration reference for OrraMetal's collision detection, spatial acceleration, swept continuous collision detection (CCD), deformable mesh refit, scene queries, character collide-and-slide, and V-HACD convex decomposition stack.
> **Verification Status:** 100% grounded in live repository headers, Metal compute shaders, mirrored JSON configurations, and automated proof suites on Apple Silicon (M5 Max 18-Core CPU / 40-Core GPU).

---

## 1. System Charter, Source Inventory & Ownership Decision Tree

OrraMetal splits collision detection into **two complementary tiers** under `engine::physics::collision` and `engine::physics::collision::frontier`:

1. **Core CPU Spatial & Narrowphase Foundation** (`Engine/Physics/Collision/`):
   - Rounded-box swept geometry and FP64 interval-preserving spine contacts (`RigidGeometry.hpp`, `SpineContact.inl`).
   - Dual-layer lock-free 4-wide NEON Quad-BVH (`QBVH4.hpp`) and zero-atomic immutable world snapshots (`StaticQBVH4.hpp`).
   - Arbitrary convex primitives, parallel-axis compound mass properties, and iterative GJK/EPA + swept GJK casts (`GjkEpa.hpp`).
2. **Frontier High-Throughput & Specialized Collision Stack** (`Engine/Physics/Collision/Frontier/`):
   - Unlimited-vertex half-edge convex hulls, Dirk Gregorius Gauss-Map SAT, persistent 53-bit topology feature keys, 4-point (and N-point) max-area manifold reduction, and 4-wide NEON batched evaluation (`SatManifoldClipper.hpp`).
   - 5-pass 40-core Metal GPU Morton-hashed counting-sort broadphase and analytical narrowphase for `65,536+` dynamic debris bodies at `~156.1 B/body` (`GpuCollisionPipeline.h`, `GpuCollisionPipeline.hpp`, `GpuCollisionPipeline.metal`).
   - Exact bilateral rotational Screw-Motion CCD (`|n × ω|·r_max`), `O(N)` reverse-linear deformable mesh BVH refit, sub-millimeter self-collision spatial hashing, 18-core bit-deterministic batched scene queries, multi-plane character collide-and-slide with stairs/slopes/pinch protection, and zero-margin-gap V-HACD decomposition (`ScrewCcdAndSceneQueries.hpp`).

### 1.1 Live Source, Shader, Config & Verification Inventory

| Subsystem | Header / Shader Path | Mirrored Config JSON | Config Registry Key | Primary Verification Suite |
| :--- | :--- | :--- | :--- | :--- |
| Swept & Rounded Primitives | `Engine/Physics/Collision/RigidGeometry.hpp`<br>`Engine/Physics/Collision/SpineContact.inl` | *(compile-time geometric constants `skinCm`, `toleranceCm`)* | *(none)* | `tests/JoltPhysicsUpgradeTest.cpp` |
| Dual-Layer Lock-Free Broadphase | `Engine/Physics/Collision/QBVH4.hpp` | `Engine/Config/Physics/Collision/qbvh4_config.json` | `Physics/Collision/QBVH4` (see §3.7) | `tests/JoltPhysicsUpgradeTest.cpp` (`testRebuiltParentLinks`, `testQBVH4Broadphase`) |
| Immutable Static Broadphase | `Engine/Physics/Collision/StaticQBVH4.hpp` | *(shares static bounds with `QBVH4`)* | *(none)* | `tests/JoltPhysicsUpgradeTest.cpp` |
| GJK / EPA & Compound Inertia | `Engine/Physics/Collision/GjkEpa.hpp` | `Engine/Config/Physics/Collision/gjk_epa_config.json` | `Physics/Collision/GjkEpa` *(see §4.5 audit)* | `tests/JoltPhysicsUpgradeTest.cpp` (`testGjkEpaAndCcd`) |
| Frontier SAT & Manifold Clipper | `Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp` | `Engine/Config/Physics/Collision/Frontier/sat_manifold_clipper_config.json` | `Physics/Collision/Frontier/SatManifoldClipper` | `tests/FrontierCollisionTest.mm` (Suites 0, 1, 5) |
| 40-Core Metal GPU Debris Pipeline | `Engine/Physics/Collision/Frontier/GpuCollisionPipeline.h`<br>`Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp`<br>`Engine/Physics/Collision/Frontier/GpuCollisionPipeline.metal` | `Engine/Config/Physics/Collision/Frontier/gpu_collision_pipeline_config.json` | `Physics/Collision/Frontier/GpuCollisionPipeline` | `tests/FrontierCollisionTest.mm` (Suites 0, 2, 5) |
| Screw CCD, Queries, Refit & V-HACD | `Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp` | `Engine/Config/Physics/Collision/Frontier/screw_ccd_and_scene_queries_config.json` | `Physics/Collision/Frontier/ScrewCcdAndSceneQueries` | `tests/FrontierCollisionTest.mm` (Suites 0, 3, 4, 5) |

### 1.2 Subsystem Ownership Decision Tree

Use this decision tree before wiring any broadphase, narrowphase, swept cast, or mesh collider into gameplay, rendering, or physics stepping:

```mermaid
flowchart TD
    Start["Incoming Collision or Spatial Query Workload"] --> QScale{"Body Count and Domain?"}

    QScale -->|"10,000 to 65,536+ Dynamic Debris ; (Spheres, Boxes, Capsules)"| GPU["GpuCollisionPipeline ; (5-Pass 40-Core Metal Morton Hash + ; Analytical Narrowphase, ~156 B/body)"]

    QScale -->|"Immutable World Scenery ; (Zero Runtime Edits)"| StatBVH["StaticQBVH4 ; (Zero-Atomic 128 B StaticNode4, ; Front-to-Back Closest-First Raycast)"]

    QScale -->|"Mixed Static + Moving Rigid World ; (Concurrent Readers + Refit/Rebuild)"| DynBVH["QBVH4 Dual-Layer ; (staticTree + dynamicTree, ; Lock-Free Atomic Bounds + Seqlock)"]

    QScale -->|"Skinned / Cloth / Hair Triangle Mesh ; (Per-Frame Vertex Deformation)"| QDeform{"Query Type?"}
    QDeform -->|"Ray / Hitbox vs Deforming Mesh"| DynMesh["DynamicMeshBvh ; (Flat Preorder BVH, O(N) Reverse Refit)"]
    QDeform -->|"Sub-mm Cloth / Hair / Skin Self-Overlap"| SelfHash["SelfCollisionSpatialHash ; (3-Pass Open-Hash Grid, Exact Tri-Tri)"]

    QScale -->|"Character Locomotion or ; 18-Core Batched Gameplay Queries"| QScene{"Task Type?"}
    QScene -->|"Capsule Movement on Stairs/Slopes/Walls"| Slide["SceneQueryWorld::moveCharacterCapsule ; (Multi-Plane Collide-and-Slide + ; Step-Up/Down + Doorframe Guard)"]
    QScene -->|"1T == 18T Multi-Hit Ray/Sphere Batch"| SQWorld["SceneQueryWorld ; (raycastMultiHitBatch / sphereCastBatch)"]

    QScale -->|"Concave Static or Dynamic Prop Mesh"| VHACD["VhacdDecomposer + ; shrinkConvexHullByMargin ; (Exact Zero-Expansion Convex Hulls)"]

    QScale -->|"Single or Batched Convex Pair Narrowphase"| QMotion{"Static Overlap or Swept Motion?"}

    QMotion -->|"Fast-Spinning Body (Blade, Rotor, Wheel) ; or Bilateral Angular Sweep"| Screw["sweepScrewCcd ; (Exact Exponential Map + ; |n x omega|*rMax Bilateral Bound)"]

    QMotion -->|"Rounded Box / Spine Rod Swept Contact"| RigidGeom["RigidGeometry + SpineContact.inl ; (FP64 Interval-Preserving Spine + ; arrival / reentry / clip)"]

    QMotion -->|"Discrete Pairwise Contact Manifold"| QPair{"Shape Pair?"}
    QPair -->|"Box/Sphere/Capsule/FrontierConvexHull ; (Persistent Warm-Start Needed)"| SAT["SatManifoldClipper / SatBatchEvaluator ; (Gauss-Map SAT + 53-bit FeatureId + ; 4-Point Max-Area Clipper)"]
    QPair -->|"Arbitrary ConvexShape / CompoundShape ; or Capsule-Hull Fallback"| GJK["GjkEpa ; (gjkDistance / epaPenetration / ; gjkEpaCollide / gjkCast)"]
```

### 1.3 Universal Coordinate, Unit & Contact Conventions

Every collision subsystem adheres to strict invariants across CPU and Metal GPU paths:

| Property | Convention | Exact Definition / Details |
| :--- | :--- | :--- |
| **Position & Length Units** | **Centimetres (`cm`)** | All coordinates, half-extents, radii, skin widths (`skinCm = 0.012f`), cell sizes (`32.0 cm`), and penetration depths are in `cm`. Exception: `ConvexShape::computeMassProperties(densityKgM3)` takes density in **`kg/m³`** and internally scales `cm -> m` by `0.01f` so `massKg` is in `kg` and inertia tensors are in `kg·m²`. |
| **Angular Units** | **Radians (`rad`, `rad/s`)** | Rotations use unit quaternions `Quat` (`{x, y, z, w}`), angular displacements are axis-angle vectors `V3` (magnitude in `rad`), and angular velocities `angularVelRadS` are in `rad/s`. |
| **Contact Normal Direction** | **`B -> A` (Separating Normal)** | Across `RigidGeometry::Gap`, `GjkEpa::NarrowphaseContact`, `SatManifoldClipper::SatManifold`, `GpuContactPair`, and `ScrewCcdResult`, the unit normal `n` points **from shape B into shape A**. Moving body A along `+n` by positive `penetrationCm` separates the pair. |
| **Signed Separation vs Depth** | Explicit per struct | `RigidGeometry::Gap::cm` and `SatContactPoint::separationCm` are **signed** (`< 0` means overlapping, `> 0` means separated). `GjkEpa::NarrowphaseContact::depthCm` and `GpuContactPair::depthCm` are **non-negative penetration depth** (`> 0` when overlapping). |
| **Canonical Pair Ordering (GPU)** | `bodyA < bodyB` | `emitCanonicalContact()` in `GpuCollisionPipeline.metal` always canonicalizes pairs so `bodyA < bodyB`, flipping `normal` if swapped. This guarantees deterministic deduplication and 100% CPU-vs-GPU contact parity. |
| **Zero-Arbitrary-Limits Policy** | Frontier configs enforce lower bounds only | All three Frontier configs (`SatManifoldClipperConfig`, `GpuCollisionPipelineConfig`, `ScrewCcdAndSceneQueriesConfig`) validate only physical/invariant lower bounds (`requireUintAtLeast`, `requireFloatAtLeast`) with no hidden upward ceilings, and fail loudly on unknown JSON keys via `ConfigRegistry`. |

---

## 2. Core Swept & Rounded-Box Primitives (`RigidGeometry.hpp` & `SpineContact.inl`)

`Engine/Physics/Collision/RigidGeometry.hpp` (507 lines) and `Engine/Physics/Collision/SpineContact.inl` (115 lines) provide exact analytical geometry for **rounded boxes** (boxes Minkowski-summed with a sphere of radius `sphere`), **capsules/spines** (a line segment of length `2 * halfSpineCm` along local `axes[1]` Minkowski-summed with a box/sphere), and **swept conservative advancement** with angular-velocity bounds and exact whole-turn rotation tracking.

### 2.1 Geometric Constants, Validation & Exact Motion Extraction

```cpp
namespace engine::physics::collision {
    inline constexpr float skinCm      = 0.012f;   // Default contact/AABB inflation skin
    inline constexpr float toleranceCm = 0.0005f;  // Convergence tolerance (5 micrometres)
}
```

- **Strict NaN/Inf Enforcement:** `validate(float)`, `validate(V3)`, `validate(Quat)`, and `check<T>(value)` throw `std::invalid_argument` if any float component is non-finite. `rotate(Quat q, V3 radians)` uses a fourth-order Taylor expansion (`0.5f - sq/48.f` and `1.f - sq/8.f`) when `sq = dot(radians, radians) < 1e-4f` to prevent `sin(half)/angle` cancellation, and falls back to exact `std::cos`/`std::sin` otherwise.
- **`motionBetween(const RigidState& start, const RigidState& end)`:** Recovers the exact net angular displacement vector `V3 turn` between two keyframes, even when the body rotated more than $\pi$ radians during the step:
  1. Computes shortest-arc quaternion delta `qDelta = normalize(end.rotation * conjugate(start.rotation))` with `qDelta.w >= 0` (handling `qDelta.w == 0` half-turn sign ambiguity using the mean endpoint angular rate `meanTurn = 0.5f * (start.angular + end.angular) * dt`).
  2. Estimates total revolutions by projecting `meanTurn` onto the rotation axis `u` and adding integer multiples of $2\pi$: `k = std::round((dot(meanTurn, u) - baseAngle) / (2 * pi))`.
  3. Returns exact `turn = u * (baseAngle + 2 * pi * k)`.

### 2.2 Core Struct Reference

| Struct | Fields | Role & Invariants |
| :--- | :--- | :--- |
| `Frame` | `V3 centre`, `V3 half`, `V3 axes[3]`, `float sphere`, `float halfSpineCm` | Oriented rounded-box / capsule-spine snapshot. `sphere > 0` adds Minkowski sphere padding; `halfSpineCm > 0` sweeps a line segment `[-halfSpineCm, +halfSpineCm]` along `axes[1]`. `extent(V3 d)` returns the directional support radius. |
| `Bounds` | `V3 lo`, `V3 hi` | Axis-aligned bounding box with `overlap(a, b, margin)` and `bounds(Frame, margin)`. |
| `Path` | `Frame initial`, `V3 travel`, `V3 turn`, `float arcCm`, `Quat sourceRotation`, `float orbitCm` | Linear + angular swept motion over `t ∈ [0, 1]`. `lever(t)` evaluates the rotated local lever arm; `at(t)` evaluates the exact `Frame` at fraction `t`; `slice(start, span)` extracts a sub-interval path; `bounds(margin)` computes conservative swept AABB including `arcCm` rotational inflation. |
| `OrbitPath` | Inherits `Path` (`struct OrbitPath : Path`; `OrbitPath(const Path& p, V3 arm)` adds `arm` to inherited `orbitCm`) | Swept path of a child frame rigidly orbiting an external pivot; `interval(start, span)` slices with sphere-axis spin continuity. |
| `Gap` | `V3 n`, `float cm`, `int feature` | Separating/penetrating axis result (`n` points `B -> A`, `cm` signed separation). Feature codes: `-2` = spine contact, `-1` = sphere/ball contact, `0..2` = A face X/Y/Z, `3..5` = B face X/Y/Z, `6..14` = edge-edge pair `(i*3 + j) + 6`. |
| `Patch` | `std::array<V3, 4> points`, `int count` | Up to 4 world-space clipped contact points. |
| `Impact` | `float t`, `V3 n`, `V3 point`, `float cm`, `int feature` | First time-of-impact (`t ∈ [0, 1]`) result from `arrival()`. |
| `Contact` / `Sweep` / `EdgeContact` / `FaceContact` | Pairwise contact & sweep bundles | Carry `Gap`, `Patch`, `Impact`, and feature classification between `RigidGeometry` and solver callers. |

### 2.3 FP64 Interval-Preserving Spine Contacts (`SpineContact.inl`)

When either `Frame` has `halfSpineCm > 0` (e.g., elongated capsules, beams, limb capsules, or rounded rods), naive point-vs-box distance returns a single arbitrary point along a parallel flank, creating severe spurious end-cap torque during stacking or resting contact.

`spineContact(const Frame& a, const Frame& b)` solves this analytically in **FP64 (`double`)**:
1. Parameterizes the spine segment of body A as $p(u) = c_A + u \cdot \text{axes}_A[1]$ for $u \in [-h_s, +h_s]$ transformed into body B's local box frame: $q(u) = o + u \cdot d$.
2. Collects up to **6 slab-crossing breakpoints** where $q_k(u) = \pm \text{half}_{B,k}$ for $k \in \{0, 1, 2\}$, sorts them into $\le 7$ closed sub-intervals where the clamped squared distance $f(u) = \sum_k \max(0, |q_k(u)| - \text{half}_{B,k})^2$ is an exact smooth quadratic $A u^2 + 2 B u + C$.
3. Finds the global minimum $f_{\min}$ across all breakpoints and stationary points $u^* = -B/A$, and **preserves the entire minimal interval $[u_{\text{lo}}, u_{\text{hi}}]$** where $f(u) \le f_{\min} + \epsilon$.
4. When $u_{\text{hi}} - u_{\text{lo}} > 10^{-4}\text{ cm}$ (parallel flank contact), `manifold()` emits a **2-point `Patch`** at the endpoints of $[u_{\text{lo}}, u_{\text{hi}}]$, completely eliminating artificial rocking torque on resting capsules and rods.

### 2.4 Conservative Advancement (`arrival`), Reentry & Clipping

- **`distance(Frame a, Frame b, float margin)`:** Full 15-axis SAT (3 faces of A, 3 faces of B, 9 edge-edge cross products) with a `< 0.002f` cm face-preference margin so nearly coplanar edge axes do not hijack flat face contacts.
- **`arrival(Path a, Path b, float limit, Impact& result, bool first)`:** 32-iteration conservative advancement loop. At step $t$:
  1. Evaluates `Gap g = distance(a.at(t), b.at(t), skinCm)`.
  2. Computes maximum closing rate along `g.n`: linear closing velocity `dot(b.travel - a.travel, g.n)` plus rotational sweep bound `|g.n × a.turn| * a.arcCm + |g.n × b.turn| * b.arcCm`.
  3. Includes a **`localBound` rotating-frame shortcut** when both bodies share similar angular velocity, tightening the step bound without sacrificing conservativeness.
  4. Advances $t \leftarrow t + \frac{g.\text{cm} - \text{toleranceCm}}{v_{\text{close}}}$ until `g.cm <= skinCm + toleranceCm` or `t > limit`.
- **`reentry(...)`:** 24-iteration root finder for post-impact re-entry contacts when a pair separates and re-collides within a single swept substep.
- **`clip(...)` & `manifold(...)`:** Clips incident face polygon against the 4 reference face side planes and reduces `> 4` vertices via greedy max-min distance selection into a 4-point `Patch`.

---

## 3. Dual-Layer Lock-Free Broadphase (`QBVH4.hpp` & `StaticQBVH4.hpp`)

`Engine/Physics/Collision/QBVH4.hpp` (1,477 lines) and `Engine/Physics/Collision/StaticQBVH4.hpp` (601 lines) implement OrraMetal's 4-wide SIMD Quad-BVH broadphase designed specifically for Apple Silicon's **128-byte L1/L2 cache lines** and **ARM64 NEON** vector pipelines.

### 3.1 Exact 128-Byte Cache-Line Layouts (`Node4` vs `StaticNode4`)

Both dynamic and static nodes are strictly `alignas(128)` with compile-time `static_assert(sizeof(...) == 128 && alignof(...) == 128)`. Every 4-child BVH test touches **exactly one L1 cache line** and loads all 6 SOA bounding planes in 6 contiguous 128-bit `vld1q_f32` instructions.

```text
================================================================================
  QBVH4::Node4 (128 Bytes, alignas(128)) — Lock-Free Concurrent Dynamic Node
================================================================================
Offset   Size   Field                              Type / Atomicity
--------------------------------------------------------------------------------
0x00     16 B   minX[4]                            std::atomic<float>[4] (relaxed)
0x10     16 B   minY[4]                            std::atomic<float>[4] (relaxed)
0x20     16 B   minZ[4]                            std::atomic<float>[4] (relaxed)
0x30     16 B   maxX[4]                            std::atomic<float>[4] (relaxed)
0x40     16 B   maxY[4]                            std::atomic<float>[4] (relaxed)
0x50     16 B   maxZ[4]                            std::atomic<float>[4] (relaxed)
0x60     16 B   child[4]                           int32_t[4]
                  >= 0          -> internal child node index
                  < 0 && != MIN -> leaf encoding -(slot + 1)
                  INT32_MIN     -> kEmptyLane (inactive lane)
0x70     16 B   layerMask[4]                       std::atomic<uint32_t>[4]
--------------------------------------------------------------------------------
TOTAL = 128 Bytes (1 exact Apple Silicon cache line, 0 bytes padding)
================================================================================

================================================================================
  StaticQBVH4::StaticNode4 (128 Bytes, alignas(128)) — Zero-Atomic World Node
================================================================================
Offset   Size   Field                              Type / Default Reset
--------------------------------------------------------------------------------
0x00     16 B   minX[4]                            float[4]  (init: +FLT_MAX)
0x10     16 B   minY[4]                            float[4]  (init: +FLT_MAX)
0x20     16 B   minZ[4]                            float[4]  (init: +FLT_MAX)
0x30     16 B   maxX[4]                            float[4]  (init: -FLT_MAX)
0x40     16 B   maxY[4]                            float[4]  (init: -FLT_MAX)
0x50     16 B   maxZ[4]                            float[4]  (init: -FLT_MAX)
0x60     16 B   child[4]                           int32_t[4] (kEmptyLane = INT32_MIN)
0x70     16 B   layerMask[4]                       uint32_t[4] (init: 0u)
--------------------------------------------------------------------------------
TOTAL = 128 Bytes (1 exact Apple Silicon cache line, ZERO atomic barriers!)
================================================================================
```

### 3.2 `IdSlotMap`: Tombstone-Free Open-Addressing Body Index

`QBVH4` maps arbitrary 64-bit `uint64_t id` handles to dense `uint32_t slot` indices using a custom open-addressing hash table (`IdSlotMap`) instead of `std::unordered_map`:
- **Hash Function:** 64-bit Fibonacci multiplicative hash `((key * 0x9e3779b97f4a7c15ULL) >> shift) & mask`, avoiding modulo latency and clustering on sequential entity IDs.
- **Load Factor & Growth:** Power-of-two capacity, auto-rehashes at `> 70%` occupancy.
- **Tombstone-Free Deletion (`erase`):** Uses **backward-shift deletion** (shifting displaced downstream entries back into the vacated slot when their ideal home precedes or equals the hole). Even after millions of dynamic body spawns and despawns, probe lengths never degrade from tombstone accumulation.

### 3.3 Double-Buffered Lock-Free Concurrency & `commitRebuild()` Replay Protocol

`QuadTree4` allows **arbitrary concurrent query threads** to read while dynamic bodies move (`updateBounds`) and even while a **full Morton-order rebuild** is constructed on a background buffer and swapped atomically.

Each `QuadTree4` owns:
- `TreeBuffer buffers[2]` — Active (`activeBufferIdx`) and staging tree buffers (`nodes`, `leafParentNode`, `leafParentLane`, `rootIndex`).
- `alignas(128) ReaderCounter readers[2]` — Cache-line-isolated per-buffer active reader reference counts (`std::atomic<uint32_t> count`) preventing false sharing between buffer 0 and buffer 1 readers.
- `std::vector<LiveEntry> entries` — Per-slot live AABB & metadata guarded by a **seqlock** (`std::atomic<uint32_t> seq`: odd = writer in progress, even = clean snapshot) plus a monotonically increasing `uint64_t version` counter bumped on every `writeBounds()`.

```mermaid
sequenceDiagram
    participant Q as Concurrent Query Thread (ReadSession)
    participant A as Active TreeBuffer[0]
    participant W as Writer Thread (updateBounds)
    participant B as Background Rebuild Thread (TreeBuffer[1])

    Note over Q,A: Query acquires ReaderGuard once per ReadSession
    Q->>A: readers[0].count.fetch_add(1, acquire)
    Q->>A: Traverse Node4 lanes via NEON (relaxed atomic float loads)

    par Live Incremental Motion
        W->>W: entries[slot].seq.fetch_add(1) [odd = locked]
        W->>W: Write new lo/hi, bump entries[slot].version++
        W->>W: entries[slot].seq.fetch_add(1) [even = published]
        W->>A: expandUpwards(): atomic CAS min/max on Node4 parents
    and Full Background Morton Rebuild
        B->>B: Snapshot all entries + record snapshotVersions[slot]
        B->>B: Compute 30-bit Morton codes (parallel >= 512 via AllCoreTeam)
        B->>B: 3-pass 10-bit O(N) Radix Sort (or std::sort <= 64)
        B->>B: Build top-down 4-way TreeBuffer[1] + reverse-preorder NEON refit
    end

    B->>B: commitRebuild(): Spin until readers[1].count == 0
    B->>B: Flip activeBufferIdx: 0 -> 1 (release)
    Note over B,W: Replay any concurrent updates that raced with rebuild!
    loop For each slot where entries[slot].version != snapshotVersions[slot]
        B->>B: Re-read LiveEntry via seqlock & expandUpwards() on new Buffer[1]
    end
    Q->>A: readers[0].count.fetch_sub(1, release)
    Note over Q,B: Next query naturally enters TreeBuffer[1] with zero dropped updates
```

Key correctness subtleties verified by `testRebuiltParentLinks()`:
- **`expandUpwards(nodeIdx, lane, lo, hi)`:** Uses lock-free compare-exchange loops (`atomicMinFloat` / `atomicMaxFloat`) walking `leafParentNode`/`leafParentLane` up to the root so concurrent `updateBounds()` calls monotonically widen parent AABBs without ever tearing or shrinking under a reader.
- **Version Replay:** Without replaying entries whose `version != snapshotVersions[slot]` onto the newly swapped `TreeBuffer`, an `updateBounds()` call that ran during `build()` would expand the *old* buffer's parent chain and leave the *new* buffer with stale bounds. `commitRebuild()` explicitly replays all modified slots on the newly active buffer before returning.
- **`ReadSession` Amortization:** Inside tight loops (`queryBoxBatchParallel` or solver contact gathering), callers acquire a `QuadTree4::ReadSession` (or `QBVH4::ReadSession`) **once per worker chunk** instead of per query, reducing reader atomic traffic to 2 instructions per batch.

### 3.4 Morton Sorting, Reverse-Preorder NEON `refit()` & SIMD Kernels

- **30-Bit Morton Code Generation:** Quantizes each AABB centroid into `[0, 1023]^3` using 10-bit bit-interleaving (`expandBits10`). For `count >= 512`, `AllCoreTeam` executes Morton encoding in chunks of `64`.
- **Sorting:** Uses `std::sort` when `count <= 64` and a 3-pass **10-bit LSD O(N) radix sort** (`1024`-entry histogram per pass) for `count > 64`.
- **Reverse-Preorder `refit()`:** Because children are allocated strictly after parents in `nodes[]`, a single reverse linear loop `for (int i = nodeCount - 1; i >= 0; --i)` refits the entire hierarchy bottom-up with zero recursion. On ARM64 NEON, parent AABB reduction uses horizontal `vminvq_f32` / `vmaxvq_f32` over the 4 child lanes in 6 instructions per node.
- **ARM64 NEON Traversal Primitives (`testNode4BoxNEON` & `testNode4RayNEON`):**
  - **Box Overlap:** Loads 6 `float32x4_t` vectors (`minX..maxZ`), evaluates `vcgeq_f32(nMax, qMin) & vcleq_f32(nMin, qMax)` across X/Y/Z ANDed with `vtstq_u32(laneMask, queryMask)`, and extracts a 4-bit hitmask branchlessly via:
    ```cpp
    static constexpr uint32_t kBits[4] = { 1u, 2u, 4u, 8u };
    const uint32_t mask = vaddvq_u32( vandq_u32( hitMask, vld1q_u32( kBits ) ) );
    ```
  - **Ray / Sphere-Sweep Slab Test:** Inflates node AABBs by `expandRadius` (enabling zero-cost Minkowski sphere sweeps using the exact same slab kernel!), adds `1e-5f` FMA rounding slack (`kFmaSlack`), and explicitly handles **axis-parallel rays** (`|dir[a]| < 1e-12f`) without NaN propagation (`invDir = 0` with explicit slab containment mask).

### 3.5 `StaticQBVH4`: Immutable Zero-Atomic Snapshots & Front-to-Back Pruning

`Engine/Physics/Collision/StaticQBVH4.hpp` compiles immutable world geometry into a `std::shared_ptr<const StaticQBVH4>` snapshot:
- **Zero Atomics in Hot Traversal:** All loads are plain aligned `vld1q_f32` instructions with zero atomic barriers, zero seqlock retries, and zero reader refcounts once a thread holds a `shared_ptr` (or raw pointer for the frame).
- **`RaySetup` Precomputation:** Precomputes `origin`, `dir`, `invDir`, `isParallel[3]`, `sign[3]`, and `expandRadius` once per ray/sphere cast.
- **Front-to-Back Closest-Leaf-First `queryRayOrSphere`:** Unlike unsorted traversal that visits far subtrees unnecessarily, `StaticQBVH4::queryRayOrSphere()` sorts the 1–4 hit lanes of each `StaticNode4` by entry distance `tEnter[lane]`:
  1. **Immediate Hit Leaves First:** Tests leaf lanes in ascending `tEnter` order immediately and invokes the callback with a mutable `float& ioMaxT`. Any closer hit shrinks `ioMaxT` **before** distant sibling subtrees are even pushed to the stack.
  2. **Farthest-First Push:** Pushes hit internal children onto the stack in **descending** `tEnter` order so the **closest** internal child is popped next, pruning up to `60–85%` of ray traversal work in dense architectural levels.

### 3.6 Dual-Layer `QBVH4` Unified API

`QBVH4` contains two `QuadTree4` layers. Each layer owns the identity index for its own records. `findBody(id)` checks the dynamic layer first. If a registration overlaps during a handoff, removing the moving record exposes the stationary record, including its slot and user index. Readers join before changing a roster. Publish both layers before querying the next interval.

`buildStaticGenerated` and `buildDynamicGenerated` read each accepted slot once. A leaf uses `-slot-1` in a signed child reference. `INT32_MIN` marks an empty lane, so a layer can hold up to `INT32_MAX` leaves. An oversized request fails before replacement. A producer failure during a build clears the incomplete layer and preserves the other layer. `QuadTree4::publishDense` uses the same build for a changed roster. With stable identities, groups and user indices it checks each slot and then rereads the frozen bounds for a batch refit. Use a pure, nonthrowing reader for this two-pass operation.

- **Key Methods:**
  - `buildStatic(span<const BroadphaseBody>)` / `buildDynamic(span<const BroadphaseBody>)`
  - `insertDynamic(body)` / `removeDynamic(id)` / `updateDynamicBounds(id, lo, hi)` / `refitDynamic()` / `rebuildDynamic()`
  - `findBody(id) -> QBVH4::LookupResult` (`{bool found, bool isDynamic, uint32_t slot, BroadphaseBody body}`)
  - `openReadSession() -> QBVH4::ReadSession` (acquires both static & dynamic lock-free `QuadTree4::ReadSession` guards once per chunk)
  - `queryBox(lo, hi, layerMask, callback)` / `queryBoxAny(lo, hi, layerMask)`
  - `queryBoxBatchParallel(queries, layerMask, visitor, maxThreads = 0)` holds one read session across the whole batch. Returns the worker grant, including the caller, or zero for an empty batch. Concurrent visitors must write to independent destinations or synchronize access.
  - `queryRay(origin, dir, maxT, layerMask, callback)` / `querySphereSweep(origin, dir, radius, maxT, layerMask, callback)`

### 3.7 `Qbvh4Config` and `qbvh4_config.json`

| JSON Key (`qbvh4_config.json`) | C++ Field (`Qbvh4Config`) | Default | Validation / Constraint | Notes |
| :--- | :--- | :---: | :--- | :--- |
| `schema_version` | *(validated)* | `1` | Must equal `1` | Config schema guard |
| `parallel_morton_threshold` | `parallelMortonThreshold` | `512` | 16–1,000,000 | Minimum entries for parallel Morton encoding in each tree |
| `parallel_morton_chunk` | `parallelMortonChunk` | `64` | 1–65,536 | Minimum Morton batch size in entries |
| `parallel_query_min_count` | `parallelQueryMinCount` | `64` | 1–1,000,000 | Minimum box queries for a parallel batch |
| `parallel_query_min_chunk` | `parallelQueryMinChunk` | `16` | 1–65,536 | Minimum dynamic batch size in queries |
| `max_worker_threads` | `maxWorkerThreads` | `0` | 0–256 | Ceiling including the caller. Zero uses the caller and pool limits. |
| `default_leaf_margin_cm` | `defaultLeafMarginCm` | `0.012` | 0–100 | Padding in cm for the rigid body overload of `buildDynamic` |

Use `Qbvh4Config::loadDefaultConfig(registry)` to read the combined profile. Pass it to the tree constructor, or let the host call `qbvh4Settings(profile)` once before creating default trees. An explicit profile belongs to its tree. The process default is fixed at first access. A later conflicting registration raises `std::logic_error`.

The batch limit and the owning tree's worker limit both apply. A request of 18 on a tree capped at one stays on the caller. If both limits are zero, the shared team grants workers according to the available work and free capacity. Static and dynamic Morton builds observe the same limits. Explicit `BroadphaseBody` bounds are already fitted and receive no additional padding. The parallel solver owns its own expanded contact bounds.

To test a single-threaded application tree, place `{"max_worker_threads":1}` in `Game/Overrides/Engine/Config/Physics/Collision/qbvh4_config.json` and load it through the project registry. Check `getConfig()` on the actual tree and the return value of `queryBoxBatchParallel`. `tests/JoltPhysicsUpgradeTest.cpp` checks worker limits, fitted bounds and visitor exceptions.

---

## 4. Convex Primitives, Parallel-Axis Inertia & GJK/EPA (`GjkEpa.hpp`)

`Engine/Physics/Collision/GjkEpa.hpp` (1,454 lines) provides exact rigid-body mass/inertia synthesis for primitives and multi-child `CompoundShape`s, plus full 3D Gilbert-Johnson-Keerthi (GJK) distance, Expanding Polytope Algorithm (EPA) penetration depth, and conservative-advancement `gjkCast` sweeps.

### 4.1 Shapes, Exact Inertia & FP64 Parallel-Axis Theorem

| Type | Fields / Capacities | Mass Properties (`computeMassProperties(float densityKgM3)`) |
| :--- | :--- | :--- |
| `Transform` | `V3 posCm`, `Quat rot` | `transformPoint`, `invTransformPoint`, `transformDir`, `invTransformDir` |
| `MassProperties` | `float massKg`, `V3 comLocalCm`, `Mat3 inertiaLocalKgM2` | Returned in SI mass (`kg`) and inertia (`kg·m²`) with local CoM in `cm` |
| `ConvexKind::Sphere` | `radiusCm` | $m = \rho \frac{4}{3}\pi r^3$, $I = \frac{2}{5} m r^2 I_3$ |
| `ConvexKind::Box` | `halfExtentsCm` ($h_x, h_y, h_z$) | $m = 8 \rho h_x h_y h_z$, $I_{xx} = \frac{1}{3}m(h_y^2 + h_z^2)$ (cyclic) |
| `ConvexKind::DynamicCapsule` | `radiusCm`, `halfHeightCm`, `V3 capsuleAxis` | **Exact arbitrary-axis capsule tensor:** Decomposes into cylinder ($m_c = \rho \pi r^2 (2h)$) + two hemispheres ($m_s = \rho \frac{4}{3}\pi r^3$). Computes axial inertia $I_{\parallel} = (\frac{1}{2}m_c + \frac{2}{5}m_s)r^2$ and transverse inertia $I_{\perp} = m_c(\frac{1}{4}r^2 + \frac{1}{3}h^2) + m_s(\frac{2}{5}r^2 + h^2 + \frac{3}{4}hr)$, then rotates analytically to arbitrary unit axis $\hat{u}$: $I = I_{\perp} I_3 + (I_{\parallel} - I_{\perp})\hat{u}\hat{u}^T$. Verified against rotated 45° eigenvalues in `testGjkEpaAndCcd()`. |
| `ConvexKind::ConvexHull` | `ConvexHullData`: `kMaxHullVertices = 64`, `kMaxHullNeighbors = 16` | Covariance approximation with `0.65 * AABB` solid volume estimate and `0.6` solid inertia factor. `finalize()` builds the 3D incremental convex hull and 1-skeleton adjacency table for O(1) hill-climbing support (falling back cleanly to linear scan if any vertex exceeds `kMaxHullNeighbors` or lies strictly interior). |
| `CompoundShape` | `kMaxCompoundChildren = 16`, `children[16]` (`ConvexShape`, `Transform localTx`, `float densityKgM3`) | **Exact FP64 Parallel-Axis Theorem:** Accumulates total mass $M = \sum m_i$ and composite CoM $c = \frac{1}{M}\sum m_i c_i$ in `double`, then shifts each child's rotated local inertia tensor $R_i I_i R_i^T$ to the composite CoM using $r_i = (c_i - c) \times 0.01\text{ m/cm}$:<br>$$I_{\text{total}} = \sum_i \left( R_i I_i R_i^T + m_i \left(\|r_i\|^2 I_3 - r_i r_i^T\right) \right)$$ |

### 4.2 GJK Distance (`gjkDistance`)

`gjkDistance(a, txA, b, txB)` finds either the closest points between two separated convex shapes or certifies overlap with a valid simplex ready for EPA:
- **Loop Budget:** Up to `kMaxIter = 64` iterations.
- **Minkowski Support:** `supportMinkowski(d) = supportA(d) - supportB(-d)` storing both world witness points (`ptA`, `ptB`) alongside Minkowski vertex `p = ptA - ptB`.
- **Voronoi Region Simplex Solver:** Exact closest-point barycentric solver for 2-point (segment), 3-point (triangle), and 4-point (tetrahedron) simplices, pruning unused vertices to keep the minimal feature containing the closest point to the origin.
- **Termination Criteria:**
  1. Origin contained inside tetrahedron -> returns `colliding = true` with the 4-point simplex.
  2. Relative progress `(dot(v, v) - dot(v, w)) <= 1e-5f * dot(v, v)` or duplicate vertex -> returns exact Euclidean separation `distanceCm = length(v)` and witness points `pointA`, `pointB`.

### 4.3 EPA Penetration Depth (`epaPenetration`) & Degenerate Simplex Blow-Up

When `gjkDistance` reports overlap, `epaPenetration` expands the GJK simplex inside the Minkowski difference $A \ominus B$ to find the minimum translation vector (MTV):
- **Static Capacities:** Up to `kMaxVerts = 128` polytope vertices, `kMaxFaces = 256` triangular faces, and `kMaxIter = 64` expansion steps (zero heap allocations).
- **Degenerate Simplex Blow-Up:** If GJK terminated early with a 1-point, 2-point, or 3-point simplex (e.g., exact coincident centers or touching faces), EPA deterministically inflates the simplex into a valid enclosing 4-vertex tetrahedron using orthogonal basis directions (`±X/±Y/±Z` or cross-product axes) before starting polytope expansion.
- **Horizon Silhouette Maintenance:** At each iteration, selects the face closest to the origin, queries a new support point `w` along `face.normal`, stops if `dot(w, face.normal) - face.dist <= 1e-4f`, otherwise removes all faces visible from `w`, collects unshared silhouette horizon edges, and stitches new outward-oriented triangles to `w`.
- **Normal Convention:** EPA face normals point outward from the origin in $A \ominus B$, so the returned separating normal (pointing `B -> A`) is explicitly **`normal = -win.normal`** with `depthCm = win.dist`.

### 4.4 Swept GJK Cast (`gjkCast`)

`gjkCast(a, startA, endA, b, startB, endB)` runs a `kMaxSteps = 96` conservative-advancement sweep supporting both linear translation and SLERP rotation:
- Computes upper-bound angular velocity contribution `angBound = angA * rA + angB * rB` using shape bounding radii `rA`, `rB`.
- Warm-starts each GJK query with the previous separating direction to converge in 1–3 iterations per step.
- **Important Limitation:** Because `gjkCast` interpolates orientation with quaternion SLERP (`start -> end`), rotations exceeding $\pi$ radians in a single substep wrap along the shortest arc! For high-RPM blades, rotors, or limbs spinning $> \pi$ rad/step or requiring exact bilateral `|n × ω|·r_max` tightening, always use **`sweepScrewCcd()`** (§7.1).

### 4.5 `GjkEpaConfig` & `gjk_epa_config.json` Reference + Audit Discrepancy

| JSON Key (`gjk_epa_config.json`) | C++ Field (`GjkEpaConfig`) | Default | Validation / Constraint | Notes |
| :--- | :--- | :---: | :--- | :--- |
| `schema_version` | *(validated)* | `1` | Must equal `1` | Config schema guard |
| `gjk_max_iterations` | `gjkMaxIterations` | `64` | `>= 1` | Max GJK simplex iterations |
| `gjk_tolerance_cm` | `gjkToleranceCm` | `0.0001` | `> 0.0` | Distance convergence tolerance (`cm`) |
| `epa_max_iterations` | `epaMaxIterations` | `64` | `>= 1` | Max EPA polytope expansion iterations |
| `epa_tolerance_cm` | `epaToleranceCm` | `0.0001` | `> 0.0` | Depth convergence tolerance (`cm`) |
| `ccd_max_steps` | `ccdMaxSteps` | `96` | `>= 1` | Max `gjkCast` conservative advancement steps |
| `ccd_tolerance_cm` | `ccdToleranceCm` | `0.001` | `> 0.0` | TOI hit tolerance (`cm`) |
| `max_hull_vertices` | `maxHullVertices` | `64` | `>= 4` | Legacy fixed-capacity hull vertex budget |
| `max_compound_children` | `maxCompoundChildren` | `16` | `>= 1` | Fixed-capacity compound shape child budget |

> [!WARNING]
> **Header-vs-Config Audit Discrepancy (`GjkEpa.hpp` vs `gjk_epa_config.json`):**
> 1. `GjkEpaConfig` lacks `loadDefaultConfig(ConfigRegistry&)`.
> 2. **Live consumer bypass:** `gjkDistance()`, `epaPenetration()`, `gjkCast()`, `ConvexHullData`, and `CompoundShape` hardcode compile-time constants (`kMaxIter = 64`, `kMaxSteps = 96`, `kMaxHullVertices = 64`, `kMaxCompoundChildren = 16`, tolerances `1e-4f`/`1e-3f`) and do **not** take a `GjkEpaConfig` parameter. For configurable, unlimited-vertex hulls and runtime-tuned narrowphase tolerances, migrate callers to `SatManifoldClipper.hpp` (§5) and `ScrewCcdAndSceneQueries.hpp` (§7).

---

## 5. Frontier Analytical SAT, Gauss-Map Pruning & Persistent Manifold Clipper (`SatManifoldClipper.hpp`)

`Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp` (2,383 lines) is OrraMetal's primary high-performance CPU narrowphase engine. It replaces iterative GJK+EPA on polyhedra and analytic primitives with **Dirk Gregorius's GDC 2013/2015 Separating Axis Theorem (SAT) + Gauss-Map edge culling + Sutherland-Hodgman face clipping + persistent 53-bit topology feature IDs**, achieving **5×–12×+ higher throughput than GJK+EPA** on 16,384 Box-Box pairs with **zero steady-state heap allocations**.

### 5.1 Unlimited-Vertex `FrontierConvexHull` & Hybrid NEON / Hill-Climb Support

Unlike `GjkEpa::ConvexHullData` (capped at 64 vertices), `FrontierConvexHull` stores arbitrary-resolution convex polyhedra in dynamic, cache-friendly SoA + Half-Edge buffers:

| Member | Type | Purpose |
| :--- | :--- | :--- |
| `vertices` | `std::vector<V3>` | Deduplicated outer hull vertices (unlimited; 128+ vertex geodesic spheres verified in Suite 0) |
| `soaX`, `soaY`, `soaZ` | `std::vector<float>` | **4-element padded SoA** vertex coordinates for branchless ARM64 NEON dot-product scans |
| `faces` | `std::vector<HullFace>` | Coplanar-merged polygonal faces (`normal`, `planeOffset`, `firstHalfEdge`, `vertexCount`, `centroid`) |
| `halfEdges` | `std::vector<HalfEdge>` | Exact topological half-edge mesh (`tail`, `head`, `face`, `next`, `prev`, `twin`) |
| `uniqueEdges` | `std::vector<UniqueEdge>` | Deduplicated undirected edges (`v0`, `v1`, `face0`, `face1`, `dir`, `edgeIndex`) for Gauss-Map SAT |
| `adjOffsets`, `adjNeighbors` | `std::vector<uint32_t>` | Compressed Sparse Row (CSR) 1-skeleton adjacency graph for O(1) hill-climbing |
| `centroid`, `boundingRadiusCm`, `halfExtentsCm`, `volumeCm3` | `V3` / `float` | Precomputed bounds and exact signed-tetrahedron volume |

**Construction (`buildFromPoints(pts, cfg)`):**
1. Constructs an initial 4-vertex non-degenerate tetrahedron via extremal point selection, then runs incremental 3D Quickhull/conflict expansion to build exact outward-oriented triangular faces.
2. **Coplanar Face Merging:** Merges adjacent faces whenever `dot(faceA.normal, faceB.normal) >= cfg.coplanarMergeCos` (default `0.9995`, $\approx 1.8^\circ$), collapsing triangulated flat box/cylinder caps into true N-gons so face clipping generates stable full-face contacts instead of diagonal seam artifacts.
3. Builds exact `HalfEdge` twin links, `UniqueEdge` list, CSR 1-skeleton, and 4-padded `soaX/Y/Z`.

**Hybrid Support Query (`supportIndex(dir, hintVertex, cfg)`):**
- When `vertices.size() <= cfg.hillClimbVertexThreshold` (default **`24`**): Executes a linear **4-wide ARM64 NEON** scan (`vfmaq_f32` across `soaX/Y/Z`) — faster than pointer-chasing small hulls due to zero branch mispredictions.
- When `vertices.size() > cfg.hillClimbVertexThreshold`: Executes **O(1) warm-started CSR hill-climbing** from `hintVertex`, walking adjacent 1-skeleton neighbors strictly ascending in `dot(v, dir)` until reaching the global optimum (guaranteed unique on convex polytopes).

### 5.2 Persistent 53-Bit `ContactFeatureId` Layout (Warm-Start Stability)

Warm-starting rigid-body constraint solvers (`ParallelSolver::WarmContactCache` and `TgsSoftCcdSolver`) depends on matching contact points across consecutive frames even while objects slide, roll, or micro-jitter. Geometric proximity matching fails under fast sliding or rotational shear; `SatManifoldClipper` instead attaches an exact topological **`ContactFeatureId`** to every clipped vertex:

```text
================================================================================
  ContactFeatureId::pack() — 53-Bit Exact Topological Warm-Start Key (uint64_t)
================================================================================
Bit Range    Width   Field       Meaning
--------------------------------------------------------------------------------
[0  .. 11]   12 b    refFace     Reference face index on reference shape (0..4095)
[12 .. 23]   12 b    incFace     Incident face index on incident shape   (0..4095)
[24 .. 35]   12 b    inEdge      Incoming clipping plane / edge index    (0..4095)
[36 .. 47]   12 b    outEdge     Outgoing clipping plane / edge index    (0..4095)
[48 .. 51]    4 b    type        ContactFeatureType enum:
                                   0 = VertexFace    (incident vertex vs ref face)
                                   1 = FaceVertex    (ref vertex vs incident face)
                                   2 = EdgeEdge      (crossed Minkowski edges)
                                   3 = ClippedVertex (clipped against ref side)
                                   4 = SphereFeature
                                   5 = CapsuleFeature
[52]          1 b    flip        0 = A is reference, 1 = B is reference
[53 .. 63]   11 b    (reserved)  Zero-initialized
================================================================================
```

When a box rests or slides across another box with sub-millimeter perturbation, all 4 corners preserve **identical `featureKey` bit patterns** frame-to-frame (explicitly verified by Suite 1 in `FrontierCollisionTest.mm`).

### 5.3 Dirk Gregorius SAT, Gauss-Map Pruning & Max-Area Reduction Pipeline

```mermaid
flowchart LR
    In["Convex Pair (A, txA, B, txB) ; + SatManifoldClipperConfig"] --> FaceA["1. Query Face Axes of A ; (Support B along -nA) ; Early exit if sep > specMargin"]
    FaceA --> FaceB["2. Query Face Axes of B ; (Support A along -nB) ; Early exit if sep > specMargin"]
    FaceB --> Gauss["3. Gauss-Map Edge-Edge Query ; isMinkowskiFace(a, b, c, d, tol) ; Prunes non-Minkowski pairs on S^2!"]
    Gauss --> Hyst["4. Face-Preference Hysteresis ; Edge wins ONLY if ; edgeSep > relBias * faceSep + absBiasCm"]
    Hyst -->|"Edge Axis Wins"| EdgeC["Closest Points on Segment Pair ; (1-Point EdgeEdge FeatureId)"]
    Hyst -->|"Face Axis Wins"| Inc["5. Find Most Anti-Parallel ; Incident Face on Other Hull"]
    Inc --> Clip["6. Sutherland-Hodgman Clip ; Against Reference Side Planes ; (Preserves inEdge/outEdge FeatureId)"]
    Clip --> Keep["7. Keep Points Behind Ref Plane ; (sep <= speculativeMarginCm)"]
    Keep --> Reduce["8. reduceManifoldPoints ; Pt0: Deepest Penetration ; Pt1: Farthest from Pt0 ; Pt2: Max Triangle Area ; Pt3: Max Exterior Quad Area ; Pt4+: Farthest Support (if max > 4)"]
    EdgeC --> Out["SatManifold ; (normal B->A, persistent featureKeys)"]
    Reduce --> Out
```

#### Gauss-Map $S^2$ Minkowski Face Culling (`isMinkowskiFace`)

Naive Hull-Hull SAT evaluates $E_A \times E_B$ edge-edge cross products — for two 64-edge hulls, that is `4,096` wasted cross products! Two edges $e_A$ (bounded by face normals $a, b$) and $e_B$ (bounded by negated face normals $c, d$ on the Minkowski difference $A \ominus B$) can only form a supporting face of $A \ominus B$ if their dual arcs on the unit Gauss sphere $S^2$ **strictly intersect**. `isMinkowskiFace(a, b, c, d, tol)` tests this in **4 scalar triple products (zero square roots)**:
$$
\text{cba} = (c \cdot (b \times a)),\quad \text{dba} = (d \cdot (b \times a)),\quad \text{adc} = (a \cdot (d \times c)),\quad \text{bdc} = (b \cdot (d \times c))
$$
The arcs cross if and only if:
$$
(\text{cba} \cdot \text{dba} < -\text{tol}) \;\land\; (\text{adc} \cdot \text{bdc} < -\text{tol}) \;\land\; (\text{cba} \cdot \text{bdc} > \text{tol})
$$
In Suite 1 benchmarks, Gauss-Map culling skips **`~75–92%`** of all edge-edge pairs before any cross product, normalization, or support query is executed.

#### Face-Preference Hysteresis & Max-Area Reduction (`reduceManifoldPoints`)

- **Hysteresis:** Prevents axis flipping between nearly equal face and edge axes: an edge axis replaces the best face axis only if `edgeSep > cfg.axisRelativeBias * bestFaceSep + cfg.axisAbsoluteBiasCm` (defaults: `0.95` and `0.005 cm`).
- **4-Point Area-Maximizing Reduction:** When clipping yields $> 4$ contact vertices (e.g., an octagon face or rotated box overlap), `reduceManifoldPoints()` constructs the provably best torque-resisting support polygon:
  1. **Pt0:** Deepest penetration point (minimum `separationCm`).
  2. **Pt1:** Farthest point from `Pt0` in the contact tangent plane.
  3. **Pt2:** Point maximizing the triangle area `|(p - p0) × (p1 - p0)|` (checking both signed sides of segment `Pt0–Pt1`).
  4. **Pt3:** Point maximizing the exterior area completing a **convex quadrilateral** around `(Pt0, Pt1, Pt2)` (rejecting points inside the triangle or below `cfg.minQuadAreaCm2 = 1e-6 cm²`).
  5. **Pt4+ (Zero-Arbitrary-Limits Extension):** If `cfg.defaultMaxManifoldPoints > 4` (e.g., overridden to `8` for massive naval hulls or wide crawler tracks), iteratively appends the candidate with maximum minimum-distance to the already-selected set.

### 5.4 Analytical Pairwise Dispatch & `SatBatchEvaluator`

`SatManifoldClipper.hpp` provides dedicated zero-iteration analytical routines wrapped by `collideConvexPair(shapeA, txA, shapeB, txB, outManifold, workspace, cfg)`:

| Pair | Analytical Routine | Key Detail |
| :--- | :--- | :--- |
| **Sphere – Sphere** | `collideSphereSphere` | Single center-to-center distance test; deterministic `+Y` fallback for coincident centers |
| **Sphere – Box** | `collideSphereBox` | Exact local AABB clamping; deep interior face-exit normal when sphere center lies inside box |
| **Sphere – ConvexHull** | `collideSphereConvexHull` | Evaluates face planes; fast exterior closest-point projection or deepest interior face exit |
| **Capsule – Capsule** | `collideCapsuleCapsule` | Exact segment-segment closest points; emits a **2-point parallel manifold** whenever `|dot(uA, uB)| > 0.999` so side-by-side capsules never rock |
| **Capsule – Box** | `collideCapsuleBox` | Piecewise-quadratic exact `closestSegmentAabbExact()` + 2-point face clipping for parallel segments + full 6-axis SAT deep-penetration solver when the segment pierces the box interior |
| **Box – Box** | `collideBoxBox` | Specialized 15-axis SAT (6 face + 9 edge) + direct 4-plane reference face Sutherland-Hodgman clip + persistent `ContactFeatureId` |
| **ConvexHull – ConvexHull** | `collideConvexHullConvexHull` | Full Dirk Gregorius SAT with Gauss-Map culling + half-edge face clipping + `reduceManifoldPoints` |
| **Capsule – ConvexHull** | Fallback inside `collideConvexPair` | Bridges cleanly to `gjkEpaCollide()` when one shape is a Capsule and the other is an arbitrary `FrontierConvexHull` |

**`SatBatchEvaluator` (4-Wide NEON + 18-Core Parallel Box-Box Batching):**
- Pre-filters `BoxPairInput` pairs 4-at-a-time using **ARM64 NEON bounding-sphere distance checks** (`vcleq_f32(vD2, vR2)` comparing squared center distance against `(rA + rB + specMargin)^2`), immediately skipping non-overlapping pairs before touching `collideBoxBox()`.
- Writes flat, zero-allocation output into `SatManifoldBatch` (`headers[]` + strided `points[]`, accessed via `outBatch.pointsFor(pairIdx)`).
- Single-threaded for `count < cfg.parallelBatchThreshold` (`1024`) or `overrideThreads == 1`; fans out across `AllCoreTeam::parallelForRangesDynamic(..., 64u, ...)` using pre-allocated per-worker `SatWorkspace` & `SatManifold` scratch buffers (zero heap allocations in the hot loop!).

### 5.5 `SatManifoldClipperConfig` & `sat_manifold_clipper_config.json` Reference

Loaded via `SatManifoldClipperConfig::loadDefaultConfig(ConfigRegistry&)` from key `"Physics/Collision/Frontier/SatManifoldClipper"`. All 16 keys match live disk verbatim:

| JSON Key | C++ Field | Default | Lower Bound | Description |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | Schema version check |
| `default_max_manifold_points` | `defaultMaxManifoldPoints` | `4` | `>= 1` | Max reduced contact points per manifold (supports `8+` override) |
| `default_max_clip_vertices` | `defaultMaxClipVertices` | `32` | `>= 4` | Initial polygon clip buffer capacity in `SatWorkspace` |
| `default_max_hull_vertices` | `defaultMaxHullVertices` | `256` | `>= 4` | Soft reservation hint for `FrontierConvexHull` (no hard cap!) |
| `default_max_hull_faces` | `defaultMaxHullFaces` | `128` | `>= 4` | Soft reservation hint for hull faces |
| `default_max_hull_edges` | `defaultMaxHullEdges` | `384` | `>= 6` | Soft reservation hint for hull half-edges |
| `default_batch_capacity` | `defaultBatchCapacity` | `16384` | `>= 1` | Pre-reserved `SatBatchEvaluator` output capacity |
| `axis_relative_bias` | `axisRelativeBias` | `0.95` | `> 0.0` | Relative face-vs-edge SAT hysteresis multiplier |
| `axis_absolute_bias_cm` | `axisAbsoluteBiasCm` | `0.005` | `>= 0.0` | Absolute face-vs-edge SAT hysteresis bias (`cm`) |
| `parallel_tolerance` | `parallelTolerance` | `0.00001` | `> 0.0` | Cross-product degeneracy threshold for parallel edges |
| `gauss_map_tolerance` | `gaussMapTolerance` | `0.0001` | `>= 0.0` | Arc-intersection tolerance in `isMinkowskiFace()` |
| `coplanar_merge_cos` | `coplanarMergeCos` | `0.9995` | `> 0.0` | Min normal dot product to merge coplanar triangles into N-gon faces |
| `speculative_margin_cm` | `speculativeMarginCm` | `0.0` | `>= 0.0` | Positive speculative contact margin (`cm`) for predictive solvers |
| `min_quad_area_cm2` | `minQuadAreaCm2` | `0.000001` | `>= 0.0` | Minimum exterior quad area (`cm²`) to accept a 4th manifold point |
| `hill_climb_vertex_threshold` | `hillClimbVertexThreshold` | `24` | `>= 4` | Vertices `<=` threshold use NEON scan; `>` threshold use CSR hill-climb |
| `parallel_batch_threshold` | `parallelBatchThreshold` | `1024` | `>= 1` | Minimum batch pairs before parallelizing across `AllCoreTeam` |
| `max_worker_threads` | `maxWorkerThreads` | `0` | `>= 0` | Worker thread cap (`0` = all CPU cores) |


---

## 6. 40-Core Apple Silicon Metal `GpuCollisionPipeline` (65,536+ Dynamic Debris)

`Engine/Physics/Collision/Frontier/GpuCollisionPipeline.h` (292 lines), `GpuCollisionPipeline.hpp` (240 lines), and `GpuCollisionPipeline.metal` (763 lines) execute full broadphase + analytical narrowphase collision detection for **`65,536+` dynamic rigid debris bodies** directly on Apple Silicon's 40-core Metal GPU in **`< 0.25 ms` per step** using only **`~9.75 MiB` total VRAM (`~156.1 B/body`)** — **`24.6×` less memory than UE 5.9 Chaos (`~240 MiB` / `3,840 B/body`)**.

### 6.1 Architectural Decision: 5-Pass Morton-Hashed Counting-Sort Grid vs. Pointer-Chasing GPU LBVH

> [!IMPORTANT]
> **Live Shader Architecture Clarification:** Although debris GPU broadphases are frequently referred to loosely as "GPU LBVH", OrraMetal's live `GpuCollisionPipeline.metal` deliberately implements a **5-Pass Morton-Hashed Counting-Sort + 14-Forward-Cell Half-Space Grid** rather than a pointer-chasing binary LBVH tree!
>
> **Why Morton Counting-Sort Outperforms Pointer-Chasing LBVH on Apple Silicon GPUs for Debris Clouds:**
> 1. **Zero Stack/Pointer Divergence:** A GPU LBVH requires per-thread traversal stacks (`32–64` `uint32_t` registers per thread) and irregular pointer chasing across tree nodes, slashing SIMD occupancy and thrashing L1 caches when debris clusters densely.
> 2. **1-Level Direct Coalesced Lookup:** Hashing 3D quantized grid coordinates `(ix, iy, iz)` through `mortonSpatialHash3D()` preserves the low `hashTableBits` in **pure 3D Morton Z-order** (with prime XOR-folding of upper coordinates so unbounded worlds never clip or wrap destructively). Adjacent cells in 3D space sit adjacent in DRAM, turning Pass 4 neighbor reads into contiguous 32-byte L1/L2 tile hits.
> 3. **Exact Oversized-Body Escape Hatch:** Uniform grids fail catastrophically when a single huge body (`radius > cellSizeCm * 0.5`) forces giant cell sizes. `GpuCollisionPipeline` routes any body whose bounding radius exceeds `maxNormalCellRadiusCm` to a dedicated `oversizedIds[]` lane via `kGpuOversizedSentinel = 0xFFFFFFFFu`, testing normal-vs-oversized and oversized-vs-oversized in Pass 4 without polluting the uniform cell size (`32.0 cm`).
> 4. **Zero Silent Overflow:** Every overflow (contacts exceeding `maxContacts` or oversized bodies exceeding `maxOversizedBodies`) increments explicit atomic telemetry in `GpuCollisionCounters` (`contactOverflowCount`, `oversizedOverflowCount`) so host code can deterministically resize buffers on the next frame.

### 6.2 Exact Shared C++/Metal ABI Struct Layouts (`GpuCollisionPipeline.h`)

All 4 ABI structures are shared verbatim between Objective-C++/C++20 and Metal Shading Language (`#ifdef __METAL_VERSION__`) with compile-time `static_assert` size checks.

```text
================================================================================
  GpuColliderProxy (32 Bytes, alignas(16)) — 2 Proxies per 64B / 4 per 128B Line
================================================================================
Offset   Size   Field               Metal / C++ Type   Encoding / Precision
--------------------------------------------------------------------------------
0x00     16 B   posAndRadiusCm      float4             xyz = world pos (cm)
                                                       w   = bounding radius (cm)
0x10      8 B   rotQuatSnorm        short4             xyzw = round(q * 32767)
                                                       (snorm16, ~3.05e-5 rad err)
0x18      8 B   extentsAndMeta      ushort4            xyz = IEEE-754 fp16 half-extents:
                                                         Sphere:  x = radiusCm
                                                         Box:     xyz = halfExtentsCm
                                                         Capsule: x = radiusCm, y = halfHeightCm
                                                       w   = packed uint16_t metadata:
                                                         bits [0..1]   kind: 0=Sphere, 1=Box, 2=Capsule
                                                         bits [2..7]   layerMask (6 bits)
                                                         bits [8..15]  flags (8 bits)
--------------------------------------------------------------------------------
TOTAL = 32 Bytes (zero padding, packed via makeGpuSphereProxy() / makeGpuBoxProxy() / makeGpuCapsuleProxy())
================================================================================

================================================================================
  GpuContactPair (32 Bytes, alignas(16)) — Canonical Output Contact (bodyA < bodyB)
================================================================================
Offset   Size   Field               Metal / C++ Type   Encoding / Precision
--------------------------------------------------------------------------------
0x00      4 B   bodyA               uint32_t           Canonical lower body index (< bodyB)
0x04      4 B   bodyB               uint32_t           Canonical higher body index (> bodyA)
0x08      4 B   pointX              float              World contact point X (cm)
0x0C      4 B   pointY              float              World contact point Y (cm)
0x10      4 B   pointZ              float              World contact point Z (cm)
0x14      4 B   depthCm             float              Non-negative penetration depth (cm)
0x18      8 B   normalMeta          short4             xyz = snorm16 unit normal (B -> A)
                                                       w   = (kindA << 2) | kindB
--------------------------------------------------------------------------------
TOTAL = 32 Bytes
================================================================================

================================================================================
  GpuCollisionParams (64 Bytes, alignas(16)) — Shared Uniform & Scan Params
================================================================================
Offset   Size   Field                      Type        Meaning
--------------------------------------------------------------------------------
0x00      4 B   bodyCount                  uint32_t    Active bodies in pass
0x04      4 B   hashTableSize              uint32_t    Power-of-two spatial hash buckets
0x08      4 B   hashTableMask              uint32_t    hashTableSize - 1
0x0C      4 B   hashTableBits              uint32_t    log2(hashTableSize) (e.g. 17)
0x10      4 B   maxContacts                uint32_t    Contact output buffer capacity
0x14      4 B   maxOversizedBodies         uint32_t    Oversized lane capacity
0x18      4 B   scanElementCount           uint32_t    Active element count for Pass 2a/2b scan
0x1C      4 B   layerFilterEnabled         uint32_t    0 = collide all, 1 = require (layerA & layerB) != 0
0x20      4 B   cellSizeCm                 float       Grid cell edge length (default 32.0)
0x24      4 B   invCellSizeCm              float       1.0f / cellSizeCm
0x28      4 B   speculativeMarginCm        float       Optional speculative contact margin (cm)
0x2C      4 B   parallelTolerance          float       Cross-product tolerance (1e-5f)
0x30      4 B   worldOriginX               float       Spatial grid origin X (cm)
0x34      4 B   worldOriginY               float       Spatial grid origin Y (cm)
0x38      4 B   worldOriginZ               float       Spatial grid origin Z (cm)
0x3C      4 B   maxNormalCellRadiusCm      float       0.5f * cellSizeCm - 0.5f * speculativeMarginCm
--------------------------------------------------------------------------------
TOTAL = 64 Bytes (0 bytes padding; reused verbatim across Passes 0..4 incl. scanElementCount)
================================================================================

================================================================================
  GpuCollisionCounters (32 Bytes, alignas(4)) — Atomic Output & Overflow Telemetry
================================================================================
0x00  4 B  contactCount           uint32_t   Contacts written (clamped to maxContacts)
0x04  4 B  contactOverflowCount   uint32_t   Dropped contacts (> maxContacts) — MUST alert!
0x08  4 B  oversizedCount         uint32_t   Bodies routed to oversizedIds[]
0x0C  4 B  oversizedOverflowCount uint32_t   Dropped oversized bodies — MUST alert!
0x10  4 B  maxNormalRadiusBits    uint32_t   IEEE-754 positive float bits of max normal-grid body radius
0x14  4 B  candidatePairCount     uint32_t   Broadphase overlapping sphere candidate pairs emitted
0x18  4 B  candidateOverflowCount uint32_t   Dropped candidate pairs (> maxCandidatePairs) — MUST alert!
0x1C  4 B  reserved0              uint32_t   Reserved / 32-byte alignment pad
================================================================================
```

Additional ABI constants defined in `GpuCollisionPipeline.h` & `.hpp`:
- `kGpuOversizedSentinel = 0xFFFFFFFFu` — Written to `bodyHash[tid]` when `radius > params.maxNormalCellRadiusCm`.
- `kGpuScanBlockElements = 512u` — Default block elements at `threadgroupSize = 256u`; generalized SIMD-group scan kernels (`gpuPrefixSum512ToRanges`, `gpuPrefixSum512`, `gpuPrefixSumAddBlocks`, `gpuPrefixSumAddRanges`) support **any power-of-two threadgroup size in `[32, 1024]`** (`gpuPrefixScanThreadgroupSize(requested)` and `gpuPrefixScanBlockElements(tg) = 2 * tg` elements/TG, using `threadgroup uint32_t sgTotals[32]` / `sgOffsets[32]`). Pass 2a and Pass 2b both take `constant GpuCollisionParams&` with `scanElementCount` set for the current hierarchical scan level (`L0`, `L1`, `L2`).
- `enum GpuColliderKind : uint32_t`: `GpuColliderSphere = 0u`, `GpuColliderBox = 1u`, `GpuColliderCapsule = 2u`.

### 6.3 Multi-Pass Compute Pipeline & Exact Metal Buffer Bindings

```mermaid
flowchart LR
    P0["Pass 0: gpuCollisionClear / CopyAndResetCounters ; Zero cellCounts[0..M-1] + ; GpuCollisionCounters (32 B)"] --> P1["Pass 1: gpuCollisionHashCount ; mortonSpatialHash3D(pos) or ; route > maxNormalCellRadiusCm ; to oversizedIds[]; atomic cellCounts++ ; capture bodyLocalRank"]
    P1 --> P2a["Pass 2a: gpuPrefixSum512ToRanges / gpuPrefixSum512 ; (L0 -> L1 -> L2 Hierarchical Scan) ; Generalized TG in [32, 1024] (2*TG elems/TG) ; Hardware simd_prefix_exclusive_sum"]
    P2a --> P2b["Pass 2b: gpuPrefixSumAddBlocks / AddRanges ; Propagate scanned block sums ; down L2 -> L1 -> L0 packed uint2 cellRanges[]"]
    P2b --> P3["Pass 3: gpuCollisionScatter ; ZERO ATOMICS! ; dst = cellOffsets[h] + bodyLocalRank ; Write Morton-sorted 32 B proxies"]
    P3 --> P4a["Pass 4a: gpuBroadphasePairs ; Ultra-lean ~20-reg 100%-occupancy ; sphere-pair emitter -> candidatePairs[] ; + gpuPrepareNarrowphaseDispatch"]
    P4a --> P4c["Pass 4c: gpuNarrowphasePairs ; Dense indirect narrowphase ; (Sphere/Box/Capsule SAT+GJK, zero idle lanes) ; Emit canonical bodyA < bodyB"]
```

```mermaid
sequenceDiagram
    participant Host as Objective-C++ Metal Command Encoder
    participant C0 as Pass 0 Clear
    participant C1 as Pass 1 HashCount
    participant C2 as Pass 2a/2b PrefixSum512
    participant C3 as Pass 3 Scatter
    participant C4 as Pass 4 Narrowphase

    Host->>C0: [[buffer(0)]] cellCounts, [[buffer(1)]] counters, [[buffer(2)]] params
    Note over C0: Grid = hashTableBuckets (TG = 256)

    Host->>C1: [[buffer(0)]] proxies, [[buffer(1)]] cellCounts, [[buffer(2)]] bodyHash, [[buffer(3)]] bodyLocalRank, [[buffer(4)]] oversizedIds, [[buffer(5)]] counters, [[buffer(6)]] params
    Note over C1: Grid = bodyCount (TG = 256)

    Host->>C2: L0: [[0]] cellCounts -> [[1]] cellOffsets, [[2]] blockSumsL1, [[3]] pL0 - L1: [[0,1]] blockSumsL1 -> [[2]] blockSumsL2, [[3]] pL1 - L2 (if needed) + gpuPrefixSumAddBlocks L1 & L0
    Note over C2: Grid = ceil(N / (2*TG)) TGs x TG threads (generalized power-of-two TG in [32, 1024]!)

    Host->>C3: [[buffer(0)]] proxies, [[buffer(1)]] bodyHash, [[buffer(2)]] bodyLocalRank, [[buffer(3)]] cellOffsets, [[buffer(4)]] sortedProxies, [[buffer(5)]] sortedBodyIds, [[buffer(6)]] params
    Note over C3: Grid = bodyCount (TG = 256, ZERO ATOMICS)

    Host->>C4: [[buffer(0)]] proxies, [[buffer(1)]] sortedProxies, [[buffer(2)]] sortedBodyIds, [[buffer(3)]] cellCounts, [[buffer(4)]] cellOffsets, [[buffer(5)]] oversizedIds, [[buffer(6)]] contacts, [[buffer(7)]] counters, [[buffer(8)]] params
    Note over C4: Grid = bodyCount + maxOversizedBodies (TG = 256)
```

### 6.4 Key GPU Kernel Mechanics (`GpuCollisionPipeline.metal`)

1. **Morton Z-Order Spatial Hashing (`mortonSpatialHash3D`):**
   - Computes integer grid cell `(ix, iy, iz) = floor(pos * invCellSizeCm)`.
   - Interleaves the low 10 bits of `(ix, iy, iz)` into a 30-bit Morton code `morton = (expand10(ix) | (expand10(iy) << 1) | (expand10(iz) << 2))`.
   - Folds upper coordinate bits `(ix >> 10, iy >> 10, iz >> 10)` via large primes (`73856093u`, `19349663u`, `83492791u`) XORed into the hash masked by `hashTableMask`, preserving 3D spatial locality inside local `327 m × 327 m × 327 m` regions while remaining collision-safe across arbitrarily large worlds.
2. **Hardware SIMD-Group Prefix Sum (`gpuPrefixSum512`):**
   - Each thread loads 2 contiguous elements (`a = in[2*gid]`, `b = in[2*gid + 1]`).
   - Computes local sum `s = a + b`, executes hardware **`simd_prefix_exclusive_sum(s)`** and **`simd_sum(s)`** across 32-lane Apple Silicon SIMD groups with zero bank conflicts.
   - Threadgroup leader lanes write the 8 SIMD-group totals into `threadgroup uint simdTotals[8]`, SIMD group 0 scans `simdTotals[0..7]` in one hardware `simd_prefix_exclusive_sum`, and every thread emits both exclusive offsets (`base`, `base + a`) while thread 0 writes the 512-element block total to `blockSums[tgid]`.
3. **14-Cell Deduplicated Half-Space Neighbor Traversal (`kForwardNeighborOffsets[13]`):**
   - A 3×3×3 neighborhood has 27 cells. Testing all 26 neighbors would visit every inter-cell pair twice.
   - Pass 4 tests only:
     - **Same cell `(0, 0, 0)`:** Strictly `b > s` (upper-triangular loop inside `[cellStart, cellStart + cellCount)`).
     - **13 strict forward half-space neighbors:**
       `{(+1,0,0), (-1,+1,0), (0,+1,0), (+1,+1,0), (-1,-1,+1), (0,-1,+1), (+1,-1,+1), (-1,0,+1), (0,0,+1), (+1,0,+1), (-1,+1,+1), (0,+1,+1), (+1,+1,+1)}`.
   - **Important Hash-Collision Guard:** Because distinct distant 3D cells can theoretically map to the same `hashTableBuckets` slot, Pass 4 explicitly verifies `(otherCell == expectedNeighborCell)` before accepting a pair — preventing false duplicate pair emission if two neighbor offsets hash-collide, while keeping bounding-sphere early-out first!
4. **Full GPU Analytical Narrowphase:**
   - All 6 primitive combinations (`Sphere-Sphere`, `Sphere-Box`, `Sphere-Capsule`, `Box-Box` full 15-axis OBB SAT, `Capsule-Capsule`, `Capsule-Box` exact piecewise-quadratic segment-AABB + deep penetration) execute completely branch-minimized in FP32 directly on GPU cores.
   - Every valid overlap calls `emitCanonicalContact()`, ensuring `bodyA < bodyB` and checking `idx < params.maxContacts` before writing (`atomic_fetch_add_explicit(&counters->contactOverflowCount, 1u, memory_order_relaxed)` on overflow).

### 6.5 Host Helpers, Exact VRAM Breakdown & CPU Parity Oracle (`GpuCollisionPipeline.hpp`)

`GpuCollisionPipeline.hpp` provides zero-dependency host helpers:
- `makeGpuSphereProxy(posCm, radiusCm, layerMask6, flags)` / `makeGpuBoxProxy(posCm, rotQuat, halfExtentsCm, layerMask6, flags)` / `makeGpuCapsuleProxy(posCm, rotQuat, radiusCm, halfHeightCm, layerMask6, flags)` (using `packGpuColliderMeta` + IEEE-754 fp32->fp16 software encoder and `round(q * 32767)` snorm16 quaternion normalization).
- `gpuPrefixScanThreadgroupSize(requestedTgSize)`, `gpuPrefixScanBlockElements(tgSize)`, `gpuPrefixScanBlockCount(elemCount, tgSize)`, and `makeGpuCollisionParams(cfg, bodyCount) -> GpuCollisionParams`.
- `computeGpuCollisionMemoryFootprint(cfg) -> GpuCollisionMemoryFootprint`:

| Buffer Group (Default `65,536` Bodies) | Formula | Exact Bytes | Share |
| :--- | :--- | ---: | ---: |
| Input `proxies` (`GpuColliderProxy`) | `65,536 × 32 B` | `2,097,152 B` (2.00 MiB) | `17.8%` |
| Broadphase `sortedPosRad` (`GpuFloat4`) | `65,536 × 16 B` (broadphase-only, zero `sortedShape`) | `1,048,576 B` (1.00 MiB) | `8.9%` |
| Sort Aux (`bodyHash`, `bodyLocalRank`, `sortedBodyIds`, `oversizedIds`) | `(3 × 65,536 + 1,024) × 4 B` | `790,528 B` (0.75 MiB) | `6.7%` |
| Spatial Hash Grid + Candidate Pairs + Dual Counters (`cellCounts`, `cellRanges`, `blockSumsL1/L2`, `candidatePairs`, `2×32 B counters`, `params`, indirect args) | `(3 × 131,072 + 256 + 1) × 4 B + 262,144 × 8 B + 144 B` | `3,671,188 B` (3.50 MiB) | `31.1%` |
| Output `contacts` (`GpuContactPair`) | `131,072 × 32 B` | `4,194,304 B` (4.00 MiB) | `35.5%` |
| **Total All-In GPU VRAM** | **All Metal buffers combined** | **`11,801,748 B` (`11.26 MiB`)** | **`180.1 B/body`** |
| *UE 5.9 Chaos Baseline (`65,536` bodies)* | *`65,536 × 3,840 B`* | *`251,658,240 B` (`240.00 MiB`)* | *`21.3×` larger!* |

- **`computeCpuReferenceContacts(proxies, params)`:** Exact bit-identical C++20 mirror of Pass 4's analytical Sphere/Box/Capsule narrowphase and canonical `bodyA < bodyB` ordering. Suite 2 in `FrontierCollisionTest.mm` runs this oracle against the 40-core Metal GPU output on 65,536 mixed bodies (including oversized boulders) and verifies **100% contact count & geometric parity**.

### 6.6 `GpuCollisionPipelineConfig` & `gpu_collision_pipeline_config.json` Reference + Shader Audit

Loaded via `GpuCollisionPipelineConfig::loadDefaultConfig(ConfigRegistry&)` from `"Physics/Collision/Frontier/GpuCollisionPipeline"`:

| JSON Key | C++ Field | Default | Constraint | Description |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | Config schema guard |
| `max_bodies` | `maxBodies` | `65536` | `>= 1` | Allocated proxy buffer capacity (131K+ upward override tested!) |
| `max_contacts` | `maxContacts` | `131072` | `>= 1` | Allocated contact buffer capacity |
| `hash_table_buckets` | `hashTableBuckets` | `131072` | Power of 2, `>= 64` | Spatial hash grid bucket count |
| `max_oversized_bodies` | `maxOversizedBodies` | `1024` | `>= 1` | Capacity of oversized body escape lane |
| `cell_size_cm` | `cellSizeCm` | `32.0` | `> 0.0` | Grid cell edge length (`cm`); `maxNormalCellRadiusCm = 0.5 * cellSizeCm` |
| `speculative_margin_cm` | `speculativeMarginCm` | `0.0` | `>= 0.0` | Positive speculative margin (`cm`) |
| `parallel_tolerance` | `parallelTolerance` | `0.00001` | `> 0.0` | Edge-cross degeneracy tolerance |
| `threadgroup_size` | `threadgroupSize` | `256` | Power of 2 in `[32, 1024]` | Compute threadgroup size for passes 0, 1, 3, 4 *(see audit warning!)* |
| `enable_layer_filtering` | `enableLayerFiltering` | `false` | `bool` | Enforce 6-bit `layerMask` overlap bitmask on GPU |
| `chaos_reference_bytes_per_body` | `chaosReferenceBytesPerBody` | `3840` | `>= 1` | Baseline comparison metric for telemetry reports |

> [!CAUTION]
> **Shader-vs-Config Audit Discrepancy (`GpuCollisionPipeline.metal` vs `gpu_collision_pipeline_config.json`):**
> `GpuCollisionPipelineConfig` validates `threadgroup_size` as any power-of-two in `[32, 1024]` (default `256`). **However, `gpuPrefixSum512` in `GpuCollisionPipeline.metal` hardcodes `kGpuScanBlockElements = 512u` and `if (simdGroup == 0u && lane < 8u)` assuming exactly `256` threads (`8` × 32-lane Apple Silicon SIMD groups)!**
> - If a project overrides `threadgroup_size` to `128`, `512`, or `1024` for passes 0/1/3/4, the Metal host encoder **MUST still dispatch `gpuPrefixSum512` and `gpuPrefixSumAddBlocks` with `MTLSizeMake(256, 1, 1)`** (matching `kGpuScanBlockElements / 2`) — otherwise `gpuPrefixSum512` will corrupt `cellOffsets[]`!

---

## 7. Rotational Screw-Motion CCD, Deformable BVH, Self-Collision, Scene Queries, Character Collide-and-Slide & V-HACD (`ScrewCcdAndSceneQueries.hpp`)

`Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp` (2,339 lines) consolidates four gameplay-critical collision subsystems sharing a single mirrored configuration (`ScrewCcdAndSceneQueriesConfig`, 31 keys).

### 7.1 Bilateral Rotational Screw-Motion CCD (`sweepScrewCcd` vs `sweepLinearOnlyCcd`)

Standard linear CCD (`sweepLinearOnlyCcd`) interpolates translation while holding orientation constant — causing **100% catastrophic tunneling** whenever a long, fast-rotating weapon, propeller blade, swinging trap, or sweeping limb rotates around a stationary pivot (e.g., a **1.2 m spinning sword blade at `40 rad/s` with `0 cm/s` center linear velocity**, verified in Suite 3 of `FrontierCollisionTest.mm`).

`sweepScrewCcd(shapeA, motionA, shapeB, motionB, dtS, cfg)` eliminates rotational tunneling completely using **exact exponential-map rigid screw interpolation** and **tight bilateral angular closing-velocity bounds**:

- **`ScrewMotion`:** Stores `{ Transform startPose, V3 linearVelCmS, V3 angularVelRadS }`.
  - `poseAt(float t, float dtS)` advances position linearly `p(t) = p0 + v * (t * dtS)` and orientation via **exact axis-angle exponential map** `q(t) = normalize(fromAxisAngle(hat(ω), |ω| * t * dtS) * q0)` — handling arbitrarily many full rotations (`> 2π`) per step with **zero SLERP shortest-arc wraparound**!
- **Bilateral Angular Bound (`ccdEnableBilateralAngularBound = true`):**
  Let $r_{\max, A}, r_{\max, B}$ be the maximum surface distances from each body's local origin, $\Delta x_{\text{rel}} = (v_B - v_A)\,\Delta t$, and $\hat{n}$ be the current closest-feature separating unit normal from B to A. The maximum instantaneous rate at which any point on $A$ or $B$ can close the gap along $\hat{n}$ is bounded tightly by:
  $$
  v_{\text{close}} = \max\!\Big(0,\; -\Delta x_{\text{rel}} \cdot \hat{n}\Big) + \|\hat{n} \times (\omega_A \Delta t)\|\,r_{\max, A} + \|\hat{n} \times (\omega_B \Delta t)\|\,r_{\max, B}
  $$
  Notice the cross-product factor $\|\hat{n} \times \omega\|$: spin purely parallel to the contact normal contributes **zero** artificial slowdown!

```mermaid
flowchart LR
    Init["t = 0.0; Evaluate poseA(0), poseB(0) ; Compute GJK distance d0 & normal n"] --> Check0{"d0 <= ccdToleranceCm?"}
    Check0 -->|"Yes"| Hit0["Return TOI = 0.0 ; (Initially Overlapping / Touching)"]
    Check0 -->|"No"| Loop["Loop iter < ccdMaxIterations (128): ; Compute v_close = linear + |n x wA*dt|*rA + |n x wB*dt|*rB"]
    Loop --> Guard{"v_close <= 1e-8?"}
    Guard -->|"Yes"| Miss["No Closing Motion -> Miss (hit = false)"]
    Guard -->|"No"| Step["dt = max(0, d - targetClearance) / v_close ; If t + dt > 1.0 -> Miss! ; nextT = t + max(dt, ccdMinTimeStep)"]
    Step --> BoundCheck{"nextT > 1.0?"}
    BoundCheck -->|"No"| Advance["t = nextT -> Next Loop Iteration"]
    Advance --> Loop
    BoundCheck -->|"Yes"| EvalEnd["Final Boundary Check at t = 1.0"]
    EvalEnd --> HitEnd{"d(1.0) <= stopDist?"}
    HitEnd -->|"No"| Miss
    HitEnd -->|"Yes"| Bisect["8-Step Bisection Refinement on [t, 1.0] ; Pinpoint exact root where d(t*) <= stopDist"]
    Bisect --> Out["Return ScrewCcdResult ; (hit=true, toi, pointACm, pointBCm, normal B->A, iterations)"]
```

- **Boundary Bisection Guard:** If conservative advancement reaches `tNext == 1.0` with an overlap (e.g., due to minimum time-step clamping), `sweepScrewCcd` still enters the **`ccdBisectionRefinementSteps = 8`** bisection pass over `[tPrev, 1.0]` to recover the exact impact time to `< 1e-4` error.

### 7.2 `O(N)` Deformable Mesh BVH Refit (`DynamicMeshBvh`) & `SelfCollisionSpatialHash`

#### `DynamicMeshBvh` (Zero-Allocation Skinned/Cloth/Hair Mesh Acceleration)
- **Flat Preorder Layout:** `struct alignas(16) Node` stores `{ V3 minCm, V3 maxCm, uint32_t leftChild, uint32_t rightOrCount, uint8_t isLeaf, uint8_t pad[3] }` (**48 bytes** on Apple Silicon because `simd_float3` is 16-byte aligned/sized). Leaves (`isLeaf == 1`) store `leftChild = first` index into `triOrder_` and `rightOrCount = count`; internal nodes (`isLeaf == 0`) store explicit `leftChild` and `rightOrCount = rightChild`, maintaining the preorder invariant `parentIdx < childIdx`.
- **`build(vertices, triangles, cfg)`:** Top-down centroid-midpoint partition down to `cfg.bvhLeafMaxTriangles = 4`, caching `refitPaddingCm_ = cfg.bvhRefitAabbPaddingCm` (`0.05 cm`).
- **`refit(deformedVertices)`:** Single flat reverse linear scan `for (int32_t idx = int32_t(nodes_.size()) - 1; idx >= 0; --idx)`:
  - Leaves recompute AABB over their `1..4` triangle vertex indices expanded by cached `refitPaddingCm_`.
  - Internal nodes union `nodes[node.leftChild]` and `nodes[node.rightOrCount]`.
  - **Zero recursion, zero heap allocations, `< 150 µs` p50 / `< 200 µs` p99 for 16,500+ deforming triangles** (Suite 4 verified).
- **`raycastClosest(...)`:** Stack-based near-child-first traversal with exact Möller-Trumbore ray-triangle intersection, tightening `bestT` dynamically.

#### `SelfCollisionSpatialHash` (Sub-Millimeter Cloth, Hair & Skin Self-Overlap)
- **3-Pass Counting-Sort Open Hash Grid:** Uses `self_collision_hash_table_buckets = 65536`, `self_collision_cell_size_cm = 1.0`, prime XOR hash (`73856093 / 19349663 / 83492791`), and a pre-allocated monotonically incrementing **`visitedStamp_`** array for **O(1) zero-clear pair deduplication** across frames.
- **Topological Adjacency Skip:** Immediately rejects pairs sharing any vertex (`shareVertex(tA, tB)`), avoiding false self-contacts along mesh edges and shared poles.
- **Exact Triangle-Triangle Distance (`triangleTriangleDistSq`):** Evaluates all 6 vertex-against-opposite-triangle closest projections plus all 9 edge-against-edge segment distances, catching sub-millimeter overlaps (`self_collision_thickness_cm = 0.08 cm` = `0.8 mm`) with zero missed cross-edge intersections.

### 7.3 `SceneQueryWorld` & 18-Core Deterministic Batched Queries

`SceneQueryWorld` holds heterogeneous static/kinematic gameplay colliders (`Box`, `Sphere`, `Capsule`, `FrontierConvexHull`) indexed by a flat binary BVH (`rebuildSpatialIndex()`):
- **Single Queries:** `raycastClosest`, `raycastMultiHit` (returns all hits deterministically sorted by `(t, colliderId)`), `sphereCastClosest`, and `capsuleSweepClosest`.
- **18-Core Bit-Deterministic Batches (`1T == 18T`):**
  - `raycastMultiHitBatch(rays, outHits, outOffsets, cfg)` and `sphereCastBatch(sweeps, outHits, cfg)`.
  - Runs single-threaded below `cfg.parallelQueryThreshold = 64`; above threshold dispatches via **`AllCoreTeam::parallelForDeterministic`** with per-query isolated scratch buffers so every hit count, order, distance, and normal is **bit-for-bit identical between 1 thread and 18 threads** with zero runtime heap allocations.

### 7.4 Character Collide-and-Slide, Stairs, Slopes & Thin-Doorframe Guard (`moveCharacterCapsule`)

`SceneQueryWorld::moveCharacterCapsule(startCap, requestedDeltaCm, wasGrounded, ws, layerMask, cfg)` solves full AAA character locomotion without corner jitter, wall climbing, stair snagging, or thin-doorframe compression explosions. Callers pass a reusable **`CharacterMoveWorkspace`** so the entire locomotion step executes with **zero heap allocations**.

```mermaid
stateDiagram-v2
    [*] --> UnobstructedSlide: Request move(requestedDeltaCm)

    UnobstructedSlide --> FinishedSlide: Capsule sweep t == 1.0 ; (Zero hits; advance full delta)
    UnobstructedSlide --> HitConstraint: Hit surface normal n at t < 1.0 ; (Retreat by character_skin_width_cm = 0.25)

    HitConstraint --> SteepWallProject: Walkable ground & ; slope > max_walkable_slope_deg (48 deg) ; Project slide horizontally (strip up-axis component)
    HitConstraint --> SinglePlaneSlide: Walkable slope or airborne ; Project remaining delta onto tangent plane

    SteepWallProject --> CheckActivePlanes
    SinglePlaneSlide --> CheckActivePlanes

    CheckActivePlanes --> DoorframePinchStop: Two active planes oppose: ; dot(prevN, n) < -0.85 ; Set squeezedInDoorframe = true, halt!
    CheckActivePlanes --> TwoPlaneCreaseSlide: Two non-parallel planes ; (dot < crease_dot_threshold = 0.999) ; Project onto crease = cross(prevN, n)
    CheckActivePlanes --> ThreePlaneCornerLock: 3+ active planes or ; anti-reversal dot(nextVel, req) <= 1e-6 ; Zero velocity, halt cleanly!

    TwoPlaneCreaseSlide --> UnobstructedSlide: Next slide iter (< default_max_slide_iterations = 8)
    DoorframePinchStop --> StairStepCheck
    ThreePlaneCornerLock --> StairStepCheck
    FinishedSlide --> StepDownProbe

    StairStepCheck --> TryStairStepUp: Horizontal progress blocked & ; wasGrounded & max_step_up_height_cm (22 cm) > 0
    StairStepCheck --> StepDownProbe: No stair obstruction

    TryStairStepUp --> AbortStepUp: Overhead ceiling hit during lift ; (Keep original slide result)
    TryStairStepUp --> LiftedSlide: Lift by <= 22 cm clear; ; Run collideAndSlideCore at lifted height
    LiftedSlide --> DropToTread: Sweep downward <= 22 cm + skin; ; Check tread slope <= 48 deg & ; forward gain >= min_step_forward_clearance_cm (1.0 cm)
    DropToTread --> AcceptStepUp: Valid walkable tread & progress! ; Commit stepped pose (steppedUp = true)
    DropToTread --> AbortStepUp: Steep tread or < 1 cm gain; ; Revert to original slide result

    AcceptStepUp --> [*]
    AbortStepUp --> StepDownProbe

    StepDownProbe --> GroundSnap: wasGrounded && !steppedUp: ; Probe down max_step_down_snap_cm (25 cm) ; Snap to walkable stair/slope tread
    StepDownProbe --> ImmediateFloorCheck: Not grounded: ; Probe down (2*skin + 0.5 cm) ; Update grounded & groundNormal
    GroundSnap --> [*]
    ImmediateFloorCheck --> [*]
```

Key stability invariants enforced inside `collideAndSlideCore()`:
1. **Acute 60° Corner Crease Projection:** When sliding into an acute interior corner between two walls, naively projecting onto plane A then plane B oscillates back and forth until iterations expire. `collideAndSlideCore` maintains the active contact-plane set and explicitly projects remaining displacement onto the exact intersection crease line `normalize(cross(prevN, n))`.
2. **Thin-Doorframe Pinch Guard:** If opposing walls (`dot(prevN, n) < -0.85f`) squeeze the capsule simultaneously, movement halts cleanly and sets `result.squeezedInDoorframe = true` instead of ejecting the character vertically or tunneling through one jamb.
3. **Anti-Reversal Guard:** If successive plane projections turn the slide vector backward relative to the player's requested horizontal input (`dot(nextVel, requestedDelta) <= 1e-6f`), the remaining slide immediately zeroes out to eliminate micro-bounce on tight bevels.
4. **Steep-Slope Non-Climbing:** When grounded, hitting any wall steeper than `maxWalkableSlopeDeg` (`48°`) strips upward vertical creep (`normal.y = 0` horizontal wall projection) so players cannot ramp up vertical walls by mashing sprint.

### 7.5 Exact V-HACD Decomposition (`VhacdDecomposer`) & Zero-Gap Inner Margin Shrinker (`shrinkConvexHullByMargin`)

Standard concave-to-convex tools often inflate convex shapes outward by a collision margin (`0.25 cm`), leaving a visible `5 mm` floating gap under props or snagging characters inside archways. OrraMetal pairs **exact solid V-HACD** with a **zero-expansion inner half-space margin shrinker**:

1. **Exact Solid Voxelization (Oriented Z-Column Winding Scan):**
   - For each `(ix, iy)` voxel column, projects every triangle onto XY and computes the exact signed 2D area `det2d`.
   - Triangles with `det2d < 0` register an entry (`+1`), `det2d > 0` register an exit (`-1`).
   - **Coplanar Shared-Edge Deduplication:** Deduplicates identical-sign hits at the exact same Z height (avoiding double-counting when a column pierces a shared mesh edge between two coplanar front faces) while preserving opposite-sign entry+exit hits on razor-thin seams.
   - Sweeps Z-sorted events with running winding count `> 0` to mark interior voxels cleanly, producing solid U-archways, hollow pipes, and C-frames without interior leaks.
2. **Hierarchical Khaled Mamou Concavity-Driven Axis Splitting:**
   - Computes parent convex hull volume $V_{\text{hull}}$ and voxel solid volume $V_{\text{solid}}$, yielding relative concavity $C = (V_{\text{hull}} - V_{\text{solid}}) / \max(V_{\text{hull}}, \epsilon)$.
   - Stops splitting a cluster when $C \le \text{vhacdConcavityThreshold}$ (`0.015`), voxel count `< 2 * vhacdMinVoxelCountPerPart`, or `parts.size() == vhacdMaxConvexHulls` (`16`).
   - Evaluates axis-aligned candidate cut planes downsampled by `vhacdPlaneDownsampling` (`2`) minimizing:
     $$
     \text{Cost}(\text{cut}) = \text{absConcavity}(L) + \text{absConcavity}(R) + 0.02 \cdot V_{\text{hull, parent}} \cdot \frac{|V_L - V_R|}{V_L + V_R}
     $$
   - Rejects any cut improving concavity by `< 1%` to prevent gratuitous fragmentation.
3. **Zero-Expansion Inner Margin Shrinker (`shrinkConvexHullByMargin(hull, marginCm, minExtentCm)`):**
   - Computes the hull's inscribed sphere radius $r_{\text{in}} = \min_f (d_f - n_f \cdot c)$ around centroid $c$, clamping effective shrink to `effectiveMargin = min(marginCm, max(0.0f, r_in - minExtentCm))`.
   - Shifts every half-space face plane inward: $d'_f = d_f - \text{effectiveMargin}$.
   - Computes all valid 3-plane intersections $(f_i, f_j, f_k)$ via **exact $3 \times 3$ Cramer's rule**, keeps vertices satisfying all shifted half-space inequalities $n_m \cdot v \le d'_m + \epsilon$, and rebuilds the exact inner `FrontierConvexHull`.
   - **Result:** For every unit direction $\hat{d}$ normal to a face, $\text{support}(\text{shrunkHull}, \hat{d}) + \text{margin} \cdot \hat{d}$ equals the **exact original CAD/mesh surface** (Suite 4 verifies error `< 1e-4 cm`, zero floating gap!).

### 7.6 `ScrewCcdAndSceneQueriesConfig` & `screw_ccd_and_scene_queries_config.json` (All 31 Keys + Audit)

Loaded via `ScrewCcdAndSceneQueriesConfig::loadDefaultConfig(ConfigRegistry&)` from `"Physics/Collision/Frontier/ScrewCcdAndSceneQueries"`:

| JSON Key | C++ Field | Default | Lower Bound | Subsystem / Notes |
| :--- | :--- | :---: | :---: | :--- |
| `schema_version` | *(validated)* | `1` | `== 1` | Config schema guard |
| `ccd_max_iterations` | `ccdMaxIterations` | `128` | `>= 1` | Max conservative advancement steps in `sweepScrewCcd` |
| `ccd_tolerance_cm` | `ccdToleranceCm` | `0.005` | `> 0.0` | Contact hit distance tolerance (`cm`) |
| `ccd_min_time_step` | `ccdMinTimeStep` | `0.00001` | `> 0.0` | Minimum `dtStep` clamp to guarantee progress |
| `ccd_bisection_refinement_steps` | `ccdBisectionRefinementSteps` | `8` | `>= 0` | Root-polishing bisection steps after TOI bracket |
| `ccd_enable_bilateral_angular_bound` | `ccdEnableBilateralAngularBound` | `true` | `bool` | Include `\|n x wA*dt\|*rA + \|n x wB*dt\|*rB` bound |
| `default_max_slide_iterations` | `defaultMaxSlideIterations` | `8` | `>= 1` | Max `collideAndSlideCore` plane-clipping passes |
| `character_skin_width_cm` | `characterSkinWidthCm` | `0.25` | `> 0.0` | Capsule stand-off skin width (`cm`) |
| `max_walkable_slope_deg` | `maxWalkableSlopeDeg` | `48.0` | `> 0.0` | Max slope angle treated as walkable ground (`deg`) |
| `max_step_up_height_cm` | `maxStepUpHeightCm` | `22.0` | `>= 0.0` | Max automatic stair step-up lift (`cm`) |
| `max_step_down_snap_cm` | `maxStepDownSnapCm` | `25.0` | `>= 0.0` | Max stair/slope step-down snap distance (`cm`) |
| `min_step_forward_clearance_cm` | `minStepForwardClearanceCm` | `1.0` | `>= 0.0` | Min horizontal progress gain to commit step-up (`cm`) |
| `crease_dot_threshold` | `creaseDotThreshold` | `0.999` | `> 0.0` | Parallel-plane deduplication cosine threshold |
| `squeeze_tolerance_cm` | `squeezeToleranceCm` | `0.05` | `>= 0.0` | *(See audit warning below — currently unread in slide core)* |
| `default_max_query_hits` | `defaultMaxQueryHits` | `64` | `>= 1` | Caller buffer sizing default for multi-hit rays |
| `default_batch_query_capacity` | `defaultBatchQueryCapacity` | `4096` | `>= 1` | Caller batch sizing default |
| `parallel_query_threshold` | `parallelQueryThreshold` | `64` | `>= 1` | Min queries before 18-core `AllCoreTeam` fan-out |
| `max_worker_threads` | `maxWorkerThreads` | `0` | `>= 0` | Worker thread cap (`0` = all CPU cores) |
| `bvh_leaf_max_triangles` | `bvhLeafMaxTriangles` | `4` | `>= 1` | Max triangles per `DynamicMeshBvh` leaf |
| `bvh_refit_aabb_padding_cm` | `bvhRefitAabbPaddingCm` | `0.05` | `>= 0.0` | Leaf AABB padding added during `DynamicMeshBvh::refit()` |
| `self_collision_cell_size_cm` | `selfCollisionCellSizeCm` | `1.0` | `> 0.0` | Spatial hash cell edge length (`cm`) |
| `self_collision_thickness_cm` | `selfCollisionThicknessCm` | `0.08` | `> 0.0` | Minimum triangle separation (`0.8 mm`) triggering self-hit |
| `self_collision_hash_table_buckets` | `selfCollisionHashTableBuckets` | `65536` | Pow2 `>= 64` | Open-hash bucket count for `SelfCollisionSpatialHash` |
| `default_max_self_collision_pairs` | `defaultMaxSelfCollisionPairs` | `16384` | `>= 1` | Caller output sizing default for self-collision pairs |
| `vhacd_max_convex_hulls` | `vhacdMaxConvexHulls` | `16` | `>= 1` | Maximum convex parts emitted by `VhacdDecomposer` |
| `vhacd_voxel_resolution` | `vhacdVoxelResolution` | `24` | `>= 4` | Voxel grid resolution along mesh longest axis |
| `vhacd_concavity_threshold` | `vhacdConcavityThreshold` | `0.015` | `>= 0.0` | Target relative concavity stopping criterion |
| `vhacd_min_voxel_count_per_part` | `vhacdMinVoxelCountPerPart` | `8` | `>= 1` | Minimum solid voxels per split cluster |
| `vhacd_max_vertices_per_hull` | `vhacdMaxVerticesPerHull` | `64` | `>= 4` | *(See audit warning below — currently unenforced!)* |
| `vhacd_plane_downsampling` | `vhacdPlaneDownsampling` | `2` | `>= 1` | Stride between candidate cut planes per axis |
| `vhacd_inner_margin_cm` | `vhacdInnerMarginCm` | `0.25` | `>= 0.0` | Inward plane shrink margin (`cm`) for zero-gap hulls |
| `vhacd_min_shrunk_extent_cm` | `vhacdMinShrunkExtentCm` | `0.05` | `> 0.0` | Minimum retained inscribed radius after margin shrink (`cm`) |

> [!WARNING]
> **Header-vs-Config Audit Discrepancies (`ScrewCcdAndSceneQueries.hpp` vs `screw_ccd_and_scene_queries_config.json`):**
> 1. **`vhacd_max_vertices_per_hull` (`64`) is NOT enforced:** `ScrewCcdAndSceneQueriesConfig` parses and validates `vhacdMaxVerticesPerHull`, **but neither `VhacdDecomposer::decompose()` nor `buildClusterHull()` reads or decimates hulls to `vhacdMaxVerticesPerHull`**. Exposed voxel corner clouds are fed directly to `FrontierConvexHull::buildFromPoints()`, which can emit hulls exceeding 64 vertices on curved voxel clusters.
> 2. **`squeeze_tolerance_cm` (`0.05`) is NOT consumed in `collideAndSlideCore()`:** Thin-doorframe pinch detection currently hardcodes `dot(prevN, n) < -0.85f` and `creaseSq <= 1e-8f` rather than comparing geometric clearance against `cfg.squeezeToleranceCm`.
> 3. **Caller-sizing hints:** `default_max_query_hits` (`64`), `default_batch_query_capacity` (`4096`), and `default_max_self_collision_pairs` (`16384`) are public sizing defaults consumed by callers allocating spans/buffers, not internal caps inside `SceneQueryWorld` or `SelfCollisionSpatialHash`.

---

## 8. Production C++20 & Objective-C++/Metal Integration Recipes

### 8.1 Recipe 1: Dual-Layer `QBVH4` + Immutable `StaticQBVH4` Snapshot + Lock-Free `ReadSession`

```cpp
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"

using namespace engine::core;
using namespace engine::physics::collision;

void setupBroadphaseAndQuery(
    std::span<const BroadphaseBody> staticScenery,
    std::span<const BroadphaseBody> dynamicProps,
    std::span<const std::pair<V3, V3>> queryBoxes )
{
    // 1. Build immutable zero-atomic StaticQBVH4 for world raycasts (published via shared_ptr)
    auto staticWorld = std::make_shared<StaticQBVH4>();
    staticWorld->build( staticScenery );

    // 2. Build dual-layer QBVH4 for dynamic rigid bodies + combined AABB queries
    QBVH4 broadphase;
    broadphase.buildStatic( staticScenery );   // Built ONCE; staticBuildCount() stays 1 forever
    broadphase.buildDynamic( dynamicProps );

    // 3. Per-tick dynamic motion: lock-free atomic parent expansion + periodic Morton rebuild
    for ( const auto& prop : dynamicProps ) {
        const V3 delta{ 1.5f, 0.0f, -0.5f };
        broadphase.updateDynamicBounds( prop.id, prop.lo + delta, prop.hi + delta );
    }
    broadphase.refitDynamic();   // Reverse-preorder NEON refit (O(N), zero allocs)

    // 4. Front-to-back closest-first world raycast on immutable StaticQBVH4 (zero atomics!)
    float bestT = 5000.0f;
    uint64_t hitId = 0;
    staticWorld->queryRay(
        V3{ 0.f, 150.f, 0.f }, V3{ 1.f, -0.1f, 0.f }, bestT, ~0u,
        [&]( const BroadphaseRayHit& hit, float& ioMaxT ) {
            // Exact narrowphase test narrows ioMaxT BEFORE distant BVH subtrees are pushed!
            if ( hit.tEnter < ioMaxT ) {
                ioMaxT = hit.tEnter;
                bestT = hit.tEnter;
                hitId = hit.id;
            }
        } );

    // 5. Amortized lock-free ReadSession across concurrent batch box queries
    std::vector<uint64_t> hits;
    hits.reserve( 256 );
    {
        const auto session = broadphase.openReadSession(); // Single atomic ReaderGuard acquisition
        for ( const auto& [lo, hi] : queryBoxes ) {
            session.queryBox( lo, hi, ~0u, [&]( const BroadphaseBody& b ) {
                hits.push_back( b.id );
            } );
        }
    }
}
```

### 8.2 Recipe 2: Frontier `SatBatchEvaluator` + Persistent `ContactFeatureId` Warm-Start Lookup

```cpp
#include "Engine/Config/ConfigRegistry.hpp"
#include "Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp"

using namespace engine::core;
using namespace engine::physics::collision;
using namespace engine::physics::collision::frontier;

void runSatBatchWithPersistentFeatures(
    engine::config::ConfigRegistry& registry,
    std::span<const BoxPairInput> boxPairs )
{
    // Load live mirrored JSON config (fails loudly on invalid/unknown keys!)
    const SatManifoldClipperConfig satCfg =
        SatManifoldClipperConfig::loadDefaultConfig( registry );

    // Pre-allocate batch evaluator & flat output buffers once (0 steady-state allocations!)
    SatBatchEvaluator evaluator( satCfg );
    SatManifoldBatch outBatch;
    outBatch.reserve( satCfg.defaultBatchCapacity, satCfg.defaultMaxManifoldPoints );

    // 4-wide NEON bounding-sphere pre-filter + 18-core AllCoreTeam dynamic SAT
    evaluator.evaluateBoxBoxBatch( boxPairs, satCfg, outBatch );

    // Pass persistent 53-bit featureKey directly into ParallelSolver::WarmContactCache
    for ( uint32_t pairIdx = 0u; pairIdx < uint32_t( outBatch.headers.size() ); ++pairIdx ) {
        if ( !outBatch.headers[pairIdx].colliding ) continue;
        for ( const SatContactPoint& cp : outBatch.pointsFor( pairIdx ) ) {
            // Pair key + exact topological featureKey survives sliding & rolling frame-to-frame
            const uint64_t topologicalWarmKey = cp.featureKey;
            (void)topologicalWarmKey;
        }
    }
}
```

### 8.3 Recipe 3: 5-Pass 40-Core Metal `GpuCollisionPipeline` Host Encoder (Objective-C++)

```objc++
#import <Metal/Metal.h>
#include "Engine/Config/ConfigRegistry.hpp"
#include "Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp"

using namespace engine::physics::collision::frontier;

void encodeGpuDebrisCollisionStep(
    id<MTLCommandBuffer> cmdBuf,
    id<MTLComputePipelineState> psoClear,
    id<MTLComputePipelineState> psoHashCount,
    id<MTLComputePipelineState> psoPrefixSum512,
    id<MTLComputePipelineState> psoPrefixAddBlocks,
    id<MTLComputePipelineState> psoScatter,
    id<MTLComputePipelineState> psoNarrow,
    id<MTLBuffer> bufProxies,
    id<MTLBuffer> bufSortedProxies,
    id<MTLBuffer> bufSortedBodyIds,
    id<MTLBuffer> bufBodyHash,
    id<MTLBuffer> bufBodyLocalRank,
    id<MTLBuffer> bufCellCounts,
    id<MTLBuffer> bufCellOffsets,
    id<MTLBuffer> bufBlockSumsL1,
    id<MTLBuffer> bufBlockSumsL2,
    id<MTLBuffer> bufDummySum,
    id<MTLBuffer> bufOversizedIds,
    id<MTLBuffer> bufContacts,
    id<MTLBuffer> bufCounters,
    const GpuCollisionPipelineConfig& cfg,
    uint32_t activeBodyCount )
{
    const GpuCollisionParams params = makeGpuCollisionParams( cfg, activeBodyCount );
    const uint32_t tgSize = cfg.threadgroupSize; // Default 256
    const MTLSize tgGeneral = MTLSizeMake( tgSize, 1, 1 );
    // CRITICAL: gpuPrefixSum512 hardcodes 8 Apple Silicon 32-wide SIMD groups = 256 threads!
    const MTLSize tgScan    = MTLSizeMake( kGpuScanBlockElements / 2u, 1, 1 ); // ALWAYS 256!

    auto gridCeil = []( uint32_t n, uint32_t tg ) -> MTLSize {
        return MTLSizeMake( ( ( n + tg - 1u ) / tg ) * tg, 1, 1 );
    };

    id<MTLComputeCommandEncoder> enc = [cmdBuf computeCommandEncoder];

    // Pass 0: Clear cellCounts + GpuCollisionCounters
    [enc setComputePipelineState:psoClear];
    [enc setBuffer:bufCellCounts offset:0 atIndex:0];
    [enc setBuffer:bufCounters   offset:0 atIndex:1];
    [enc setBytes:&params length:sizeof( params ) atIndex:2];
    [enc dispatchThreads:gridCeil( params.hashTableSize, tgSize ) threadsPerThreadgroup:tgGeneral];

    // Pass 1: Morton Z-order spatial hash + atomic bucket count + oversized routing
    [enc setComputePipelineState:psoHashCount];
    [enc setBuffer:bufProxies       offset:0 atIndex:0];
    [enc setBuffer:bufCellCounts    offset:0 atIndex:1];
    [enc setBuffer:bufBodyHash      offset:0 atIndex:2];
    [enc setBuffer:bufBodyLocalRank offset:0 atIndex:3];
    [enc setBuffer:bufOversizedIds  offset:0 atIndex:4];
    [enc setBuffer:bufCounters      offset:0 atIndex:5];
    [enc setBytes:&params length:sizeof( params ) atIndex:6];
    [enc dispatchThreads:gridCeil( activeBodyCount, tgSize ) threadsPerThreadgroup:tgGeneral];

    // Pass 2a/2b: Hierarchical 512-Element Hardware SIMD Prefix Sum (L0 -> L1 -> L2)
    // Uses GpuCollisionParams::scanElementCount at each scan hierarchy level!
    const uint32_t blocksL1 = ( params.hashTableSize + kGpuScanBlockElements - 1u ) / kGpuScanBlockElements;
    const uint32_t blocksL2 = ( blocksL1 + kGpuScanBlockElements - 1u ) / kGpuScanBlockElements;

    GpuCollisionParams pL0 = params;
    pL0.scanElementCount = params.hashTableSize;
    [enc setComputePipelineState:psoPrefixSum512];
    [enc setBuffer:bufCellCounts  offset:0 atIndex:0];
    [enc setBuffer:bufCellOffsets offset:0 atIndex:1];
    [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:2];
    [enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:3];
    [enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 ) threadsPerThreadgroup:tgScan];

    if ( blocksL1 > 1u ) {
        GpuCollisionParams pL1 = params;
        pL1.scanElementCount = blocksL1;
        [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
        [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
        [enc setBuffer:( blocksL2 > 1u ? bufBlockSumsL2 : bufDummySum ) offset:0 atIndex:2];
        [enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:3];
        [enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 ) threadsPerThreadgroup:tgScan];

        if ( blocksL2 > 1u ) {
            GpuCollisionParams pL2 = params;
            pL2.scanElementCount = blocksL2;
            [enc setBuffer:bufBlockSumsL2 offset:0 atIndex:0];
            [enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
            [enc setBuffer:bufDummySum    offset:0 atIndex:2];
            [enc setBytes:&pL2 length:sizeof( pL2 ) atIndex:3];
            [enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:tgScan];

            [enc setComputePipelineState:psoPrefixAddBlocks];
            [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
            [enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
            [enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:2];
            [enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 ) threadsPerThreadgroup:tgScan];
        }

        [enc setComputePipelineState:psoPrefixAddBlocks];
        [enc setBuffer:bufCellOffsets offset:0 atIndex:0];
        [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
        [enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:2];
        [enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 ) threadsPerThreadgroup:tgScan];
    }

    // Pass 3: Zero-Atomic Morton-Coherent Scatter
    [enc setComputePipelineState:psoScatter];
    [enc setBuffer:bufProxies       offset:0 atIndex:0];
    [enc setBuffer:bufBodyHash      offset:0 atIndex:1];
    [enc setBuffer:bufBodyLocalRank offset:0 atIndex:2];
    [enc setBuffer:bufCellOffsets   offset:0 atIndex:3];
    [enc setBuffer:bufSortedProxies offset:0 atIndex:4];
    [enc setBuffer:bufSortedBodyIds offset:0 atIndex:5];
    [enc setBytes:&params length:sizeof( params ) atIndex:6];
    [enc dispatchThreads:gridCeil( activeBodyCount, tgSize ) threadsPerThreadgroup:tgGeneral];

    // Pass 4: 14-Forward-Cell + Oversized Analytical Narrowphase
    [enc setComputePipelineState:psoNarrow];
    [enc setBuffer:bufProxies       offset:0 atIndex:0];
    [enc setBuffer:bufSortedProxies offset:0 atIndex:1];
    [enc setBuffer:bufSortedBodyIds offset:0 atIndex:2];
    [enc setBuffer:bufCellCounts    offset:0 atIndex:3];
    [enc setBuffer:bufCellOffsets   offset:0 atIndex:4];
    [enc setBuffer:bufOversizedIds  offset:0 atIndex:5];
    [enc setBuffer:bufContacts      offset:0 atIndex:6];
    [enc setBuffer:bufCounters      offset:0 atIndex:7];
    [enc setBytes:&params length:sizeof( params ) atIndex:8];
    [enc dispatchThreads:gridCeil( activeBodyCount + params.maxOversizedBodies, tgSize )
   threadsPerThreadgroup:tgGeneral];

    [enc endEncoding];
}
```

### 8.4 Recipe 4: Character Locomotion (`moveCharacterCapsule`) + Spinning Weapon `sweepScrewCcd` + Zero-Gap V-HACD Prop Import

```cpp
#include "Engine/Config/ConfigRegistry.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"

using namespace engine::core;
using namespace engine::physics::collision;
using namespace engine::physics::collision::frontier;

void integrateCharacterSwordAndArchway(
    engine::config::ConfigRegistry& registry,
    std::span<const V3> archwayVerts,
    std::span<const MeshTriangle> archwayTris )
{
    const auto qCfg   = ScrewCcdAndSceneQueriesConfig::loadDefaultConfig( registry );
    const auto satCfg = SatManifoldClipperConfig::loadDefaultConfig( registry );

    // 1. Decompose concave U-archway into exact hulls + zero-gap shrunkCoreHulls!
    VhacdResult vhacd = VhacdDecomposer::decompose( archwayVerts, archwayTris, qCfg, satCfg );

    SceneQueryWorld world( qCfg );
    uint64_t nextId = 1u;
    for ( FrontierConvexHull& shrunk : vhacd.shrunkCoreHulls ) {
        // shrunkCoreHulls already shifted inward by appliedInnerMarginsCm so expanded surface == exact mesh!
        world.addConvexHull( nextId++, V3{ 0.f, 0.f, 0.f }, engine::physics::rigid::identity,
                             std::move( shrunk ), /*layerMask=*/1u );
    }
    world.rebuildSpatialIndex();

    // 2. Character locomotion with automatic stair step-up/down & doorframe guard (0 heap allocs!)
    // Note: CharacterCapsule defaults to Z-up (upAxis = {0, 0, 1}); pass explicit upAxis if Y-up.
    CharacterMoveWorkspace moveWs( qCfg );
    CharacterCapsule nellCap{
        /*centerCm=*/{ 0.f, 0.f, 83.f }, /*radiusCm=*/28.f, /*halfHeightCm=*/55.f,
        /*upAxis=*/{ 0.f, 0.f, 1.f }
    };
    const CharacterMoveResult moveRes = world.moveCharacterCapsule(
        nellCap, V3{ 45.f, 0.f, 0.f }, /*wasGrounded=*/true, moveWs, /*layerMask=*/~0u );

    if ( moveRes.squeezedInDoorframe ) {
        // Trigger shoulder-turn / narrow-squeeze animation state instead of pushing through walls
    }

    // 3. Exact rotational Screw-Motion CCD for a 1.2 m blade spinning at 40 rad/s (0 linear vel!)
    ConvexShape blade = ConvexShape::makeBox( V3{ 60.f, 2.f, 1.f } );
    ConvexShape parryTarget = ConvexShape::makeSphere( 10.f );
    ScrewMotion bladeMotion{
        Transform{ V3{ 0.f, 0.f, 100.f }, engine::physics::rigid::identity },
        V3{ 0.f, 0.f, 0.f },      // Zero linear travel!
        V3{ 0.f, 0.f, 40.f }      // 40 rad/s around +Z
    };
    ScrewMotion targetMotion{
        Transform{ V3{ 45.f, 20.f, 100.f }, engine::physics::rigid::identity },
        V3{ 0.f, 0.f, 0.f },
        V3{ 0.f, 0.f, 0.f }
    };
    const ScrewCcdResult hit = sweepScrewCcd(
        blade, bladeMotion, parryTarget, targetMotion, /*dtS=*/1.0f / 60.0f, qCfg );
    if ( hit.hit ) {
        // Exact sub-frame parry TOI in [0, 1] with zero rotational tunneling!
    }
}
```

---

## 9. Apple M5 Max Roofline Budgets, Verification Mapping & Troubleshooting Matrix

### 9.1 Memory & Throughput Comparison Visualizations (`xychart-beta`)

```mermaid
xychart-beta
    title "65,536-Debris Total Collision VRAM Footprint (MiB, Lower Is Better)"
    x-axis ["UE 5.9 Chaos Baseline", "OrraMetal 40C Metal GPU"]
    y-axis "VRAM (MiB)" 0 --> 260
    bar [240.0, 9.75]
```

```mermaid
xychart-beta
    title "Per-Body Memory Overhead Breakdown (Bytes per Body, Lower Is Better)"
    x-axis ["UE 5.9 Chaos", "OrraMetal Total GPU", "GPU Proxy+Sorted", "GPU Contacts", "GPU Hash+Sort"]
    y-axis "Bytes / Body" 0 --> 4000
    bar [3840, 156, 64, 64, 28]
```

### 9.2 Apple M5 Max Roofline Budgets & Automated Verification Map

| Workload / Proof Case | Roofline Budget / Contract | Verified Suite & Test Entry |
| :--- | :--- | :--- |
| **QBVH4 Broadphase (`2,048` static + `256` dynamic)** | Zero static rebuilds (`staticBuildCount() == 1`), `0` misses & `0` extras vs brute-force oracle for 200 boxes & axis-parallel rays | `tests/JoltPhysicsUpgradeTest.cpp`: `testRebuiltParentLinks()`, `testQBVH4Broadphase()` |
| **Arbitrary-Axis `DynamicCapsule` Inertia + `CompoundShape` + GJK/EPA** | Exact rotated 45° inertia eigenvalues (`< 1e-4`), parallel-axis theorem exactness, GJK/EPA + `gjkCast` | `tests/JoltPhysicsUpgradeTest.cpp`: `testGjkEpaAndCcd()` |
| **Config Registry + Zero-Arbitrary-Limits Overrides** | All 3 Frontier JSON configs parse cleanly; upward overrides (`128`-vert geodesic hull, `8`-pt octagon manifold, `131K` GPU bodies) succeed; unknown JSON key fails loudly with `UnknownKey` | `tests/FrontierCollisionTest.mm`: `runSuite0Configs()` |
| **Analytical SAT (`16,384` Box-Box pairs, 0 allocs)** | `5×–12×+` faster than GJK+EPA (`1T`), `75–92%` Gauss-Map edge skip, exact `4,800 cm²` 4-corner manifold, frame-to-frame identical `featureKey` bitmasks | `tests/FrontierCollisionTest.mm`: `runSuite1SatManifold()` |
| **40-Core Metal GPU `65,536`-Debris Pipeline** | **`< 0.25 ms` GPU step time**, `~9.75 MiB` (`156.1 B/body`, `>= 15×` / `24.6×` less VRAM than UE 5.9 Chaos), **100% parity** vs `computeCpuReferenceContacts()` including oversized bodies | `tests/FrontierCollisionTest.mm`: `runSuite2GpuDebris()` |
| **Rotational Screw-Motion CCD (`1.2 m` blade @ `40 rad/s`, `0` linear vel)** | `sweepLinearOnlyCcd` misses (`100%` tunneling); `sweepScrewCcd` catches exact TOI with zero tunneling | `tests/FrontierCollisionTest.mm`: `runSuite3ScrewCcd()` |
| **Collide-and-Slide, Stairs, `4,096` 18C Rays, `16.5K`-Tri Refit & V-HACD** | `1T == 18T` exact bit parity (0 allocs); `16.5K`-tri `DynamicMeshBvh::refit()` **`< 150 µs` p50 / `< 200 µs` p99** (0 allocs); U-archway pass-through verified; `shrinkConvexHullByMargin` max surface err `< 1e-4 cm` | `tests/FrontierCollisionTest.mm`: `runSuite4SceneQueriesBvhVhacd()` |

### 9.3 Production Troubleshooting Matrix

| Symptom | Root Cause | Diagnostic Check | Verified Resolution |
| :--- | :--- | :--- | :--- |
| **GPU debris contacts disappear or explode when `threadgroup_size` is changed from `256`** | `gpuPrefixSum512` in `GpuCollisionPipeline.metal` hardcodes 8 Apple Silicon 32-wide SIMD groups (`256` threads = `512` elems/TG) | Check `gpu_collision_pipeline_config.json` `threadgroup_size` & Metal scan dispatch `MTLSize` | Keep `gpuPrefixSum512` & `gpuPrefixSumAddBlocks` dispatched with `MTLSizeMake(256, 1, 1)` regardless of `cfg.threadgroupSize` |
| **Silent missing GPU debris contacts under dense pileups** | `max_contacts` (`131072`) or `max_oversized_bodies` (`1024`) exceeded | Read back `GpuCollisionCounters::contactOverflowCount` & `oversizedOverflowCount` | Resize Metal buffers & override `max_contacts` / `max_oversized_bodies` via `ConfigRegistry`; increase `cell_size_cm` if too many large bodies spill into oversized lane |
| **A collision profile appears to have no effect** | The requested profile may differ from the tree used by the query. | Inspect `getConfig()` on the actual tree and record the returned grant. For GJK and EPA see §4.5. | Bind the process profile before first use or pass a per-tree `Qbvh4Config`. Check the body overload before changing the leaf margin. |
| **Fast-spinning sword, wheel, or trap tunnels straight through thin shields/characters** | Using linear-only CCD (`sweepLinearOnlyCcd`) or quaternion-SLERP `gjkCast` for `> π rad/step` spin | Compare `\|angularVelRadS\| * dtS * rMaxCm` vs target thickness | Switch to `sweepScrewCcd()` with `ccd_enable_bilateral_angular_bound = true` |
| **Stacked crates jitter or slowly slide apart despite warm-starting** | Using geometric position-matching warm-start keys or GJK+EPA single-point manifolds instead of persistent clipped manifolds | Inspect `ContactPoint::featureKey` stability across frames in Suite 1 | Use `SatManifoldClipper::collideConvexPair()` / `SatBatchEvaluator` and key solver warm-start cache on `(bodyPair, cp.featureKey)` |
| **Resting capsule/rod wobbles or tips over on flat floor** | Single-point contact returned at an arbitrary point along a parallel cylinder/box flank | Check if using single-point GJK without parallel manifold emission | Use `SatManifoldClipper::collideCapsuleBox()` / `collideCapsuleCapsule()` or `RigidGeometry` + `SpineContact.inl` (emits 2-point flank manifold) |
| **Character snags on 20 cm stairs, climbs 60° walls, or pops out of narrow doorframes** | Custom naive single-ray capsule sweep without multi-plane crease/pinch handling | Check `CharacterMoveResult::steppedUp`, `squeezedInDoorframe`, and `max_walkable_slope_deg` | Use `SceneQueryWorld::moveCharacterCapsule()` with `character_skin_width_cm = 0.25`, `max_walkable_slope_deg = 48.0`, `max_step_up_height_cm = 22.0` |
| **Props float `5 mm` above tables after V-HACD convex decomposition** | Collision margin (`0.25 cm`) added outward on top of raw V-HACD hulls | Measure `support(hull, -Y) + margin` vs visual mesh bottom | Post-process every V-HACD part with `shrinkConvexHullByMargin(part, qCfg.vhacdInnerMarginCm, qCfg.vhacdMinShrunkExtentCm, satCfg)` |
| **V-HACD hulls exceed `vhacd_max_vertices_per_hull` (`64`) on curved geometry** | `VhacdDecomposer::buildClusterHull()` currently ignores `cfg.vhacdMaxVerticesPerHull` (§7.6 audit) | Inspect `part.vertices.size()` after `decompose()` | Use `FrontierConvexHull` (unlimited vertices, O(1) hill-climb) instead of 64-vert legacy `GjkEpa::ConvexHullData`, or decimate point clouds before passing to legacy GJK |
| **Deforming cloth/character raycasts lag or allocate every frame** | Rebuilding a full BVH from scratch instead of refitting | Profile `DynamicMeshBvh::build()` vs `refit()` | Call `DynamicMeshBvh::build()` once on bind-pose topology, then call `DynamicMeshBvh::refit(deformedVerts, cfg)` per frame (`< 150 µs` for 16.5K tris, 0 allocs) |


---

## 10. Deep Micro-Architecture, Mathematical Proofs & Cache-Line Layouts

This section documents the exact hardware-level data structures, SIMD kernels, numerical error bounds, and geometric invariants that engineers need when profiling, extending, or auditing OrraMetal's collision pipelines on Apple Silicon.

### 10.1 Gauss-Map $S^2$ Edge-Pair Pruning: Geometric Derivation & ASCII Visualization

Consider two convex polyhedra $A$ and $B$. The Minkowski difference $M = A \ominus B = \{ a - b \mid a \in A, b \in B \}$ is itself a convex polyhedron whose outward face normals correspond to:
1. Outward face normals of $A$ (faces of $A$ against vertices of $B$),
2. Negated outward face normals of $B$ (vertices of $A$ against faces of $B$), and
3. Cross products $\pm(e_A \times e_B)$ of edges $e_A \in A$ and $e_B \in B$ that meet at a **Minkowski face** (a parallelogram on $\partial M$).

Every face of $A$ maps to a point (unit normal) on the unit Gauss sphere $S^2$; every edge $e_A$ separating faces $F_1, F_2$ maps to the great-circle arc connecting their normals $a = n_{F_1}$ and $b = n_{F_2}$. Similarly, an edge $e_B$ on $-B$ maps to the great-circle arc connecting $c = -n_{G_1}$ and $d = -n_{G_2}$ (equivalently negated so $M$ tests $-B$'s outward normals directly):

```text
                    Gauss Sphere S^2 (Unit Normal Map)
                         .- - - - - - - -.
                      .'         a         '.
                    .'          /             '.
                   /           /  arc(e_A)      \
                  |    c------*-----------d      |   <-- Intersection '*' on S^2
                  |          /   arc(e_B)        |       ONLY possible when:
                   \        /                   /        1) c and d lie on opposite
                    '.     b                  .'            sides of plane(0, a, b)
                      '.                    .'           2) a and b lie on opposite
                         '- - - - - - - - -'                sides of plane(0, c, d)
                                                         3) Both arcs lie in the SAME
  If arcs do NOT cross -> edge pair CANNOT support          hemisphere (cba * bdc > 0)
  the Minkowski difference A (-) B -> SKIPPED immediately!
```

Algebraically, using $b \times a = e_A$ (aligned with edge direction along $F_1 \cap F_2$) and $d \times c = e_B$:
- $\text{cba} = c \cdot (b \times a)$ and $\text{dba} = d \cdot (b \times a)$ have opposite signs ($\text{cba} \cdot \text{dba} < -\text{tol}$) iff $c$ and $d$ strictly straddle the great circle of $\text{arc}(a, b)$.
- $\text{adc} = a \cdot (d \times c)$ and $\text{bdc} = b \cdot (d \times c)$ have opposite signs ($\text{adc} \cdot \text{bdc} < -\text{tol}$) iff $a$ and $b$ strictly straddle the great circle of $\text{arc}(c, d)$.
- $\text{cba} \cdot \text{bdc} > \text{tol}$ certifies both arcs lie in the **same hemisphere** (rather than antipodal hemispheres on opposite sides of $S^2$).

**Complexity Impact:** Although worst-case edge pairs grow as $O(E_A E_B)$, the number of actually crossing dual arcs on $S^2$ grows only linearly $O(E_A + E_B)$ for typical rounded/geodesic hulls. Skipping non-Minkowski pairs before computing `normalize(cross(eA, eB))` and support projections eliminates `75–92%` of edge-axis work in Suite 1 with zero loss of exactness.

### 10.2 `DynamicMeshBvh::Node` 48-Byte Layout & `SelfCollisionSpatialHash` 3-Pass Pipeline

`DynamicMeshBvh::Node` keeps `minCm` and `maxCm` naturally 16-byte SIMD-aligned (`simd_float3` is 16 bytes on ARM64) for single-cycle `simd_min` / `simd_max` refit sweeps:

```text
================================================================================
  DynamicMeshBvh::Node (48 Bytes, alignas(16)) — SIMD-Aligned Flat Preorder Node
================================================================================
Offset   Size   Field          Type        Encoding
--------------------------------------------------------------------------------
0x00     16 B   minCm          V3          World-space AABB min (cm; simd_float3 = 16 B)
0x10     16 B   maxCm          V3          World-space AABB max (cm; simd_float3 = 16 B)
0x20      4 B   leftChild      uint32_t    Internal: left child node index (> parentIdx)
                                           Leaf: first index in triOrder_
0x24      4 B   rightOrCount   uint32_t    Internal: right child node index (> parentIdx)
                                           Leaf: triangle count (<= bvh_leaf_max_triangles)
0x28      1 B   isLeaf         uint8_t     1 = Leaf, 0 = Internal node
0x29      3 B   pad[3]         uint8_t[3]  Explicit alignment pad
0x2C      4 B   (tail pad)     padding     Struct alignment to 16 B boundary
--------------------------------------------------------------------------------
TOTAL = 48 Bytes (Single reverse linear loop refits 16,500+ triangles in < 150 us!)
================================================================================
```

Because `DynamicMeshBvh::build()` emits nodes in strict depth-first preorder (`leftChild > idx` and `rightOrCount > idx`), `refit(deformedVertices)` needs **no parent pointers, no recursion stack, and no heap allocations** — a flat reverse scan from `nodes_.size() - 1` down to `0` guarantees both children are always refitted before their parent unions `L` and `R`.

For sub-millimeter cloth, hair, and skin self-collision (`self_collision_thickness_cm = 0.08 cm`), `SelfCollisionSpatialHash::detect()` executes a deterministic 3-pass open-hash counting-sort query:

```mermaid
flowchart LR
    S1["Pass 1: Count Triangle Cell Footprints ; Inflate each tri AABB by thickness * 0.5 ; Compute integer cell range [x0..x1, y0..y1, z0..z1] ; Hash (cx,cy,cz) with 73856093/19349663/83492791 ; Increment cellCounts_[h]"] --> S2["Pass 2: Exclusive Prefix Sum + Scatter ; Compute cellOffsets_[0..B-1] & cellCursor_ ; Write flat entryTriIds_[cellCursor_[h]++] ; Zero dynamic hash nodes or linked lists!"]
    S2 --> S3["Pass 3: Intra-Bucket Exact Pair Test ; Bump stamp_++ for O(1) visitedStamp_ dedup ; Skip j <= i and shareVertex(tA, tB) ; AABB overlap check -> exact triangleTriangleDistSq() ; (6 Ericson vertex-tri + 9 edge-edge projections)"]
    S3 --> Out["vector of SelfCollisionPair ; (triA < triB, distanceCm, pointACm, pointBCm)"]
```

### 10.3 ARM64 NEON 4-Wide Ray-Slab Traversal & FMA Slack Analysis (`QBVH4` / `StaticQBVH4`)

In `StaticQBVH4::testRayNodeNEON()` and `QBVH4::testNode4RayNEON()`, all 4 child bounding boxes are intersected simultaneously against a ray (or Minkowski-inflated sphere sweep of radius `r`):
1. **Axis-Parallel Ray Protection:** Before entering traversal, `RaySetup::make()` computes for each axis $a \in \{x, y, z\}$:
   - If $|d_a| < 10^{-12}$: marks `isParallel[a] = true`, sets `invDir[a] = 0.f`, and replaces slab intersection with the exact containment predicate `(origin[a] >= min[a] - r) && (origin[a] <= max[a] + r)`.
   - Otherwise: computes `invDir[a] = 1.f / d_a` and pre-broadens `origin` / `invDir` into NEON `float32x4_t` registers (`vOrigX/Y/Z`, `vInvX/Y/Z`, `vPad`).
2. **Vectorized Slab Arithmetic:** For each axis, executes two fused multiply-subtracts against the inflated bounds `(nMin - vPad)` and `(nMax + vPad)`, computing `t0 = vminq_f32(tLo, tHi)` and `t1 = vmaxq_f32(tLo, tHi)`.
3. **FMA Precision Guard (`1e-5f`):** Because ARM64 `vfmsq_f32` rounds once while scalar fallback code may round twice, a grazing ray hitting an exact box corner can produce `tMin` slightly above `tMax` by a few ULPs. Adding `kFmaSlack = 1e-5f` to `tExit` (`vcleq_f32(tEnter, vaddq_f32(tExit, vSlack))`) guarantees **zero false misses** relative to brute-force scalar oracles (verified exhaustively in `testQBVH4Broadphase()` including axis-parallel rays).
4. **Branchless 4-Bit Hitmask:** Combines `(tEnter <= tExit + slack) & (tExit >= 0) & (tEnter <= ioMaxT + slack) & ((layerMask & queryMask) != 0)` into a single 4-bit integer mask using `vaddvq_u32(vandq_u32(hit, {1, 2, 4, 8}))`, then iterates set lanes with `std::countr_zero(hitMask)`.

### 10.4 GPU Quantization Precision Bounds (`GpuCollisionPipeline.h` / `.metal`)

Compressing every dynamic debris collider into **32 bytes** (`GpuColliderProxy`) is the primary driver behind OrraMetal's `24.6×` VRAM savings over UE 5.9 Chaos. Engineers authoring large debris props should respect these exact quantization envelopes:

| Quantized Field | Representation | Exact Numeric Envelope & Worst-Case Error |
| :--- | :--- | :--- |
| **World Position `posAndRadiusCm.xyz`** | IEEE-754 `float32` | Exact FP32 world coordinates in `cm` (sub-millimeter precision out to $\pm 10\text{ km}$ from origin) |
| **Bounding Radius `posAndRadiusCm.w`** | IEEE-754 `float32` | Exact FP32 bounding sphere radius (`cm`); compared directly against `maxNormalCellRadiusCm = 0.5f * cellSizeCm` |
| **Rotation Quaternion `rotQuatSnorm`** | `short4` (`snorm16`: `round(q * 32767)`) | Per-component error $\le \frac{0.5}{32767} \approx 1.526 \times 10^{-5}$. After GPU `normalize()` inside `decodeQuatSnorm()`, angular orientation error is **$\le 3.05 \times 10^{-5}\text{ rad}$ ($\approx 0.00175^\circ$)** — sub-0.02 mm displacement at 1 metre lever arm! |
| **Half-Extents `extentsAndMeta.xyz`** | IEEE-754 `fp16` (`half` / `uint16_t`) | Max representable finite extent is **`65,504.0 cm` (`655.04 m`)**. Relative precision is $2^{-11} \approx 0.049\%$ (e.g., $\pm 0.005\text{ cm}$ on a `10 cm` debris brick, $\pm 0.05\text{ cm}$ on a `100 cm` beam). Subnormal extents `< 0.00006 cm` underflow to zero — keep debris extents `>= 0.1 cm`. |
| **Contact Normal `normalMeta.xyz`** | `short4` (`snorm16`) | Angular normal error $\le 0.002^\circ$ after renormalization on readback via `unpackGpuContact()`. |
| **Layer Mask `extentsAndMeta.w[2..7]`** | 6-bit mask (`0..63`) | Supports 6 independent GPU collision layers when `enable_layer_filtering = true`. If more than 6 collision channels are required, filter on CPU or route to `QBVH4` (`32-bit` layer mask). |

---

## 11. Complete Verbatim Public API & Cross-Domain Integration Reference

### 11.1 Complete Public Type & Function Index (All 7 Collision Modules)

| Module | Public Types & Key Entry Points (Exact Disk Identifiers) | Threading / Alloc Contract |
| :--- | :--- | :--- |
| **`RigidGeometry.hpp` + `SpineContact.inl`** | `skinCm`, `toleranceCm`, `validate()`, `check<T>()`, `rotate()`, `motionBetween()`, `Frame`, `Bounds`, `Path`, `OrbitPath`, `Gap`, `Patch`, `Impact`, `Contact`, `Sweep`, `EdgeContact`, `FaceContact`, `spineContact()`, `distance()`, `arrival()`, `reentry()`, `pointTravel()`, `edgeContact()`, `clip()`, `manifold()` | Pure functional / thread-safe, zero heap allocations |
| **`QBVH4.hpp`** | `Qbvh4Config`, `BroadphaseBody`, `BroadphaseRayHit`, `IdSlotMap`, `Node4` (128 B), `QuadTree4` (`build`, `insert`, `remove`, `updateBounds`, `writeBoundsBatch`, `refit`, `prepareRebuild`, `commitRebuild`, `rebuild`, `openReadSession`, `queryBox`, `queryBoxAny`, `queryRayOrSphere`, `forEachActive`), `QBVH4` (`buildStatic`, `buildDynamic`, `insertDynamic`, `removeDynamic`, `updateDynamicBounds`, `refitDynamic`, `rebuildDynamic`, `findBody -> LookupResult`, `openReadSession -> ReadSession`, `queryBox`, `queryBoxAny`, `queryBoxBatchParallel`, `queryRay`, `querySphereSweep`) | Lock-free concurrent readers during `updateDynamicBounds` & background rebuild; zero query-time allocs |
| **`StaticQBVH4.hpp`** | `StaticNode4` (128 B), `StaticQBVH4` (`build`, `empty`, `bodyCount`, `nodeCount`, `RaySetup`, `queryBox`, `queryBoxAny`, `queryRayOrSphere`, `queryRay`, `queryRayAny`) | Immutable after `build()`; **zero atomics**, lock-free across all 18 CPU cores |
| **`GjkEpa.hpp`** | `GjkEpaConfig`, `Transform`, `MassProperties`, `ConvexKind` (`Sphere`, `Box`, `DynamicCapsule`, `ConvexHull`), `ConvexHullData` (`addVertex`, `finalize`, `supportLocal`), `ConvexShape` (`makeSphere`, `makeBox`, `makeCapsule`, `makeHull`, `computeMassProperties`, `computeAABB`, `boundingRadiusCm`, `supportWorld`), `CompoundShape` (`addChild`, `computeMassProperties`, `computeAABB`), `SupportPoint`, `GjkSimplex`, `GjkResult`, `EpaResult`, `CcdResult`, `NarrowphaseContact`, `gjkDistance()`, `epaPenetration()`, `gjkEpaCollide()`, `gjkCast()` | Pure value/stack structs; zero heap allocations |
| **`SatManifoldClipper.hpp`** | `SatManifoldClipperConfig::loadDefaultConfig`, `ContactFeatureType` (`VertexFace..CapsuleFeature`), `ContactFeatureId::pack()`, `SatContactPoint`, `SatStats`, `SatManifold`, `SatManifoldHeader`, `SatManifoldBatch`, `SatWorkspace`, `FrontierConvexHull` (`buildFromPoints`, `supportIndex`, `supportLocal`), `isMinkowskiFace()`, `reduceManifoldPoints()`, `collideSphereSphere()`, `collideSphereBox()`, `collideSphereConvexHull()`, `collideCapsuleCapsule()`, `collideCapsuleBox()`, `collideBoxBox()`, `collideConvexHullConvexHull()`, `collideConvexPair()`, `BoxPairInput`, `SatBatchEvaluator` (`prepare`, `evaluateBoxBoxBatch`) | Zero steady-state allocations via `SatWorkspace` & `SatManifoldBatch`; 18C parallel dynamic batch |
| **`GpuCollisionPipeline.{h,hpp,metal}`** | ABI: `GpuColliderKind`, `GpuColliderProxy` (32 B), `GpuContactPair` (32 B), `GpuCollisionParams` (64 B), **`GpuCollisionCounters` (`32 B`)**, `kGpuOversizedSentinel`, `kGpuScanBlockElements`.<br>Host: `GpuCollisionPipelineConfig::loadDefaultConfig`, `makeGpuSphereProxy()`, `makeGpuBoxProxy()`, `makeGpuCapsuleProxy()`, `makeGpuCollisionParams()`, `gpuPrefixScanThreadgroupSize()`, `gpuPrefixScanBlockElements()`, `computeGpuCollisionMemoryFootprint()`, `computeCpuReferenceContacts()`.<br>Metal Kernels: `gpuCollisionClear`, `gpuCollisionCopyAndResetCounters`, `gpuCollisionHashCount`, `gpuPrefixSum512ToRanges`, `gpuPrefixSum512`, `gpuPrefixSumAddBlocks`, `gpuPrefixSumAddRanges`, `gpuCollisionScatter`, **`gpuBroadphasePairs`**, `gpuPrepareNarrowphaseDispatch`, **`gpuNarrowphasePairs`**. | 40-core Metal GPU async compute; generalized SIMD scan supports any power-of-two `TG ∈ [32, 1024]` (`2 * TG` elements/TG) |
| **`ScrewCcdAndSceneQueries.hpp`** | `ScrewCcdAndSceneQueriesConfig::loadDefaultConfig`, `ScrewMotion::poseAt()`, `ScrewCcdResult`, `DistanceWitness`, `sweepScrewCcd()`, `sweepLinearOnlyCcd()`, `MeshTriangle`, `MeshRayHit`, `DynamicMeshBvh` (`Node`, `build`, `refit`, `raycastClosest`), `SelfCollisionPair`, `SelfCollisionSpatialHash` (`configure`, `detect`), `SceneColliderKind`, `SceneCollider`, `RayQuery`, `SceneQueryHit`, `CharacterCapsule`, `CharacterMoveResult`, `CharacterMoveWorkspace`, `SceneQueryWorld` (`addBox`, `addSphere`, `addCapsule`, `addConvexHull`, `rebuildSpatialIndex`, `raycastClosest`, `raycastMultiHit`, `sphereCastClosest`, `raycastMultiHitBatch`, `sphereCastBatch`, `minDistanceToScene`, `moveCharacterCapsule`), `shrinkConvexHullByMargin()`, `VhacdResult`, `VhacdDecomposer::decompose()` | `1T == 18T` bit-deterministic batches; zero allocs on `refit()`, `moveCharacterCapsule()`, and batched queries |

### 11.2 Cross-Domain Physics Integration Map

Collision subsystems never solve impulses directly — they produce canonical geometric manifolds, TOI roots, and spatial hit records consumed by OrraMetal's three downstream physics domains:

```mermaid
flowchart LR
    subgraph Collision ["Collision Domain (Engine/Physics/Collision)"]
        QBVH["QBVH4 / StaticQBVH4"]
        SAT["SatManifoldClipper ; (53-bit ContactFeatureId)"]
        GPU["40C Metal GpuCollisionPipeline ; (32 B GpuContactPair)"]
        SCREW["ScrewCcdAndSceneQueries ; (moveCharacterCapsule / RayBatch)"]
        DBVH["DynamicMeshBvh + ; SelfCollisionSpatialHash"]
    end

    subgraph Rigid ["Rigid Domain (Engine/Physics/Rigid)"]
        PSOLV["ParallelSolver ; (ManifoldBatch4 + WarmContactCache)"]
        TGS["TgsSoftCcdSolver ; (Speculative + TOI CCD)"]
    end

    subgraph Ragdoll ["Ragdoll Domain (Engine/Physics/Ragdoll)"]
        ANAT["AnatomicalRagdollConstraints ; (Self-Collision + Limbs)"]
        GETUP["PoseMatchedGetUpAndCrowd ; (WallSlump / StairDrape Probes)"]
    end

    subgraph IK ["IK Domain (Engine/Physics/IK)"]
        TIK["TerrainIK ; (Foot Placement & Slope Alignment)"]
    end

    QBVH -->|"Broadphase Candidate Pairs"| PSOLV
    SAT -->|"Persistent 4-Pt SatManifolds"| PSOLV
    SAT -->|"Speculative & Discrete Contacts"| TGS
    SCREW -->|"Exact Rotational TOI"| TGS
    GPU -->|"65K Debris Contact Stream"| PSOLV
    SCREW -->|"Multi-Hit Rays & Surface Normals"| GETUP
    SCREW -->|"Foot Raycasts & Ground Normals"| TIK
    QBVH -->|"Static Ground / Wall Raycasts"| TIK
    DBVH -->|"Cloth / Hair / Skin Hitboxes"| ANAT
```

### 11.3 Consolidated Header-vs-Config Audit Summary (Collision Domain)

For rapid engineering triage, all verified discrepancies between live Collision headers/shaders and mirrored JSON configs are summarized here:

1. The broadphase reads all six `Qbvh4Config` fields when constructed with a profile. See §3.7 for the binding order, worker limits and scope of the leaf margin.
2. **`GjkEpa.hpp` vs `gjk_epa_config.json`:** `GjkEpaConfig` parses all 8 keys but lacks `loadDefaultConfig(ConfigRegistry&)`, and `gjkDistance`/`epaPenetration`/`gjkCast`/`ConvexHullData`/`CompoundShape` hardcode `64`, `96`, `64`, `16`, and `1e-4f`/`1e-3f` constants instead of consuming `GjkEpaConfig` (§4.5).
3. **`GpuCollisionPipeline.metal` vs `gpu_collision_pipeline_config.json`:** JSON allows `threadgroup_size` power-of-two in `[32, 1024]`, whereas `gpuPrefixSum512` hardcodes `kGpuScanBlockElements = 512u` (`256` threads = `8` × 32-lane Apple Silicon SIMD groups). Host encoders MUST dispatch Pass 2a/2b with `TG = 256` regardless of `cfg.threadgroupSize` (§6.6).
4. **`ScrewCcdAndSceneQueries.hpp` vs `screw_ccd_and_scene_queries_config.json`:** `vhacd_max_vertices_per_hull` (`64`) is validated and stored in `ScrewCcdAndSceneQueriesConfig`, but `VhacdDecomposer::decompose()` / `buildClusterHull()` do not decimate or cap vertex counts; `squeeze_tolerance_cm` (`0.05`) is validated and stored, while `collideAndSlideCore()` uses hardcoded `dot(prevN, n) < -0.85f` and `creaseSq <= 1e-8f` checks (§7.6).
5. **`SatManifoldClipper.hpp` vs `sat_manifold_clipper_config.json`:** **Zero discrepancies** — all 16 JSON keys map 1:1 to `SatManifoldClipperConfig`, load cleanly via `loadDefaultConfig()`, and are actively consumed in the live SAT/clipping/batch paths (§5.5).


---

## 12. Detailed Structural Layouts & Geometric Lookup Tables

### 12.1 14-Forward-Cell Half-Space Voxel Map & Pass 4 Thread Partitioning (`GpuCollisionPipeline.metal`)

In Pass 4a (`gpuBroadphasePairs`, feeding indirect Pass 4c `gpuNarrowphasePairs`), every pair of bodies residing in adjacent `32 cm` grid cells must be evaluated **exactly once** without maintaining a global visited set in VRAM. Visualizing the 3×3×3 neighborhood around cell `(0, 0, 0)` across the three Z slices (`dz = -1`, `dz = 0`, `dz = +1`) clarifies why exactly **1 same-cell upper-triangular scan + 13 forward neighbors** partition all 27 cells cleanly:

```text
================================================================================
  Pass 4 Half-Space Neighborhood (3x3x3 Grid Around cellA = (0, 0, 0))
================================================================================
  Slice dz = -1 (ALL 9 SKIPPED)     Slice dz = 0 (SELF + 4 FWD)    Slice dz = +1 (ALL 9 FWD)
  [ -1,-1,-1 ] [ 0,-1,-1 ] [+1,-1,-1]  [ -1,-1, 0 ] [ 0,-1, 0 ] [+1,-1, 0]  [ -1,-1,+1 ] [ 0,-1,+1 ] [+1,-1,+1]
       .            .           .           .            .           .           [4]          [5]         [6]
  [ -1, 0,-1 ] [ 0, 0,-1 ] [+1, 0,-1]  [ -1, 0, 0 ] [ 0, 0, 0 ] [+1, 0, 0]  [ -1, 0,+1 ] [ 0, 0,+1 ] [+1, 0,+1]
       .            .           .           .          SELF(b>s)    [0]          [7]          [8]         [9]
  [ -1,+1,-1 ] [ 0,+1,-1 ] [+1,+1,-1]  [ -1,+1, 0 ] [ 0,+1, 0 ] [+1,+1, 0]  [ -1,+1,+1 ] [ 0,+1,+1 ] [+1,+1,+1]
       .            .           .          [1]          [2]         [3]         [10]         [11]        [12]

  Legend:
    SELF(b>s)  : Same cell (0,0,0), scans sorted slots b in [s + 1 .. cellOffsets[h0] + cellCounts[h0])
    [0] .. [12]: kForwardNeighborOffsets[13], scans all sorted slots b in [cellOffsets[h] .. +cellCounts[h])
    .          : Strictly backward half-space (guaranteed visited when that neighbor cell runs its forward scan!)
================================================================================
```

**Pass 4 Grid Thread Partitioning (`uint s [[thread_position_in_grid]]`):**
- Let `normalCount = cellOffsets[hashTableSize - 1] + cellCounts[hashTableSize - 1]` (exact number of non-oversized bodies packed into `sortedProxies[0 .. normalCount - 1]`).
- Let `ovCount = min(counters[2], params.maxOversizedBodies)`.
- **Normal Debris Threads (`0 <= s < normalCount`):**
  1. Same-cell upper-triangular scan (`b = s + 1 .. end0`), skipping any hash-colliding body where `!all(cellB == cellA)`.
  2. 13 forward neighbor cells (`k = 0 .. 12`), skipping any hash-colliding body where `!all(cellB == nbCell)`.
  3. Normal-vs-Oversized scan (`oi = 0 .. ovCount - 1`), reading `proxies[oversizedIds[oi]]`. Costs **0 instructions** when `ovCount == 0`.
- **Oversized Tail Threads (`normalCount <= s < normalCount + ovCount`):**
  - Computes `oi = s - normalCount`, loads `idA = oversizedIds[oi]`, and scans `oj = oi + 1 .. ovCount - 1` for upper-triangular oversized-vs-oversized pairs.
- **Unused Tail Threads (`s >= normalCount + ovCount`):** Early return on line 657 (`if (oi >= ovCount) return;`).

### 12.2 `FrontierConvexHull` Topological & SoA Sub-Struct Layouts (`SatManifoldClipper.hpp`)

Every `FrontierConvexHull` maintains exact manifold half-edge connectivity alongside 4-wide NEON SoA streams and CSR adjacency:

| Sub-Struct | Exact Fields & Types | Size | Invariants / Traversal Usage |
| :--- | :--- | :---: | :--- |
| **`FrontierConvexHull::HalfEdge`** | `uint32_t origin`<br>`uint32_t twin` (`UINT32_MAX` = boundary)<br>`uint32_t face`<br>`uint32_t next`<br>`uint32_t prev` | `20 B` | Closed oriented loop around `face`; `halfEdges[twin].origin == halfEdges[next].origin`; zero boundary edges on valid closed convex hulls |
| **`FrontierConvexHull::Face`** | `V3 normal` (unit outward)<br>`float offset` (`dot(normal, x) <= offset`)<br>`uint32_t firstEdge`<br>`uint32_t edgeCount` | `24 B` | Coplanar-merged N-gon (`edgeCount >= 3`); walking `next` `edgeCount` times yields CCW face vertices for Sutherland-Hodgman clipping |
| **`FrontierConvexHull::UniqueEdge`** | `uint32_t v0`, `uint32_t v1`<br>`uint32_t face0`, `uint32_t face1`<br>`V3 dir` (unit vector `v0 -> v1`) | `32 B` | Deduplicated undirected edge table; `faces[face0].normal` & `faces[face1].normal` directly feed `isMinkowskiFace(a, b, c, d, tol)`! |
| **`SatWorkspace`** | `vector<ClipVertex> clipA, clipB`<br>`vector<SatContactPoint> candidates`<br>`vector<Proj2D> proj2d`<br>`vector<uint32_t> picked`<br>`vector<uint8_t> used` | *(reusable)* | Pre-reserved once per worker via `SatWorkspace::reserve(cfg)`; guarantees **0 heap allocations** during arbitrary N-gon clipping and `reduceManifoldPoints()` |
| **`SatManifoldHeader`** | `V3 normal`<br>`float minSeparationCm`<br>`uint32_t pointOffset`<br>`uint16_t pointCount`<br>`uint8_t colliding`<br>`uint8_t isEdgeContact` | `28 B` | Flat batch descriptor written by `SatBatchEvaluator::evaluateBoxBoxBatch()`; `pointsFor(pairIdx)` returns `std::span<const SatContactPoint>` |

### 12.3 Exact Analytical `Capsule-Box` & `Box-Box` Sub-Cases (`SatManifoldClipper.hpp`)

#### `collideCapsuleBox` Dual-Regime Solver
A capsule is the Minkowski sum of a line segment $S = [p_0, p_1]$ (center $c$, unit axis $\hat{u}$, half-height $h$) and a sphere of radius $r$. Transforming $S$ into the box's local AABB $[-H, +H]$ yields two distinct geometric regimes:
1. **Exterior / Shallow Regime (`closestSegmentAabbExact()` distance $d > 0$):**
   - Evaluates squared distance $f(s) = \|\text{clamp}(p(s), -H, +H) - p(s)\|^2$ piecewise across all $\le 6$ slab-crossing breakpoints where $p_k(s) = \pm H_k$.
   - If $d > r + \text{speculativeMarginCm}$, returns non-colliding immediately.
   - If the capsule axis lies parallel to the hit box face ($|\hat{u} \cdot \hat{n}_{\text{face}}| < 10^{-3}$), clips the segment $[p_0, p_1]$ against the 4 face side planes to emit a **2-point parallel contact manifold** (with persistent `ContactFeatureType::CapsuleFeature` keys), preventing resting capsules from tipping or wobbling!
2. **Deep Interior Regime (Segment Intersects Box AABB, $d == 0$):**
   - When the capsule centerline pierces inside $[-H, +H]$, clamping degenerates (`diff == 0`).
   - Falls into an exact **6-axis Box-face SAT penetration test** measuring signed penetration of both segment endpoints against $\pm X, \pm Y, \pm Z$ box faces, selecting the minimum-penetration exit face normal and clipping the segment to produce stable push-out contacts without normal inversion.

#### `collideBoxBox` Local Face Index Convention (`0..5`)
When `collideBoxBox` populates `ContactFeatureId::{refFace, incFace, inEdge, outEdge}`, box faces follow a fixed canonical numbering so warm-start keys remain invariant across rotations:
- Face `0` = `+X`, Face `1` = `-X`
- Face `2` = `+Y`, Face `3` = `-Y`
- Face `4` = `+Z`, Face `5` = `-Z`
- Incident face selection chooses the face `k` on the incident box minimizing `dot(worldFaceNormal[k], refWorldNormal)`.
- Clipping clips the 4 incident face vertices against the 4 tangent side planes of the reference face (`±u`, `±v`), recording the exact entering/exiting side plane indices in `inEdge`/`outEdge` and setting `type = ContactFeatureType::ClippedVertex` (3) on clipped intersections or `ContactFeatureType::FaceVertex` (1) on unclipped interior corners.

### 12.4 `GjkEpa.hpp` Result Structs & 3D Simplex Voronoi Dispatch

| Struct | Exact Verbatim Fields | Ownership / Lifetime |
| :--- | :--- | :--- |
| **`SupportPoint`** | `V3 p` (`a - b` Minkowski), `V3 a` (world witness on A), `V3 b` (world witness on B) | Value type (`48 B`) |
| **`GjkSimplex`** | `SupportPoint v[4]`, `float w[4]` (barycentric weights), `int count` (`1..4`) | Passed directly from `gjkDistance()` into `epaPenetration()` |
| **`GjkResult`** | `bool intersecting`, `float distanceCm`, `V3 normal` (`B -> A`), `V3 pointACm`, `V3 pointBCm`, `GjkSimplex simplex` | Returned by `gjkDistance()` |
| **`EpaResult`** | `bool valid`, `float depthCm` (`>= 0`), `V3 normal` (`B -> A`, equals `-win.normal`), `V3 pointACm`, `V3 pointBCm` | Returned by `epaPenetration()` |
| **`CcdResult`** | `bool hit`, `float toi` (`[0, 1]`), `V3 normal` (`B -> A`), `V3 pointACm`, `V3 pointBCm` | Returned by `gjkCast()` (SLERP-based; use `sweepScrewCcd()` for `> pi` spin!) |
| **`NarrowphaseContact`** | `bool colliding`, `float signedDistanceCm` (`< 0` penetrating), `V3 normal` (`B -> A`), `V3 pointACm`, `V3 pointBCm` | Unified return of `gjkEpaCollide()` |

**GJK Voronoi Simplex Reduction Ordering:**
- **2-Point Simplex (`[A, B]`):** Tests origin against segment `AB` (`dot(AB, AO) > 0` keeps `[A, B]` with `dir = (AB × AO) × AB`; else collapses to `[A]` with `dir = AO`).
- **3-Point Simplex (`[A, B, C]`):** Evaluates face normal `ABC = AB × AC`, edge plane normals `ABC × AC` and `AB × ABC` to isolate the exact closest vertex, edge, or triangle face (`+ABC` or `-ABC` hemisphere, flipping winding when below face so next vertex forms a positively oriented tetrahedron).
- **4-Point Simplex (`[A, B, C, D]`):** Evaluates the 3 newly created faces touching the latest support point `A` (`ABC`, `ACD`, `ADB`). If the origin lies outside none of the 3 faces, the origin is **certified enclosed** -> immediately returns `intersecting = true` for EPA! Otherwise reduces to the closest visible face/edge and continues.

### 12.5 `RigidGeometry::Gap::feature` Complete 17-Entry Feature Code Map

When inspecting `RigidGeometry::distance()`, `arrival()`, `reentry()`, or `SpineContact.inl` diagnostics, decode `Gap::feature` using this exact lookup table:

| `Gap::feature` Code | Geometric Axis Class | Formula / Origin |
| :---: | :--- | :--- |
| **`-2`** | Rounded Spine Contact | Analytic FP64 interval-preserving `spineContact()` (`halfSpineCm > 0`) |
| **`-1`** | Minkowski Ball / Sphere | Closest center-to-center or clamped vertex/edge rounded sphere contact |
| **`0` / `1` / `2`** | Face Axes of Frame A | `±a.axes[0]` (`X`), `±a.axes[1]` (`Y`), `±a.axes[2]` (`Z`) |
| **`3` / `4` / `5`** | Face Axes of Frame B | `±b.axes[0]` (`X`), `±b.axes[1]` (`Y`), `±b.axes[2]` (`Z`) |
| **`6` .. `14`** | Crossed Edge-Edge Axes (`a.axes[i] × b.axes[j]`) | Decodes as `i = (feature - 6) / 3`, `j = (feature - 6) % 3` (`i, j ∈ {0, 1, 2}`); only wins over face axes `0..5` if separation strictly beats the `< 0.002f cm` face-preference bias |

### 12.6 Quick-Reference Unit & Up-Axis Compatibility Matrix (Collision Modules)

Because different gameplay and physics modules historically adopted different up-axes or input conventions, verify this matrix whenever bridging Collision outputs to Rigid, Ragdoll, or IK systems:

| Module | Length Unit | Default Up-Axis | Orientation Type | Config Loading Pattern |
| :--- | :---: | :---: | :---: | :--- |
| `RigidGeometry.hpp` | `cm` | Axis-agnostic (`axes[1]` = spine) | `V4` (`Quat`) | Compile-time `skinCm` / `toleranceCm` |
| `QBVH4.hpp` / `StaticQBVH4.hpp` | `cm` | Axis-agnostic (3D AABB) | *(AABB only)* | `Qbvh4Config::loadDefaultConfig(registry)` (§3.7) |
| `GjkEpa.hpp` | `cm` (density `kg/m³` -> `kg·m²`) | Axis-agnostic (`capsuleAxis` explicit) | `V4` (`Quat`) | `GjkEpaConfig::parse()` *(hardcoded consumer audit §4.5)* |
| `SatManifoldClipper.hpp` | `cm` | Axis-agnostic (`+Z` face fallback) | `V4` (`Quat`) | `SatManifoldClipperConfig::loadDefaultConfig(reg)` |
| `GpuCollisionPipeline.{h,hpp,metal}` | `cm` | Axis-agnostic (Capsule local `+Y`) | `short4` (`snorm16`) | `GpuCollisionPipelineConfig::loadDefaultConfig(reg)` |
| `ScrewCcdAndSceneQueries.hpp` | `cm` | **`+Z` (`{0, 0, 1}` default in `CharacterCapsule`)** | `V4` (`Quat`) | `ScrewCcdAndSceneQueriesConfig::loadDefaultConfig(reg)` |


---

## 13. Recipe 5: Zero-Allocation Deforming Cloth BVH Refit, Sub-mm Self-Collision & 18-Core Deterministic Batched Queries

This production recipe pairs all three high-throughput deformable & batched query primitives from `ScrewCcdAndSceneQueries.hpp` inside a strict zero-allocation per-frame simulation loop (`1T == 18T` bit-identical results):

```cpp
#include "Engine/Config/ConfigRegistry.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"

using namespace engine::core;
using namespace engine::physics::collision;
using namespace engine::physics::collision::frontier;

struct DeformableAndQueryRuntime {
    ScrewCcdAndSceneQueriesConfig cfg{};
    DynamicMeshBvh clothBvh{};
    SelfCollisionSpatialHash selfHash{};
    std::vector<SelfCollisionPair> selfPairs{};

    // Pre-allocated flat outputs for 4,096 multi-hit rays + 1,024 sphere casts
    std::vector<SceneQueryHit> multiRayFlatHits{};
    std::vector<uint32_t> multiRayCounts{};
    std::vector<SceneQueryHit> sphereCastHits{};

    void initializeOnce(
        engine::config::ConfigRegistry& registry,
        std::span<const V3> bindPoseVerts,
        std::span<const MeshTriangle> clothTris )
    {
        cfg = ScrewCcdAndSceneQueriesConfig::loadDefaultConfig( registry );

        // 1. Build preorder DynamicMeshBvh once on bind-pose topology
        clothBvh.build( bindPoseVerts, clothTris, cfg );

        // 2. Pre-size SelfCollisionSpatialHash & output pairs once (0 steady-state allocs!)
        selfHash.configure( cfg, uint32_t( clothTris.size() ) );
        selfPairs.reserve( cfg.defaultMaxSelfCollisionPairs );

        // 3. Pre-size 18-core batched scene query buffers once
        multiRayFlatHits.resize( size_t( cfg.defaultBatchQueryCapacity ) * cfg.defaultMaxQueryHits );
        multiRayCounts.resize( cfg.defaultBatchQueryCapacity );
        sphereCastHits.resize( cfg.defaultBatchQueryCapacity );
    }

    void tickFrameZeroAlloc(
        const SceneQueryWorld& world,
        std::span<const V3> skinnedDeformedVerts,
        std::span<const RayQuery> aiVisionRays,
        std::span<const SceneQueryWorld::SphereCastQuery> footProbes )
    {
        // A. Single reverse-linear O(N) BVH refit (< 150 us for 16.5K tris, 0 allocs!)
        clothBvh.refit( skinnedDeformedVerts );

        // B. Example hitscan raycast directly against live deformed cloth / skin mesh
        const MeshRayHit clothHit = clothBvh.raycastClosest(
            skinnedDeformedVerts, V3{ 0.f, -200.f, 120.f }, V3{ 0.f, 1.f, 0.f }, 500.f );
        if ( clothHit.hit ) {
            // Apply precise cloth tear / bullet hole on triangle clothHit.triIndex
        }

        // C. Sub-millimeter (0.08 cm = 0.8 mm) cloth/hair self-collision detection
        selfHash.detect(
            skinnedDeformedVerts,
            clothBvh.triangles(),
            cfg.selfCollisionThicknessCm,
            selfPairs,
            cfg.defaultMaxSelfCollisionPairs );

        // D. 18-Core bit-deterministic batched multi-hit raycasts (1T == 18T exact parity!)
        const uint32_t rayCount = std::min<uint32_t>(
            uint32_t( aiVisionRays.size() ), cfg.defaultBatchQueryCapacity );
        world.raycastMultiHitBatch(
            aiVisionRays.subspan( 0, rayCount ),
            cfg.defaultMaxQueryHits,
            std::span<SceneQueryHit>( multiRayFlatHits ),
            std::span<uint32_t>( multiRayCounts ) );

        // E. 18-Core bit-deterministic batched sphere casts (1T == 18T exact parity!)
        const uint32_t sphereCount = std::min<uint32_t>(
            uint32_t( footProbes.size() ), cfg.defaultBatchQueryCapacity );
        world.sphereCastBatch(
            footProbes.subspan( 0, sphereCount ),
            std::span<SceneQueryHit>( sphereCastHits ).subspan( 0, sphereCount ) );
    }
};
```

### 13.1 Production Performance & Memory Tuning Playbook

| Scenario | Recommended Tunable Adjustment | Rationale & Measured Guardrail |
| :--- | :--- | :--- |
| **Massive Debris Explosion (`> 65,536` pieces)** | Override `max_bodies = 131072`, `max_contacts = 262144`, `hash_table_buckets = 262144` in `gpu_collision_pipeline_config.json` | Keeps spatial hash load factor `<= 0.5` and maintains `>= 15×` VRAM savings over Chaos (verified in Suite 0!) |
| **Mixed Small Pebbles + Large 80 cm Boulders on GPU** | Keep `cell_size_cm = 32.0` (so pebbles pack tightly), raise `max_oversized_bodies` if `counters.oversizedOverflowCount > 0` | Avoids inflating uniform cells for all 65K pebbles; oversized lane handles boulders in Pass 4 with zero normal-cell pollution |
| **High-Poly Destructible Hulls (`> 64` vertices)** | Use `FrontierConvexHull` with `hill_climb_vertex_threshold = 24` and `coplanar_merge_cos = 0.9995` | Bypass legacy `GjkEpa` 64-vert ceiling; CSR hill-climbing stays O(1) warm-started while Gauss-Map prunes `> 80%` of edge pairs |
| **Wide Ship Hulls / Heavy Tank Tracks Requiring `> 4` Contact Points** | Override `default_max_manifold_points = 8` in `sat_manifold_clipper_config.json` | `reduceManifoldPoints()` automatically engages Pt4+ farthest-point support selection with zero code changes (verified in Suite 0!) |
| **Ultra-Dense Hair Strands (`< 0.5 mm` spacing)** | Lower `self_collision_cell_size_cm` to `0.5` and `self_collision_thickness_cm` to `0.04`; double `self_collision_hash_table_buckets` to `131072` | Prevents excessive per-cell triangle clustering in `SelfCollisionSpatialHash::detect()` |
| **Steep Spiral Staircases with Narrow Treads** | Tune `max_step_up_height_cm` (`22 -> 26`), `min_step_forward_clearance_cm` (`1.0 -> 0.5`), and `max_walkable_slope_deg` (`48 -> 52`) | Allows reliable climbing on tight architectural risers without enabling steep-cliff wall climbing |
| **Extreme Dynamic World Edits (`QBVH4` dynamic AABBs exploding)** | Call `refitDynamic()` every frame, and schedule `prepareDynamicRebuild()` on a background worker followed by `commitDynamicRebuild()` every 16–32 frames | `updateDynamicBounds()` monotonically expands parents; periodic Morton rebuilds tighten AABBs with zero reader stalls via double-buffered `TreeBuffer` + version replay |
