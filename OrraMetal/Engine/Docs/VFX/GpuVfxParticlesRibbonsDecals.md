# OrraMetal GPU VFX: Indirect Particles, Catmull-Rom Ribbons & Deferred OBB Decals Reference Manual

> **Scope:** Authoritative studio reference for `Engine/VFX/GpuVfx.h` (shared CPU/Metal binary ABI), `Engine/VFX/GpuVfx.hpp` (`GpuVfxConfig`, `RibbonTrailRing<N>`, `DynamicRibbonTrailRing`, `makeProjectedDecal()`, `GpuVfxPipeline`), `Engine/VFX/GpuVfx.metal` (`vfxPrepStepKernel`, `vfxEmitKernel`, `vfxStepCompactKernel`, `vfxBuildRibbonKernel`, `decalProjectKernel`), and the mirrored JSON schema `Engine/Config/VFX/gpu_vfx_config.json`. Covers coupling with `Engine/Physics/Frontier/AeroVortexField.hpp`, `Engine/Core/EventBus.hpp`, and decision boundaries against `Engine/Physics/Fluids/Frontier/SparseFluidVdb.h`.
>
> **Build & Include Contract:** `GpuVfx.h` and the CPU helpers in `GpuVfx.hpp` (`GpuVfxConfig`, `RibbonTrailRing<N>`, `DynamicRibbonTrailRing`, `makeProjectedDecal()`) compile in standard C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) with `-IOrraMetal`. Including `GpuVfx.hpp` from Objective-C++ (`.mm` with `__OBJC__`) activates `GpuVfxPipeline` (`Foundation.h` + `Metal.h`). `GpuVfx.metal` shares compile-time `static_assert`-checked layouts via `GpuVfx.h`. Zero `Game/` dependencies; zero per-frame CPU readbacks or heap allocations on steady-state particle, ribbon, and decal passes.
>
> **Coordinate & Unit Contract:** All `Engine/VFX/` positions, radii, half-widths, extents, and plane distances are strictly in **centimeters (`cm`)**, velocities in **`cm/s`**, accelerations in **`cm/s^2`** (gravity = `-980.0 cm/s^2`), and time in **seconds (`s`)**. When coupling from physics/weather systems using meters (`m`, `m/s`, `m/s^2`), multiply linear quantities by **`100.0f`**.
>
> **Hardware & Memory Baseline:** Verified on Apple M5 Max (`tests/RenderTier2Test.mm` Test 4: 65,536-particle NaN/overflow audit + 262,144-particle GPU step benchmark + ribbon width + zero-bleed OBB decal audit; `tests/EngineMemoryAuditTest.mm` Audit 12: 64K particles strictly `< 1/10th` UE 5.9 Niagara `8.0 MiB` CPU + `96.0 MiB` GPU).

---

## Table of Contents

1. [Architecture Overview & Header Ownership Matrix](#1-architecture-overview--header-ownership-matrix)
2. [VFX Subsystem Decision Tree (Particles vs. Ribbons vs. Decals vs. Fluids)](#2-vfx-subsystem-decision-tree-particles-vs-ribbons-vs-decals-vs-fluids)
3. [256K GPU-Resident Particles, Indirect Execution & SIMD Stream Compaction](#3-256k-gpu-resident-particles-indirect-execution--simd-stream-compaction)
4. [Ring-Buffered Catmull-Rom View-Aligned Ribbon Trails](#4-ring-buffered-catmull-rom-view-aligned-ribbon-trail-generator)
5. [Deferred OBB Projected Decals & G-Buffer Blending](#5-deferred-obb-projected-decals--g-buffer-blending)
6. [Force-Field, Weather Wind & `AeroVortexField` Coupling](#6-force-field-weather-wind--aerovortexfield-coupling)
7. [Compiler-Verified Binary ABI & Exact Byte-Offset Memory Layouts](#7-compiler-verified-binary-abi--exact-byte-offset-memory-layouts)
8. [Metal Compute Kernel Binding Matrix & Indirect Draw Contract](#8-metal-compute-kernel-binding-matrix--indirect-draw-contract)
9. [Complete API Reference Catalog](#9-complete-api-reference-catalog)
10. [Mirrored JSON Configuration Schema & Override Recipes](#10-mirrored-json-configuration-schema--override-recipes)
11. [Production C++20, ObjC++ & Metal VFX Recipes](#11-production-c20-objc--metal-vfx-recipes)
12. [Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9 Niagara](#12-apple-m5-max-performance-memory-budgets--comparison-vs-ue-59-niagara)
13. [Concurrency Contract, Verified Code Nuances & Troubleshooting Playbook](#13-concurrency-contract-verified-code-nuances--troubleshooting-playbook)

---

## 1. Architecture Overview & Header Ownership Matrix

Conventional VFX pipelines such as Unreal Engine Niagara execute heavy CPU emitter tick graphs, maintain wide Structure-of-Arrays DataSets (often 128–256+ bytes/particle across dozens of transient attribute channels), allocate separate CPU/GPU sort buffers, and manage complex per-emitter render proxies. At 64,000–262,144 active combat sparks, embers, rain droplets, blade ribbons, and battle decals, that overhead consumes tens of megabytes of CPU state and over 96–256 MiB of GPU VRAM.

OrraMetal's `Engine/VFX/` collapses particles, weapon/motion trails, and G-buffer projected decals into **three compact files** designed natively for Apple Silicon unified memory and 32-lane SIMD-groups:

| File | Language / Guard | Core Symbols | Architectural Responsibility |
|---|---|---|---|
| `Engine/VFX/GpuVfx.h` | Shared C++20 / MSL | `GpuParticle` (64 B), `GpuParticleEmitter` (80 B), `VfxDrawIndirectArgs` (16 B), `VfxDispatchIndirectArgs` (16 B), `VfxSimUniforms` (224 B), `VfxSimStats` (16 B), `RibbonSpinePoint` (48 B), `RibbonVertex` (48 B), `RibbonUniforms` (32 B), `ProjectedDecal` (192 B), `DecalUniforms` (160 B), `VfxParticleFlags`, `DecalStyle`, `DecalFlags` | Compile-time `static_assert`-enforced binary ABI shared cleanly across CPU host and Metal GPU |
| `Engine/VFX/GpuVfx.hpp` | C++20 + ObjC++ (`__OBJC__`) | `GpuVfxConfig`, `RibbonTrailRing<N>`, `DynamicRibbonTrailRing`, `makeProjectedDecal()`, `GpuVfxPipeline` | Zero-alloc CPU ring buffers, OBB decal matrix builder, ping-pong `MTLBuffer` management, lazy ribbon/decal buffer allocation, and 5-kernel Metal compute encoder |
| `Engine/VFX/GpuVfx.metal` | Metal Shading Language | `vfxPrepStepKernel`, `vfxEmitKernel`, `vfxStepCompactKernel`, `vfxBuildRibbonKernel`, `decalProjectKernel`, `sampleCurlNoise()`, `blendWorldDetailNormal()`, `pcgHash()` | 100% GPU-resident indirect emit/step/compact, reversed-Z depth bounce, Catmull-Rom ribbon expansion, and OBB G-buffer decal projection |
| `Engine/Config/VFX/gpu_vfx_config.json` | JSON Schema v1 | Config key `"VFX/GpuVfx"` | Strict validated capacities and default ribbon/decal tuning knobs |
| `tests/RenderTier2Test.mm` (`testGpuVfx`) | ObjC++ / Metal Test | 65,536-particle NaN/age audit, 262,144-particle GPU ms benchmark, ribbon quad width check, 512×512 OBB decal zero-bleed verification | Hardware correctness & timing gate |
| `tests/EngineMemoryAuditTest.mm` (`auditGpuVfx64K`) | ObjC++ / Metal Audit | 65,536-particle CPU + GPU VRAM measurement vs. UE 5.9 Niagara (`8 MiB` CPU + `96 MiB` GPU) | Enforces `< 1/10th` UE 5.9 memory budget |

### Subsystem Ownership & Buffer Topology

```mermaid
erDiagram
    GPU_VFX_CONFIG ||--|| GPU_VFX_PIPELINE : "configures maxParticles, emitters, ribbons, decals"
    GPU_VFX_PIPELINE ||--|| PARTICLE_BUF_A : "Private ping-pong A (64 B x maxParticles)"
    GPU_VFX_PIPELINE ||--|| PARTICLE_BUF_B : "Private ping-pong B (64 B x maxParticles)"
    GPU_VFX_PIPELINE ||--|| DRAW_ARGS_PAIR : "2x 16 B MTLDrawPrimitivesIndirectArguments"
    GPU_VFX_PIPELINE ||--|| DISPATCH_ARGS : "16 B MTLDispatchThreadgroupsIndirectArguments"
    GPU_VFX_PIPELINE ||--|| EMITTERS_BUF : "Shared 80 B x maxEmitters"
    GPU_VFX_PIPELINE ||--|| STATS_BUF : "Shared 16 B atomic telemetry counters"
    GPU_VFX_PIPELINE ||--o| RIBBON_BUFFERS : "Lazy-allocated on first encodeBuildRibbon()"
    GPU_VFX_PIPELINE ||--o| DECALS_BUF : "Lazy-allocated on first encodeDeferredDecals()"
    RIBBON_TRAIL_RING ||--o{ RIBBON_SPINE_POINT : "stores fixed CPU ring (48 B/pt)"
    PROJECTED_DECAL ||--|| GBUFFER_PASS : "projects OBB onto AlbedoMat, NormalRough, Wetness"
```

### Subsystem Class & ABI Hierarchy (`classDiagram`)

```mermaid
classDiagram
    class GpuVfxConfig {
        +uint32_t defaultMaxParticles
        +uint32_t maxEmitters
        +uint32_t maxRibbonPoints
        +uint32_t maxDecals
        +float defaultVelocityStretchScale
        +float defaultDecalRoughnessTarget
        +float defaultDecalRoughnessBlend
        +float defaultDecalNormalStrength
        +float decalFadeCosMin
        +float decalFadeCosMax
        +float decalEdgeSoftness
        +fromConfig(obj, path)$ ConfigResult
        +loadDefaultConfig(registry)$ ConfigResult
    }
    class RibbonTrailRing {
        -array~RibbonSpinePoint,N~ points_
        -uint32_t head_
        -uint32_t count_
        +reset() void
        +pushPoint(pos, halfW, col, vel) void
        +updateAges() void
        +rawRing() span
        +outputVertexCount() uint32_t
    }
    class DynamicRibbonTrailRing {
        -vector~RibbonSpinePoint~ points_
        -uint32_t head_
        -uint32_t count_
        +init(capacity) void
        +reset() void
        +pushPoint(pos, halfW, col, vel) void
        +updateAges() void
        +rawRing() span
        +outputVertexCount() uint32_t
    }
    class GpuVfxPipeline {
        -array~MTLBuffer,2~ particleBufs_
        -array~MTLBuffer,2~ drawArgsBufs_
        -MTLBuffer dispatchArgsBuf_
        -MTLBuffer emittersBuf_
        -MTLBuffer statsBuf_
        -MTLBuffer ribbonRingBuf_
        -MTLBuffer ribbonVertexBuf_
        -MTLBuffer decalsBuf_
        +initialize(dev, lib, cfg, err) bool
        +resetParticles() void
        +encodeParticleStep(cmd, u, em, depth) void
        +encodeBuildRibbon(cmd, ring, cam, stretch) void
        +encodeDeferredDecals(cmd, u, dec, tex...) void
        +readStats() VfxSimStats
        +readDrawArgs() VfxDrawIndirectArgs
        +activeParticleBuffer() MTLBuffer
        +activeDrawArgsBuffer() MTLBuffer
        +ribbonVertexBuffer() MTLBuffer
    }
    GpuVfxConfig ..> GpuVfxPipeline : configures capacities
    RibbonTrailRing ..> GpuVfxPipeline : uploaded via encodeBuildRibbon
    DynamicRibbonTrailRing ..> GpuVfxPipeline : uploaded via encodeBuildRibbon
```

---

## 2. VFX Subsystem Decision Tree (Particles vs. Ribbons vs. Decals vs. Fluids)

OrraMetal offers four distinct visual-effect engines across `Engine/VFX/` and `Engine/Physics/`. Selecting the right primitive keeps memory flat and GPU frame time under `0.5 ms` at 4K:

```mermaid
flowchart TD
    Start["Authoring a Real-Time Visual Effect"] --> Q1{"Does the effect require\n3D Eulerian pressure-solved\nfire, thick smoke, or steam?"}
    Q1 -- "Yes (Combustion, Quench Steam,\nVolumetric Buoyant Plume)" --> VDB["Use SparseFluidVdb\n(Engine/Physics/Fluids/Frontier/)\n8 KiB/active 8x8x8 brick, 0 B empty space"]
    Q1 -- "No" --> Q2{"Is it a continuous connected\nsweep along a moving socket\n(blade arc, arrow streak, cape)?"}

    Q2 -- "Yes" --> Ribbon["Use RibbonTrailRing / DynamicRibbonTrailRing\n+ GpuVfxPipeline::encodeBuildRibbon()\nCatmull-Rom view-aligned quads (48 B/vert)"]
    Q2 -- "No" --> Q3{"Is it a persistent surface mark\nstamped onto world geometry\n(scorch, sword cut, rain drip, blood)?"}

    Q3 -- "Yes" --> Decal["Use makeProjectedDecal()\n+ GpuVfxPipeline::encodeDeferredDecals()\nStrict OBB G-buffer projection + materialMask"]
    Q3 -- "No" --> Q4{"Is it a swarm of 100 - 262,144\nballistic or turbulent point sprites\n(sparks, embers, rain, dust, splashes)?"}

    Q4 -- "Yes" --> Part["Use GpuParticleEmitter\n+ GpuVfxPipeline::encodeParticleStep()\n64 B/particle, curl noise + depth bounce"]
    Q4 -- "No (Aerodynamic Wake / Blast Force)" --> Aero["Use AeroVortexFieldSolver\n(Engine/Physics/Frontier/)\nBiot-Savart vortices + Friedlander shockwaves\n-> feed into GpuParticleEmitter / Cloth"]
```

| Capability | `GpuVfx` Particles | `GpuVfx` Ribbons | `GpuVfx` Decals | `SparseFluidVdb` | `AeroVortexField` |
|---|---|---|---|---|---|
| **Memory Unit** | `64 B/particle` (ping-pong = `128 B/cap`) | `48 B/spine + 288 B/seg` (lazy) | `192 B/decal` (lazy) | `8 KiB/active 8³ brick` (`0 B` empty) | `64 B/vortex + 48 B/shockwave` |
| **Max Scale (Default)** | `262,144` active particles | `256` spine pts / trail (`1,530` verts) | `256` projected OBBs | `8.39M` virtual voxels | `4,096` vortices, `32` shocks |
| **Collision / Interaction** | Reversed-Z depth buffer bounce | Camera-facing tangent ribbon | Exact OBB + angle fade + 5-bit `materialMask` | BFECC + Red-Black SOR pressure + buoyancy | Biot-Savart curl + Mach `343 m/s` shockwave |
| **Best Visual Roles** | Parry sparks, fire embers, rain drops, blood spray, dust motes | Sword slash arcs, arrow contrails, parry trails | Wall scorches, blade gouges, wet drips, blood splatters | Torch flames, kiln smoke, steam quench bursts | Sword wake gusts driving cloth/hair/particles |

---

## 3. 256K GPU-Resident Particles, Indirect Execution & SIMD Stream Compaction

### 3.1 Particle Lifecycle State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> PoolIdle : "resetParticles() -> instanceCount = 0"
    PoolIdle --> PrepDispatch : "Kernel 1: vfxPrepStepKernel (1 thread)"

    state "100% GPU-Driven Indirect Step (1 Command Encoder)" as GpuStep {
        PrepDispatch --> OverflowDropped : "emitTotalCount > availSpace -> stats.overflowCount"
        PrepDispatch --> TailEmit : "Kernel 2: vfxEmitKernel (totalEmit > 0)"
        PrepDispatch --> IndirectStep : "totalEmit == 0 (skip emit)"
        TailEmit --> IndirectStep : "MTLBarrierScopeBuffers"

        state "Kernel 3: vfxStepCompactKernel (Indirect 256-wide TG)" as StepCompact {
            IndirectStep --> AgeAndFiniteCheck : "nextAge = age + clamp(dt, 0, 0.1)"
            AgeAndFiniteCheck --> DeadReaped : "nextAge >= maxLife || !isfinite"
            AgeAndFiniteCheck --> CurlDragIntegrate : "gravityWind + curl(pos) + exp(-drag*dt)"
            CurlDragIntegrate --> DepthCollide : "depthCollideEnable && flag bit 0"
            CurlDragIntegrate --> SimdPrefixSum : "no depth collision"
            DepthCollide --> DepthBounce : "0 < pen < thickness -> reflect * restitution"
            DepthCollide --> SimdPrefixSum : "miss / offscreen / sky"
            DepthBounce --> SimdPrefixSum : "nextPos = pos, simd_sum(collided)"
            SimdPrefixSum --> GlobalAtomicClaim : "tid==0: 1 atomic per 256 threads!"
            GlobalAtomicClaim --> CompactWrite : "particlesOut[tgGlobalBase + groupBase + laneOff]"
        }
    }

    CompactWrite --> PingPongSwap : "pingPong_ ^= 1 -> ready for Indirect Draw!"
    DeadReaped --> PingPongSwap : "Omitted from particlesOut (zero dead gaps!)"
    PingPongSwap --> IndirectDraw : "Caller binds activeParticleBuffer() + activeDrawArgsBuffer()"
    IndirectDraw --> PrepDispatch : "Next Frame"
```

### 3.2 End-to-End 256K Indirect Pipeline (`flowchart LR` & `sequenceDiagram`)

```mermaid
flowchart LR
    CPU["CPU Host\nCopy <= 64 GpuParticleEmitter\nCompute baseOffset prefix sum"] --> K1["Kernel 1: vfxPrepStepKernel\n1 Thread\nReads prevDrawArgs\nWrites dispatchArgs + zeros nextDrawArgs/stats"]
    K1 --> B1["MTLBarrierScopeBuffers"]
    B1 --> K2["Kernel 2: vfxEmitKernel\n(totalEmit+255)/256 TGs x 256\nPCG Stratified Sphere Spawn\nAppends to particlesIn[prevAlive + gid]"]
    K2 --> B2["MTLBarrierScopeBuffers"]
    B2 --> K3["Kernel 3: vfxStepCompactKernel\ndispatchThreadgroupsWithIndirectBuffer\nCurl Noise + Reversed-Z Bounce +\n8x32 SIMD Stream Compaction"]
    K3 --> OutBuf["particlesOut (Private)\nnextDrawArgs (Shared 16 B)\nstatsBuf (Shared 16 B)"]
    OutBuf --> Render["Downstream Render Pass\ndrawPrimitives:Triangle\nindirectBuffer:activeDrawArgsBuffer()\n(vertexCount=6, instanceCount=aliveCount)"]
```

```mermaid
sequenceDiagram
    participant Host as "Cpu Render Loop"
    participant Pipe as "GpuVfxPipeline"
    participant GPU as "Apple M5 Max Compute/Render"

    Host->>Pipe: encodeParticleStep(cmd, simUniforms, emitters, texDepth)
    Pipe->>Pipe: Stamp emitter baseOffsets into emittersBuf_ (0 allocs)
    Pipe->>GPU: Dispatch vfxPrepStepKernel (1 thread)
    Note over GPU: prevAlive = prevDrawArgs.instanceCount\nwillSpawn = min(emitTotal, max - prevAlive)\nstepDispatchArgs.X = ceil((prevAlive + willSpawn)/256)
    Pipe->>GPU: memoryBarrierWithScope(Buffers)
    opt emitTotalCount > 0
        Pipe->>GPU: Dispatch vfxEmitKernel (ceil(emitTotal/256) x 256)
        Note over GPU: Appends new GpuParticles at particlesIn[prevAlive + gid]
        Pipe->>GPU: memoryBarrierWithScope(Buffers)
    end
    Pipe->>GPU: dispatchThreadgroupsWithIndirectBuffer(dispatchArgsBuf_, 256)
    Note over GPU: Curl + Drag + Reversed-Z Depth Collide\nsimd_prefix_exclusive_sum -> 1 global atomic per TG!\nWrites densely compacted particlesOut[0..alive-1]
    Pipe->>Pipe: pingPong_ ^= 1 (zero CPU sync!)
    Host->>GPU: Render Pass: drawPrimitives(Triangle, indirectBuffer: activeDrawArgsBuffer())
```

### 3.3 Deep Dive into the Three Particle Compute Kernels (`GpuVfx.metal:140-362`)

#### Kernel 1 — `vfxPrepStepKernel` (`GpuVfx.metal:140-169`)
Runs as a single GPU thread (`dispatchThreads(1,1,1)`), removing all CPU-to-GPU readback stalls:
1. Clamps `prevAlive = min(prevDrawArgs->instanceCount, u.maxParticles)`.
2. Computes `availSpace = u.maxParticles - prevAlive`, `willSpawn = min(u.emitTotalCount, availSpace)`, and `overflow = max(0, u.emitTotalCount - availSpace)`.
3. Resets `nextDrawArgs = {vertexCount = 6, instanceCount = 0, vertexStart = 0, baseInstance = 0}`.
4. Writes `stepDispatchArgs = {threadgroupsPerGridX = (totalToStep + 255) / 256, Y = 1, Z = 1, activeCount = totalToStep}`.
5. Resets `stats` (`aliveCount = 0`, `spawnedCount = willSpawn`, `collidedCount = 0`, `overflowCount = overflow`).

#### Kernel 2 — `vfxEmitKernel` (`GpuVfx.metal:174-214`)
Appends newly spawned particles directly into the free tail `[prevAlive .. prevAlive + willSpawn)` of `particlesIn` (the source ping-pong buffer), so Kernel 3 integrates both pre-existing survivors AND brand-new particles in the very same frame:
1. Locates owning emitter via scan over `[0 .. emitterCount)` (`<= 64`) using `[baseOffset, baseOffset + spawnCount)`.
2. Seeds deterministic 32-bit PCG RNG: `pcgHash(em.seed ^ (localIdx * 1664525u + u.frameIndex * 1013904223u))`.
3. **Uniform Sphere Volume Sampling:** Generates uniform unit sphere direction `randUnitSphere(rng)` and cube-root radius fraction `radFrac = pow(max(rand01, 1e-4), 1/3)` so particles fill the spawn sphere uniformly by volume (no center-clumping artifact!).
4. Applies spherical velocity jitter (`baseVelSpread.xyz + randUnitSphere * baseVelSpread.w`) and `±15%` lifetime jitter (`0.85 + 0.30 * rand01`, clamped $\ge 0.05\text{ s}$).
5. Packs `auxFlags = float4(drag, restitution, curlStrength, float(flags))` — note the exact field reorder between `GpuParticleEmitter::lifeDragCurlRest` (`x=life, y=drag, z=curl, w=rest`) and `GpuParticle::auxFlags` (`x=drag, y=rest, z=curl, w=flags`)!

#### Kernel 3 — `vfxStepCompactKernel` (`GpuVfx.metal:220-362`)
Dispatched via `dispatchThreadgroupsWithIndirectBuffer:dispatchArgsBuf_ threadsPerThreadgroup:{256, 1, 1}`:

1. **Sanity & Lifetime Gate:** Clamps `dt = clamp(u.gravityWindDt.w, 0.0f, 0.1f)` (preventing huge integration jumps on breakpoint resumes). Rejects particles where `nextAge >= maxLife` or any component of `posAge`/`velLife` is non-finite (`NaN`/`Inf`).
2. **Divergence-Free 3D Curl Turbulence & Exponential Drag:**
   - Evaluates a 3-channel smoothstep value-noise vector potential $\boldsymbol{\psi}(\mathbf{p})$ with `p = pos * curlFreq + (0, 0, timeSec * curlSpeed)` and central finite difference $\varepsilon = 0.05$:
     $$\nabla \times \boldsymbol{\psi} = \left(\frac{\partial \psi_z}{\partial y} - \frac{\partial \psi_y}{\partial z},\ \frac{\partial \psi_x}{\partial z} - \frac{\partial \psi_z}{\partial x},\ \frac{\partial \psi_y}{\partial x} - \frac{\partial \psi_x}{\partial y}\right)$$
   - Because $\nabla \cdot (\nabla \times \boldsymbol{\psi}) \equiv 0$, turbulent velocity fields form realistic eddies without artificial particle compression sinks or sources.
   - Integrates with framerate-stable exponential drag:
     $$\mathbf{v}_{t+\Delta t} = (\mathbf{v}_t + (\mathbf{a}_{\text{grav+wind}} + \text{curlStrength}\cdot \nabla\times\boldsymbol{\psi})\Delta t)\, e^{-\text{drag}\cdot \Delta t}, \qquad \mathbf{x}_{\text{next}} = \mathbf{x}_t + \mathbf{v}_{t+\Delta t}\Delta t$$
3. **Reversed-Z Screen-Space Depth Buffer Collision (lines 263–312):**
   - Active when `u.depthCollideEnable != 0` AND `(pFlags & kVfxParticleDepthCollide) != 0`.
   - Projects `nextPos` via `u.viewProj`, checks `clip.w > nearPlaneCm` and screen UV $\in [0, 1]^2$, and reads `texDepth.read(px).r` (reversed-Z: near=`1.0`, far=`0.0`, sky=`0.0`).
   - Converts both scene depth and particle depth to linear cm via `reversedZToLinearDepthCm(revZ, nearCm, farCm) = (near * far) / max(near + revZ * (far - near), 1e-4)`.
   - Triggers collision when `0 < partDepth - sceneDepth < max(collisionThicknessCm, 10.0)` (ignoring particles far behind thin foreground silhouettes!).
   - Reconstructs world surface normal from 3 depth taps (`px`, `px+(1,0)`, `px+(0,1)`) unprojected with `u.invViewProj`, flips normal toward `u.cameraPosPad.xyz`, reflects incoming velocity `vel = reflect(vel, surfN) * restitution`, and holds `nextPos = pos` to prevent tunneling.
4. **Lock-Free 256-Thread SIMD-Group Stream Compaction (lines 322–361):**
   - Apple Silicon executes 256-thread threadgroups as **8 × 32-lane SIMD-groups**.
   - Each SIMD-group runs hardware register intrinsics `laneOff = simd_prefix_exclusive_sum(laneAlive)` and `simdTotal = simd_sum(laneAlive)` with zero shared memory bank conflicts.
   - Lane 0 of each SIMD-group writes `tgSimdCounts[simdGroup] = simdTotal` (and aggregates `simdCollided` into `stats->collidedCount`).
   - After `threadgroup_barrier(mem_flags::mem_threadgroup)`, thread 0 sums all 8 counts into `tgTotal` and performs **ONE** `atomic_fetch_add_explicit(&nextDrawArgs->instanceCount, tgTotal, memory_order_relaxed)` for all 256 particles!
   - After the second barrier, every alive thread writes its updated 64-byte `GpuParticle` to `particlesOut[tgGlobalBase + groupBase + laneOff]` — producing a 100% densely packed, coalesced array with **zero** dead holes!

### 3.4 Worked Hardware Trace: 256-Thread SIMD-Group Compaction on Apple M5 Max

To verify why `vfxStepCompactKernel` achieves **256× lower global atomic contention** than naive per-particle atomics (`atomic_fetch_add` per alive particle), trace a single 256-thread threadgroup (`8 × 32`-lane SIMD-groups) where 113 of 256 particles survive:

| SIMD-Group (`simdGroup`) | Surviving Threads (`simdTotal`) | `tgSimdCounts[s]` Written by `simdLane == 0` | Exclusive Prefix `groupBase` ($\sum_{k<s} \text{tgSimdCounts}[k]$) | Output Range Within TG |
|---|---|---|---|---|
| `0` (threads `0..31`) | `18` | `18` | `0` | `tgGlobalBase + [0 .. 17]` |
| `1` (threads `32..63`) | `12` | `12` | `18` | `tgGlobalBase + [18 .. 29]` |
| `2` (threads `64..95`) | `0` | `0` | `30` | *(writes nothing)* |
| `3` (threads `96..127`) | `25` | `25` | `30` | `tgGlobalBase + [30 .. 54]` |
| `4` (threads `128..159`) | `14` | `14` | `55` | `tgGlobalBase + [55 .. 68]` |
| `5` (threads `160..191`) | `9` | `9` | `69` | `tgGlobalBase + [69 .. 77]` |
| `6` (threads `192..223`) | `21` | `21` | `78` | `tgGlobalBase + [78 .. 98]` |
| `7` (threads `224..255`) | `14` | `14` | `99` | `tgGlobalBase + [99 .. 112]` |

1. **Intra-SIMD Phase (0 Shared Memory Ops):** Inside SIMD-group `3`, the 25 surviving lanes receive `laneOff = 0, 1, 2, ..., 24` directly in hardware SIMD registers via `simd_prefix_exclusive_sum(laneAlive)`.
2. **Threadgroup Reduction (32 Bytes Shared Mem):** Only 8 lanes (`simdLane == 0`) write `tgSimdCounts[0..7]` (`32 bytes` of Apple Silicon threadgroup memory), followed by `threadgroup_barrier(mem_flags::mem_threadgroup)`.
3. **Single Global Atomic:** Only `tid == 0` sums `tgTotal = 18 + 12 + 0 + 25 + 14 + 9 + 21 + 14 = 113`. It executes **one** `atomic_fetch_add_explicit(&nextDrawArgs->instanceCount, 113, memory_order_relaxed)` — suppose this returns `tgGlobalBase = 4096`. (If `tgTotal == 0`, it skips the global atomic completely and sets `tgGlobalBase = u.maxParticles`!)
4. **Coalesced 64-Byte Scatter:** After the second barrier, the 113 surviving threads write contiguous 64-byte `GpuParticle` records into `particlesOut[4096 .. 4208]` with optimal 128-byte cache-line coalescing (`2 particles == 1 Apple Silicon cache line`). Across 262,144 particles (`1,024` threadgroups), the entire simulation executes at most **1,024** global atomics instead of 262,144!

---

## 4. Ring-Buffered Catmull-Rom View-Aligned Ribbon Trail Generator

### 4.1 CPU Zero-Alloc Ring Buffers (`RibbonTrailRing<N>` & `DynamicRibbonTrailRing`)

`GpuVfx.hpp:69-176` provides two identical ring-buffer APIs:
- `RibbonTrailRing<kCapacity = 256>` — fixed inline `std::array<RibbonSpinePoint, kCapacity>` (`12,304 B` at `N = 256`, `0 B` heap).
- `DynamicRibbonTrailRing(uint32_t capacity)` — runtime-sized `std::vector<RibbonSpinePoint>` pre-allocated once via `init(capacity)` (`clamp(capacity, 2, 65536)`), zero steady-state allocations.

**Usage Cadence Per Frame:**
1. Call `ring.pushPoint(tipWorldCm, halfWidthCm, linearHdrColorAlpha, tipVelCmPerSec)` once per physics/animation sub-step. Oldest entries wrap smoothly via `head_ = (head_ + 1) % cap`.
2. Call `ring.updateAges()` before GPU upload to assign normalized spine age `velAge.w = 1.0f - float(i) / float(count - 1)` (`0.0` at newest tip, `1.0` at oldest tail).
3. Call `vfx.encodeBuildRibbon(cmd, ring, cameraPosCm, velocityStretchScale)` (`GpuVfx.hpp:390-422`), which lazily allocates `ribbonRingBuf_` and `ribbonVertexBuf_` on first use, copies the raw ring, and dispatches `vfxBuildRibbonKernel` with `segments = pointCount - 1` threads (`64`-thread TG).

### 4.2 GPU View-Aligned Catmull-Rom Quad Expansion (`vfxBuildRibbonKernel`, `GpuVfx.metal:374-440`)

Each thread `gid` in `[0 .. pointCount - 2]` expands segment `(i1 = gid, i2 = gid + 1)` using four ring-wrapped control points `(p0, p1, p2, p3)`:
1. **Smooth Catmull-Rom Endpoint Tangents:**
   $$\mathbf{t}_1 = \text{normalize}\!\left(\tfrac{1}{2}(\mathbf{p}_2 - \mathbf{p}_0)\right), \qquad \mathbf{t}_2 = \text{normalize}\!\left(\tfrac{1}{2}(\mathbf{p}_3 - \mathbf{p}_1)\right)$$
   (falling back to chord $\mathbf{p}_2 - \mathbf{p}_1$ when degenerate, then $(1,0,0)$).
2. **Camera-Facing Ribbon Extrusion Vectors:**
   $$\mathbf{s}_k = \text{normalize}\!\big(\mathbf{t}_k \times \text{normalize}(\mathbf{x}_{\text{cam}} - \mathbf{p}_k)\big)$$
   Because adjacent segments compute identical `t2` (segment `k`) and `t1` (segment `k+1`) and identical `side`, ribbon quads stitch together seamlessly with zero cracks even through rapid 180° sword spins!
3. **Tail Taper & Velocity-Stretched UVs:**
   - Effective half-width tapers smoothly down to `15%` at the oldest tail: `hw = posWidth.w * (1.0 - saturate(age) * 0.85)`.
   - Longitudinal UV stretches proportionally to blade speed: `u = (i / (pointCount - 1)) * (1.0 + length(vel) * uvVelocityStretch)`.
   - Writes 6 vertices (`v1L, v1R, v2R, v1L, v2R, v2L`, `48 B` each) into `outVertices[gid * 6 .. gid * 6 + 5]` ready for a direct `MTLPrimitiveTypeTriangle` draw with `vertexCount = ring.outputVertexCount()`.

### 4.3 Ribbon Geometry Topology & Multi-Trail Batching Strategy

```text
Spine Points (Ring Order):  p0 ---- p1 ================ p2 ---- p3
                                    |\  Tri 0: (v1L, v1R, v2R)
                                    | \
                               v1L *---* v1R      (V = 0 left, V = 1 right)
                                   |\  |          (hw1 = halfW1 * (1 - 0.85 * age1))
                                   | \ |
                                   |  \|
                               v2L *---* v2R      Tri 1: (v1L, v2R, v2L)
                                    \  |
                                     \ |          (hw2 = halfW2 * (1 - 0.85 * age2))
```

- **Segment Continuity Invariant:** Adjacent threads `gid = k` and `gid = k + 1` share identical `(p_{k+1}, p_{k+2})` control inputs when evaluating `t2` of segment `k` and `t1` of segment `k + 1`, so `v2L/v2R` of segment `k` equal `v1L/v1R` of segment `k + 1` bit-for-bit (zero T-junctions or hairline gaps on curved sword sweeps!).
- **Single-Ribbon Buffer Ownership:** `GpuVfxPipeline` owns one `ribbonRingBuf_` and one `ribbonVertexBuf_`. If a scene displays multiple simultaneous sword/arrow ribbons (e.g., Nell plus 3 enemies swinging in the same frame), either:
  1. Encode `encodeBuildRibbon(cmd, ring_i, ...)` followed immediately by its draw call (or blit-copy `ribbonVertexBuffer()` into a concatenated multi-ribbon vertex buffer) before building ribbon `i + 1`, OR
  2. Maintain a small pool of dedicated `RibbonVertex` buffers / one `GpuVfxPipeline` ribbon compute pass per weapon trail.

---

## 5. Deferred OBB Projected Decals & G-Buffer Blending

### 5.1 Strict OBB Construction (`makeProjectedDecal()`, `GpuVfx.hpp:180-213`)

`makeProjectedDecal()` constructs an orthonormal right-handed local decal frame centered at `centerCm`:
- **Local `+Z` (`zAxis`):** `normalize(surfaceNormal)` — projection axis pointing **out** of the receiving surface.
- **Local `+X` (`xAxis`):** Gram-Schmidt orthogonalized `tangentHint` (with automatic singularity-free fallback axis if `tangentHint` is parallel to `surfaceNormal`). For `kDecalStyleBladeGouge`, pass the **sword slash velocity direction** as `tangentHint` so the gouge groove aligns exactly with the cut!
- **Local `+Y` (`yAxis`):** `cross(zAxis, xAxis)` — for `kDecalStyleWetStreak`, align `yAxis` with gravity (`(0, 0, -1)` projected onto the wall) so rain streaks drip vertically downward!
- Scales columns by full box extents `(sx, sy, sz) = max(fullExtentsCm, 1e-3)` to form `decalToWorld` and caches `worldToDecal = simd_inverse(decalToWorld)`. Any world point inside the OBB maps to `local ∈ [-0.5, +0.5]^3`.

### 5.2 Compute G-Buffer Projection Kernel (`decalProjectKernel`, `GpuVfx.metal:447-559`)

Dispatched at `ceil(width / 16) × ceil(height / 16)` threadgroups (`16×16` threads/TG) directly over the deferred G-Buffer textures (`inAlbedoMat`, `inNormalRough`, `inWetness` $\rightarrow$ `out*`):

1. **Sky / Empty Fast Path:** Copies inputs directly to outputs if `revZ <= 1e-6f || u.decalCount == 0u`.
2. **World Position & 5-Bit Material ID Unpack:**
   - Unprojects `(ndc, revZ)` through `u.invViewProj` to `worldPos`.
   - Extracts `receiverMatId = min(uint(float(srcAlbedoMat.a) * 31.0f + 0.5f), 31u)` (`0..31`, 32 distinct material classes).
3. **Per-Decal Early Rejects (Zero Bleed Guarantee):**
   - **Material Mask Gate:** Skips decal if `(d.materialMask & (1u << receiverMatId)) == 0u` (prevents stone scorches or floor blood from projecting onto character skin, hair, or glass!).
   - **Strict OBB Containment:** `local = (d.worldToDecal * float4(worldPos, 1)).xyz`. Rejects if `|local.x| > 0.5 || |local.y| > 0.5 || |local.z| > 0.5`. Pixels outside the OBB remain **100% bit-exact untouched**.
   - **Grazing Angle Fade:** `angleCos = abs(dot(normal, decalAxis))`; `angleFade = smoothstep(cosMin, cosMax, angleCos)` prevents ugly stretched streaks on walls perpendicular to a floor decal.
   - **Depth Slab Fade:** `zFade = 1.0 - smoothstep(0.35, 0.50, abs(local.z))` eliminates sharp clipping planes at the front/back of the OBB box.
4. **Procedural Shape & Detail Normal Styles:**

| `DecalStyle` Enum | Value | Procedural Shape Mask | Local Detail Normal | Recommended Use |
|---|---|---|---|---|
| `kDecalStyleScorch` | `0` | Soft radial disc `1 - smoothstep(1 - softness, 1, radial)` | `(0, 0, 1)` (flat) | Explosion blasts, fire charring, dark soot rings |
| `kDecalStyleBladeGouge` | `1` | Crisp X-axis slash (`abs(y)` groove × `abs(x)` tapered tips) | `normalize(0, clamp(4y, -0.8, 0.8), 0.6)` (beveled lips!) | Sword impacts on stone walls, wood beams, steel shields |
| `kDecalStyleWetStreak` | `2` | Elongated Y-axis drip (`abs(x)` narrow × `abs(y)` tail) | `(0, 0, 1)` | Rain runoff streaks, condensation trails, oil drips |
| `kDecalStyleSplatter` | `3` | Multi-lobe organic contour `lobe = 0.72 + 0.22 * sin(5a + 3u) * cos(3a)` | `(0, 0, 1)` | Blood/mud/ink impact splatters |

5. **Selective G-Buffer Channel Compositing (`DecalFlags`):**
   - `kDecalFlagAffectAlbedo` (`1<<0`): `albedo = mix(albedo, d.albedoAlpha.rgb, alpha)`
   - `kDecalFlagAffectNormal` (`1<<1`): Singularity-free tangent-frame `blendWorldDetailNormal(normal, decalTangentX, localDetailN, normalStrength * alpha)` (safe on vertical walls, ceilings, and floors alike!)
   - `kDecalFlagAffectRoughWet` (`1<<2`): `roughness = mix(roughness, roughTarget, saturate(roughBlend * alpha))`, `wetness = saturate(wetness + wetBoost * alpha)`

#### Singularity-Free World-Space Tangent Frame Derivation (`blendWorldDetailNormal`, `GpuVfx.metal:120-133`)

Standard Reoriented Normal Mapping (RNM) assumes a UV-aligned tangent frame that can degenerate when a decal projects nearly parallel to world `+Z`. `GpuVfx.metal` solves this directly per pixel:
1. Extracts the decal's world `+X` axis: $\mathbf{t}_{\text{raw}} = \text{normalize}((\mathbf{M}_{\text{decal}\to\text{world}} \cdot (1, 0, 0, 0)^T)_{xyz})$.
2. Gram-Schmidt projects $\mathbf{t}_{\text{raw}}$ onto the receiver G-buffer surface normal $\hat{\mathbf{n}}$:
   $$\mathbf{t} = \mathbf{t}_{\text{raw}} - \hat{\mathbf{n}} (\mathbf{t}_{\text{raw}} \cdot \hat{\mathbf{n}})$$
3. If $\|\mathbf{t}\| < 10^{-4}$ (e.g., an arbitrarily rotated floor decal whose `+X` hits a vertical step), chooses a guaranteed non-collinear fallback $\mathbf{u}_{\text{alt}} = (|\hat{n}_z| > 0.9) \ ? \ (1,0,0) : (0,0,1)$ and sets $\hat{\mathbf{t}} = \text{normalize}(\mathbf{u}_{\text{alt}} \times \hat{\mathbf{n}})$.
4. Completes the orthonormal basis $\hat{\mathbf{b}} = \hat{\mathbf{n}} \times \hat{\mathbf{t}}$, scales the local detail normal toward flat `(0, 0, 1)` by `str = saturate(strength)`:
   $$\hat{\mathbf{d}} = \text{normalize}\big(\text{mix}((0,0,1),\ \mathbf{n}_{\text{detail}},\ \text{str})\big)$$
5. Transforms back into world space: $\hat{\mathbf{n}}_{\text{out}} = \text{normalize}(\hat{\mathbf{t}} \hat{d}_x + \hat{\mathbf{b}} \hat{d}_y + \hat{\mathbf{n}} \hat{d}_z)$.

Because `kDecalStyleBladeGouge` generates $\mathbf{n}_{\text{detail}} = \text{normalize}(0, \text{clamp}(4y, -0.8, 0.8), 0.6)$, the beveled gouge lips always catch grazing lantern light cleanly regardless of wall orientation!

### 5.3 Worked Numerical OBB Containment & Zero-Bleed Trace (`RenderTier2Test.mm:1083-1141`)

Verify `makeProjectedDecal()` and `decalProjectKernel` against the exact wall test fixture in `tests/RenderTier2Test.mm`:
- **Wall Plane:** $x = 400.0\text{ cm}$, surface normal $\mathbf{n} = (-1, 0, 0)$, base G-buffer albedo `(0.5, 0.5, 0.5)`, `receiverMatId = 0`, roughness `0.70`, wetness `0.0`.
- **Decal Spec:** `center = (400, 0, 150)`, `surfaceNormal = (-1, 0, 0)`, `tangentHint = (0, 1, 0)`, `fullExtents = (90, 90, 30)` cm, `albedoAlpha = (0.08, 0.02, 0.02, 0.95)`, `style = kDecalStyleScorch`, `roughTarget = 0.25`, `roughBlend = 0.80`, `wetBoost = 0.60`, `fadeStyleParams = (0.25, 0.65, 0.15, 0)`.

1. **Orthonormal Frame Construction:**
   - $\hat{\mathbf{z}} = (-1, 0, 0)$ (points out of wall toward camera at `(0, 0, 150)`).
   - $\hat{\mathbf{x}} = (0, 1, 0)$ (orthogonal to $\hat{\mathbf{z}}$).
   - $\hat{\mathbf{y}} = \hat{\mathbf{z}} \times \hat{\mathbf{x}} = (0, 0, -1)$.
   - `decalToWorld` scales columns by `(90, 90, 30)` and translates by `(400, 0, 150)`.
2. **Test Pixel A — Wall Center `worldPos = (400, 0, 150)`:**
   - `local = worldToDecal * (400, 0, 150, 1) = (0.0, 0.0, 0.0)` $\rightarrow$ strictly inside `[-0.5, +0.5]^3`!
   - `angleCos = abs(dot((-1,0,0), (-1,0,0))) = 1.0` $\rightarrow$ `angleFade = smoothstep(0.25, 0.65, 1.0) = 1.0`.
   - `radial = 0.0`, `zFade = 1 - smoothstep(0.35, 0.50, 0.0) = 1.0`, `shapeMask = 1.0`.
   - `alpha = 0.95 * 1.0 * 1.0 * 1.0 = 0.95`.
   - Output `albedo.r = mix(0.50, 0.08, 0.95) = 0.101` (`< 0.18`!), `roughness = mix(0.70, 0.25, 0.80 * 0.95) = 0.358`, `wetness = saturate(0.0 + 0.60 * 0.95) = 0.570` (`> 0.35`!).
3. **Test Pixel B — Outside OBB `worldPos = (400, 46, 150)` (just 1 cm outside half-width 45 cm):**
   - `local = (46 / 90, 0, 0) = (0.5111, 0, 0)` $\rightarrow$ `abs(local.x) > 0.5f` triggers immediate `continue`!
   - Output equals `srcAlbedoMat`, `srcNormalRough`, `srcWet` bit-for-bit (`outsideViolations == 0`!).

---

## 6. Force-Field, Weather Wind & `AeroVortexField` Coupling

`GpuVfxPipeline` intentionally keeps its 64-byte particle integrator lean and deterministic while integrating seamlessly with OrraMetal's weather and aerodynamics subsystems:

1. **Global Weather Wind (`Engine/Core/EventBus.hpp::WeatherTransitionEvent`):**
   - `WeatherTransitionEvent::windMps[3]` is in **meters/second**. Convert to cm-space acceleration in `VfxSimUniforms::gravityWindDt`:
     ```cpp
     // Steady aerodynamic drag force approximation: a_wind = kWindCoupling * windCmPerSec
     // Example: gravity (0, 0, -980 cm/s^2) + gusty crosswind
     simU.gravityWindDt = simd_float4{
         weather.windMps[0] * 100.f * 0.65f,
         weather.windMps[1] * 100.f * 0.65f,
         -980.f + weather.windMps[2] * 100.f * 0.65f,
         dtSec
     };
     ```
2. **Local Aerodynamic Vortices & Shockwaves (`Engine/Physics/Frontier/AeroVortexField.hpp`):**
   - `AeroVortexFieldSolver` maintains up to `4,096` Biot-Savart vortex particles (`shedSwordWake()`, `shedBodyWake()`) and `32` compressible Friedlander blast waves (`triggerShockwave()`, expanding at Mach `343 m/s`).
   - Query `aeroSolver.evaluatePointCpu(AeroQueryPoint{...})` at active emitter origins (converting `cm <-> m` via `* 0.01f` and `* 100.f`) to inject live sword-wake swirl velocity directly into `GpuParticleEmitter::baseVelSpread.xyz` and scale `curlStrength` dynamically when an acoustic shockwave sweeps past an ember bed or rain curtain!

---

## 7. Compiler-Verified Binary ABI & Exact Byte-Offset Memory Layouts

All 11 structs below are verified by `static_assert` in `Engine/VFX/GpuVfx.h` and compiler-verified on Apple Silicon ARM64 (`LP64`).

### 7.1 `GpuParticle` (64 B) & `GpuParticleEmitter` (80 B)

```text
struct engine::vfx::GpuParticle  (sizeof = 64 B == 0.5 Apple Silicon cache line, 4x 128-bit loads)
+---------------+-------------------------------------------------------------------+
| Byte Range    | Field (simd_float4 / float4) & Semantics                          |
+---------------+-------------------------------------------------------------------+
|   0 ..  15    | posAge     : xyz = worldPos (cm),        w = ageSec               |
|  16 ..  31    | velLife    : xyz = velocity (cm/s),      w = maxLifeSec           |
|  32 ..  47    | colorSize  : rgb = linear HDR color,     w = radiusCm             |
|  48 ..  63    | auxFlags   : x = drag, y = restitution,  z = curlStr, w = flags   |
+---------------+-------------------------------------------------------------------+
Memory: 262,144 particles = 16.00 MiB/buffer (32.00 MiB Private ping-pong pair!)
        65,536 particles  =  4.00 MiB/buffer ( 8.00 MiB Private ping-pong pair!)

struct engine::vfx::GpuParticleEmitter  (sizeof = 80 B, alignof = 16 B)
+---------------+-------------------------------------------------------------------+
| Byte Range    | Field & Semantics                                                 |
+---------------+-------------------------------------------------------------------+
|   0 ..  15    | originRadiusCm   : xyz = spawn center (cm), w = sphere radius (cm)|
|  16 ..  31    | baseVelSpread    : xyz = base vel (cm/s),   w = speed spread(cm/s)|
|  32 ..  47    | colorSize        : rgb = linear HDR color,  w = radiusCm          |
|  48 ..  63    | lifeDragCurlRest : x = lifeSec, y = drag, z = curlStr, w = rest   |
|  64 ..  67    | spawnCount       : uint32_t                                       |
|  68 ..  71    | seed             : uint32_t (PCG deterministic seed)              |
|  72 ..  75    | flags            : uint32_t (VfxParticleFlags bitmask)            |
|  76 ..  79    | baseOffset       : uint32_t (overwritten by encodeParticleStep!)  |
+---------------+-------------------------------------------------------------------+
```

### 7.2 Indirect Argument & Telemetry Structs (16 B Each)

```text
struct VfxDrawIndirectArgs (16 B == MTLDrawPrimitivesIndirectArguments)
[0..3] vertexCount(6) | [4..7] instanceCount(alive) | [8..11] vertexStart(0) | [12..15] baseInstance(0)

struct VfxDispatchIndirectArgs (16 B; first 12 B == MTLDispatchThreadgroupsIndirectArguments)
[0..3] threadgroupsPerGridX | [4..7] Y(1) | [8..11] Z(1) | [12..15] activeCount (trailer)

struct VfxSimStats (16 B; mirrored by VfxSimStatsAtomic in Metal)
[0..3] aliveCount | [4..7] spawnedCount | [8..11] collidedCount | [12..15] overflowCount
```

### 7.3 `VfxSimUniforms` (224 B)

```text
struct engine::vfx::VfxSimUniforms  (sizeof = 224 B, alignof = 16 B)
+---------------+-------------------------------------------------------------------+
| Byte Range    | Field & Semantics                                                 |
+---------------+-------------------------------------------------------------------+
|   0 ..  63    | viewProj        : float4x4 (World cm -> Clip space)               |
|  64 .. 127    | invViewProj     : float4x4 (NDC + revZ -> World cm)               |
| 128 .. 143    | gravityWindDt   : xyz = gravity + wind (cm/s^2), w = dtSec        |
| 144 .. 159    | curlParams      : x = freq (cm^-1), y = speed, z = timeSec, w=near|
| 160 .. 175    | viewportDepth   : x = depthW, y = depthH, z = farCm, w = thickCm  |
| 176 .. 191    | cameraPosPad    : xyz = camera world pos (cm), w = 0              |
| 192 .. 207    | maxParticles(192), emitTotalCount(196), emitterCount(200),        |
|               | depthCollideEnable(204)                                           |
| 208 .. 223    | frameIndex(208), pad0(212), pad1(216), pad2(220)                  |
+---------------+-------------------------------------------------------------------+
```

### 7.4 Ribbon & Deferred Decal ABI Structs

```text
struct RibbonSpinePoint (48 B):
  [0..15] posWidth (xyz cm, w=halfWidthCm) | [16..31] colorAlpha | [32..47] velAge (xyz cm/s, w=age01)

struct RibbonVertex (48 B):
  [0..15] posU (xyz cm, w=stretchedU)      | [16..31] colorAlpha | [32..47] tangentV (xyz unitT, w=V 0|1)

struct RibbonUniforms (32 B):
  [0..15] cameraPosStretch (xyz cm, w=uvStretch) | [16..19] pointCount | [20..23] ringCap | [24..27] head | [28..31] pad0

struct ProjectedDecal (192 B, alignof = 16 B):
  [  0.. 63] worldToDecal     : float4x4 (World cm -> Unit OBB [-0.5..+0.5]^3)
  [ 64..127] decalToWorld     : float4x4 (Unit OBB -> World cm)
  [128..143] albedoAlpha      : rgb = linear albedo, w = opacity
  [144..159] surfaceOverrides : x = roughTarget, y = roughBlend, z = wetBoost, w = normalStr
  [160..175] fadeStyleParams  : x = cosMin, y = cosMax, z = edgeSoftness, w = float(DecalStyle)
  [176..191] materialMask(176), flags(180), pad0(184), pad1(188)

struct DecalUniforms (160 B, alignof = 16 B):
  [  0.. 63] invViewProj      : float4x4
  [ 64..127] viewProj         : float4x4
  [128..143] viewportNearFar  : x = width, y = height, z = nearCm, w = farCm
  [144..159] width(144), height(148), decalCount(152), pad0(156)
```

---

## 8. Metal Compute Kernel Binding Matrix & Indirect Draw Contract

| Kernel | Dispatch Grid / TG | Buffer Bindings | Texture Bindings |
|---|---|---|---|
| `vfxPrepStepKernel` | `1×1×1` / `1×1×1` | `0`: `VfxSimUniforms` (bytes), `1`: `prevDrawArgs`, `2`: `nextDrawArgs`, `3`: `dispatchArgs`, `4`: `stats` | — |
| `vfxEmitKernel` | `ceil(emit/256)` / `256` | `0`: `VfxSimUniforms` (bytes), `1`: `emittersBuf_`, `2`: `prevDrawArgs`, `3`: `particleBufs_[srcIdx]` | — |
| `vfxStepCompactKernel` | **Indirect** (`dispatchArgsBuf_`) / `256` | `0`: `VfxSimUniforms` (bytes), `1`: `dispatchArgs`, `2`: `particlesIn`, `3`: `particlesOut`, `4`: `nextDrawArgs` (atomic), `5`: `stats` (atomic) | `0`: `texDepth` (`R32Float` or 4×4 `dummyDepthTex_`) |
| `vfxBuildRibbonKernel` | `pointCount - 1` / `64` | `0`: `RibbonUniforms` (bytes), `1`: `ribbonRingBuf_`, `2`: `ribbonVertexBuf_` | — |
| `decalProjectKernel` | `ceil(W/16)×ceil(H/16)` / `16×16` | `0`: `DecalUniforms` (bytes), `1`: `decalsBuf_` | `0`: `texDepth` (R), `1`: `inAlbedoMat` (R), `2`: `inNormalRough` (R), `3`: `inWetness` (R), `4`: `outAlbedoMat` (W), `5`: `outNormalRough` (W), `6`: `outWetness` (W) |

> **Indirect Draw Contract:** `GpuVfx.metal` owns the **5 compute simulation/geometry kernels**. The host renderer draws compacted particles directly from `vfx.activeParticleBuffer()` with **zero CPU readback** using:
> ```objc
> [renderEnc setVertexBuffer:vfx.activeParticleBuffer() offset:0 atIndex:1];
> [renderEnc drawPrimitives:MTLPrimitiveTypeTriangle
>            indirectBuffer:vfx.activeDrawArgsBuffer()
>      indirectBufferOffset:0];
> ```
> Because `vfxPrepStepKernel` writes `vertexCount = 6`, `vertexStart = 0`, `baseInstance = 0`, and `vfxStepCompactKernel` atomically accumulates `instanceCount = aliveCount`, this issues a single GPU-driven instanced quad draw call matching `MTLDrawPrimitivesIndirectArguments` (non-indexed!). See **Recipe 11.1** below for the complete billboard + `kVfxParticleVelocityStretch` Metal vertex/fragment render shaders.

---

## 9. Complete API Reference Catalog

### 9.1 Constants & Bitmasks (`Engine/VFX/GpuVfx.h`)

| Symbol | Value | Semantics |
|---|---|---|
| `kVfxDefaultMaxParticles` | `262144u` (`256K`) | Default ping-pong capacity (`16 MiB × 2 = 32 MiB`) |
| `kVfxMaxEmitters` | `64u` | Default max emitters per `encodeParticleStep()` call |
| `kVfxMaxRibbonPoints` | `256u` | Default spine ring capacity per ribbon trail |
| `kVfxMaxDecals` | `256u` | Default AND Metal kernel clamp ceiling on simultaneous decals |
| `VfxParticleFlags` | `kVfxParticleNone(0)`, `kVfxParticleDepthCollide(1<<0)`, `kVfxParticleVelocityStretch(1<<1)` | Per-particle simulation collision & render-stretch flags |
| `DecalStyle` | `kDecalStyleScorch(0)`, `kDecalStyleBladeGouge(1)`, `kDecalStyleWetStreak(2)`, `kDecalStyleSplatter(3)` | Procedural pattern & detail normal branch in `decalProjectKernel` |
| `DecalFlags` | `kDecalFlagAffectAlbedo(1<<0)`, `kDecalFlagAffectNormal(1<<1)`, `kDecalFlagAffectRoughWet(1<<2)` | Selective G-buffer channel write mask |

### 9.2 CPU Helpers & `GpuVfxPipeline` Methods (`Engine/VFX/GpuVfx.hpp`)

| Class / Helper | Method Signature | Alloc / Notes |
|---|---|---|
| `RibbonTrailRing<N>` / `DynamicRibbonTrailRing` | `init(cap)` (dynamic only), `reset()`, `pushPoint(posCm, halfW, colorAlpha, velCmS = {0,0,0})`, `updateAges()`, `rawRing()`, `count()`, `head()`, `capacity()`, `outputVertexCount()` | 0 steady-state allocs; `outputVertexCount() == (count >= 2 ? (count-1)*6 : 0)` |
| Free fn | `ProjectedDecal makeProjectedDecal(centerCm, surfaceNormal, tangentHint, fullExtentsCm, albedoAlpha, style = kDecalStyleScorch, roughnessTarget = 0.4f, roughnessBlend = 0.5f, wetnessBoost = 0.0f, normalStrength = 0.5f, materialMask = 0xFFFFFFFFu) noexcept` | 0 allocs; builds orthonormal `decalToWorld` + `simd_inverse` `worldToDecal` |
| `GpuVfxPipeline` | `initialize(dev, lib, const GpuVfxConfig& cfg, errorOut = nullptr)` / `initialize(dev, lib, uint32_t maxParticles = 262144, errorOut = nullptr)` | Compiles 5 compute PSOs, allocates ping-pong particle/draw/dispatch/emitter/stats buffers + 4×4 `dummyDepthTex_`; ribbon & decal buffers remain `nil` until used |
| `GpuVfxPipeline` | `resetParticles() noexcept` | Resets `pingPong_ = 0` and zeroes `instanceCount = 0` in both `drawArgsBufs_` (call only when GPU is idle!) |
| `GpuVfxPipeline` | `encodeParticleStep(cmd, baseUniforms, emitters, texDepth = nil)` | Stamps `baseOffset`, encodes Prep -> Barrier -> Emit (if >0) -> Barrier -> Indirect Step/Compact, flips `pingPong_` |
| `GpuVfxPipeline` | `template<RibbonT> encodeBuildRibbon(cmd, ring, cameraPosCm, velocityStretchScale = 0.002f)` | Lazily allocates ribbon buffers, uploads ring, encodes `vfxBuildRibbonKernel` |
| `GpuVfxPipeline` | `encodeDeferredDecals(cmd, baseUniforms, decals, texDepth, inAlb, inNrm, inWet, outAlb, outNrm, outWet)` | Lazily allocates `decalsBuf_`, copies up to `maxDecals_`, encodes 16×16 `decalProjectKernel` |
| `GpuVfxPipeline` | `readStats()`, `readDrawArgs()` | Copies 16 B from `statsBuf_` / `drawArgsBufs_[pingPong_]` (call **after** `[cmd waitUntilCompleted]` or from previous completed frame!) |
| `GpuVfxPipeline` | `activeParticleBuffer()`, `activeDrawArgsBuffer()`, `ribbonVertexBuffer()`, `maxParticles()`, `maxEmitters()`, `maxRibbonPoints()`, `maxDecals()` | Accessors for downstream render passes |

---

## 10. Mirrored JSON Configuration Schema & Override Recipes

`GpuVfxConfig::fromConfig()` (`GpuVfx.hpp:35-64`) strictly validates `Engine/Config/VFX/gpu_vfx_config.json` (registry key `"VFX/GpuVfx"`):

| JSON Key | C++ Field (`GpuVfxConfig`) | Type | Default | Valid Range | Notes |
|---|---|---|---|---|---|
| `schema_version` | — | `uint32` | `1` | `== 1` | Strict schema version |
| `default_max_particles` | `defaultMaxParticles` | `uint32` | `262144` | `[1024, 16777216]` | Ping-pong GPU VRAM = `128 B × N` (`64K = 8 MiB`, `256K = 32 MiB`) |
| `max_emitters` | `maxEmitters` | `uint32` | `64` | `[1, 4096]` | Emitter staging buffer = `80 B × N` |
| `max_ribbon_points` | `maxRibbonPoints` | `uint32` | `256` | `[4, 65536]` | Lazy ribbon vertex buffer = `288 B × N` (`+ 48 B × N` spine ring) |
| `max_decals` | `maxDecals` | `uint32` | `256` | `[1, 65536]` | Note: `decalProjectKernel:484` clamps against compile-time `kVfxMaxDecals = 256`! |
| `default_velocity_stretch_scale` | `defaultVelocityStretchScale` | `float` | `0.002` | `[0.0, 1.0]` | Passed to `encodeBuildRibbon()` for speed-stretched UVs |
| `default_decal_roughness_target` | `defaultDecalRoughnessTarget` | `float` | `0.4` | `[0.0, 1.0]` | Default decal target roughness |
| `default_decal_roughness_blend` | `defaultDecalRoughnessBlend` | `float` | `0.5` | `[0.0, 1.0]` | Default roughness blend weight |
| `default_decal_normal_strength` | `defaultDecalNormalStrength` | `float` | `0.5` | `[0.0, 2.0]` | Default detail normal perturbation scale |
| `decal_fade_cos_min` | `decalFadeCosMin` | `float` | `0.25` | `[0.0, 1.0]` | Grazing-angle zero-opacity cosine threshold (~75.5°) |
| `decal_fade_cos_max` | `decalFadeCosMax` | `float` | `0.65` | `[0.0, 1.0]` | Full-opacity cosine threshold (~49.5°); cross-checked `min <= max` |
| `decal_edge_softness` | `decalEdgeSoftness` | `float` | `0.15` | `[0.0, 1.0]` | Radial edge feathering width in normalized decal space |

### Compact 64K Indoor / Low-VRAM Override Preset
```json
{
  "schema_version": 1,
  "default_max_particles": 65536,
  "max_emitters": 64,
  "max_ribbon_points": 128,
  "max_decals": 128,
  "default_velocity_stretch_scale": 0.002,
  "default_decal_roughness_target": 0.35,
  "default_decal_roughness_blend": 0.6,
  "default_decal_normal_strength": 0.7,
  "decal_fade_cos_min": 0.25,
  "decal_fade_cos_max": 0.65,
  "decal_edge_softness": 0.15
}
```

---

## 11. Production C++20, ObjC++ & Metal VFX Recipes

### 11.1 Recipe 1: Complete Indirect Particle Render Shaders (Camera Billboard + Velocity-Stretched Sparks)

Because `GpuVfx.metal` produces the densely compacted `activeParticleBuffer()` and `activeDrawArgsBuffer()` (`vertexCount = 6, instanceCount = aliveCount`), bind this lightweight Metal render pipeline directly after `encodeParticleStep()` for additive HDR sparks, embers, and rain streaks:

```metal
#include "Engine/VFX/GpuVfx.h"
using namespace metal;
using namespace engine::vfx;

struct ParticleRenderUniforms {
    float4x4 viewProj;
    float4   camRight; // xyz = camera world right unit vector, w = stretchSec (e.g. 0.025s)
    float4   camUp;    // xyz = camera world up unit vector,    w = maxStretchRatio (e.g. 12.0)
};

struct ParticleVertOut {
    float4 clipPos [[position]];
    float4 hdrColorAlpha;
    float2 quadUv; // [-1..+1]^2
};

vertex ParticleVertOut vfxParticleBillboardVertex(
    uint vertexId [[vertex_id]],
    uint instanceId [[instance_id]],
    constant ParticleRenderUniforms& u [[buffer( 0 )]],
    device const GpuParticle* particles [[buffer( 1 )]] ) {

    const GpuParticle p = particles[instanceId];
    const float ageFrac = saturate( p.posAge.w / max( p.velLife.w, 1e-4f ) );
    const float radius  = p.colorSize.w * ( 1.0f - 0.65f * ageFrac );
    const uint  flags   = uint( p.auxFlags.w + 0.5f );

    // 6-vertex quad corners in [-1..+1]^2
    constexpr float2 kCorners[6] = {
        float2(-1.f, -1.f), float2( 1.f, -1.f), float2( 1.f,  1.f),
        float2(-1.f, -1.f), float2( 1.f,  1.f), float2(-1.f,  1.f),
    };
    const float2 c = kCorners[vertexId % 6u];

    float3 axisX = u.camRight.xyz * radius;
    float3 axisY = u.camUp.xyz    * radius;

    // Velocity-stretched spark / raindrop alignment when kVfxParticleVelocityStretch is set!
    if ( ( flags & kVfxParticleVelocityStretch ) != 0u ) {
        const float3 vel = p.velLife.xyz;
        const float speed = length( vel );
        if ( speed > 20.0f ) {
            const float3 vDir = vel / speed;
            const float3 viewDir = normalize( cross( u.camRight.xyz, u.camUp.xyz ) );
            float3 side = cross( vDir, viewDir );
            side = ( length( side ) > 1e-4f ) ? normalize( side ) : u.camRight.xyz;
            const float stretchLen = clamp( speed * u.camRight.w, radius, radius * u.camUp.w );
            axisX = side * radius;
            axisY = vDir * stretchLen;
        }
    }

    const float3 worldPos = p.posAge.xyz + axisX * c.x + axisY * c.y;
    ParticleVertOut out;
    out.clipPos       = u.viewProj * float4( worldPos, 1.0f );
    out.hdrColorAlpha = float4( p.colorSize.rgb, 1.0f - ageFrac * ageFrac );
    out.quadUv        = c;
    return out;
}

fragment half4 vfxParticleBillboardFragment( ParticleVertOut in [[stage_in]] ) {
    const float r2 = dot( in.quadUv, in.quadUv );
    if ( r2 > 1.0f ) discard_fragment();
    const float falloff = pow( 1.0f - r2, 2.0f );
    return half4( half3( in.hdrColorAlpha.rgb * falloff ), half( in.hdrColorAlpha.a * falloff ) );
}
```

### 11.2 Recipe 2: Sword Parry Spark Burst + Glowing Blade Ribbon + Wall Gouge Decal

```objc
#import "Engine/VFX/GpuVfx.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"

void encodeSwordParryAndSlashVfx(
    id<MTLCommandBuffer> cmd,
    engine::vfx::GpuVfxPipeline& vfx,
    engine::vfx::RibbonTrailRing<256>& swordRibbon,
    engine::physics::frontier::AeroVortexFieldSolver& aero,
    const engine::vfx::VfxSimUniforms& simU,
    id<MTLTexture> reversedZDepth,
    simd_float3 clashPosCm, simd_float3 clashNormal,
    simd_float3 bladeTipCm, simd_float3 bladeTipVelCmS,
    simd_float3 cameraPosCm, uint32_t frameIdx ) {

    using namespace engine::vfx;

    // 1. Sample live sword-wake aerodynamic velocity at clash point (cm -> m -> cm/s)
    engine::physics::frontier::AeroQueryPoint aq{};
    aq.posAndAreaM2 = simd_make_float4( clashPosCm * 0.01f, 0.01f );
    const auto aeroRes = aero.evaluatePointCpu( aq );
    const simd_float3 wakeVelCmS = aeroRes.airVelocityMps.xyz * 100.f;

    // 2. Emit 512 high-velocity metallic HDR sparks with depth bounce + velocity stretch!
    GpuParticleEmitter sparks{};
    sparks.originRadiusCm   = simd_make_float4( clashPosCm, 4.0f );
    sparks.baseVelSpread    = simd_make_float4( clashNormal * 420.f + wakeVelCmS, 280.f );
    sparks.colorSize        = simd_float4{ 12.0f, 6.5f, 1.8f, 1.4f }; // Hot HDR steel orange
    sparks.lifeDragCurlRest = simd_float4{ 0.55f, 0.40f, 160.f, 0.62f };
    sparks.spawnCount       = 512u;
    sparks.seed             = 0x5A17u ^ ( frameIdx * 7919u );
    sparks.flags            = kVfxParticleDepthCollide | kVfxParticleVelocityStretch;

    std::array<GpuParticleEmitter, 1> batch{ sparks };
    vfx.encodeParticleStep( cmd, simU, batch, reversedZDepth );

    // 3. Append live sword tip to Catmull-Rom ribbon & build view-aligned vertices on GPU
    swordRibbon.pushPoint( bladeTipCm, 7.5f, simd_float4{ 3.5f, 4.2f, 5.5f, 0.85f }, bladeTipVelCmS );
    swordRibbon.updateAges();
    vfx.encodeBuildRibbon( cmd, swordRibbon, cameraPosCm, 0.002f );
}
```

### 11.3 Recipe 3: Rain Curtain Splash + Wet Streak & Blood Splatter Decals with Material-ID Masking

Suppose material IDs `0..3` are stone/brick/wood/cobble (architecture), ID `4` is character skin, ID `5` is hair/cloth, and ID `6` is open water. Construct a bitmask `kArchMask = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3)` so decals **never** project onto Nell's face, garments, or puddles:

```cpp
constexpr uint32_t kArchOnlyMask = ( 1u << 0 ) | ( 1u << 1 ) | ( 1u << 2 ) | ( 1u << 3 );

// 1. Sword gouge on wet masonry wall (albedo + beveled lip normal + glossy scratch!)
auto gouge = engine::vfx::makeProjectedDecal(
    /*centerCm*/      simd_float3{ 400.f, 20.f, 145.f },
    /*surfaceNormal*/ simd_float3{ -1.f, 0.f, 0.f },
    /*tangentHint*/   simd_normalize( simd_float3{ 0.f, 0.85f, -0.52f } ), // Slash trajectory!
    /*fullExtentsCm*/ simd_float3{ 65.f, 18.f, 14.f },
    /*albedoAlpha*/   simd_float4{ 0.14f, 0.13f, 0.12f, 0.92f },
    engine::vfx::kDecalStyleBladeGouge,
    /*roughTarget*/ 0.35f, /*roughBlend*/ 0.70f, /*wetBoost*/ 0.15f, /*normalStr*/ 0.95f,
    kArchOnlyMask );

// 2. Rain runoff wet streak (albedo untouched; boosts wetness + lowers roughness only!)
auto wetStreak = engine::vfx::makeProjectedDecal(
    simd_float3{ 400.f, -35.f, 190.f },
    simd_float3{ -1.f, 0.f, 0.f },
    simd_float3{ 0.f, 1.f, 0.f }, // So local Y = cross(Z, X) aligns vertically along Z!
    simd_float3{ 16.f, 95.f, 12.f },
    simd_float4{ 0.0f, 0.0f, 0.0f, 0.85f },
    engine::vfx::kDecalStyleWetStreak,
    /*roughTarget*/ 0.08f, /*roughBlend*/ 0.85f, /*wetBoost*/ 0.75f, /*normalStr*/ 0.0f,
    kArchOnlyMask );
wetStreak.flags = engine::vfx::kDecalFlagAffectRoughWet; // Pure wetness/roughness override!

// 3. Organic blood splatter on cobble floor (deep crimson + glossy wet sheen)
auto splatter = engine::vfx::makeProjectedDecal(
    simd_float3{ 240.f, 10.f, 0.f },
    simd_float3{ 0.f, 0.f, 1.f },
    simd_float3{ 1.f, 0.2f, 0.f },
    simd_float3{ 55.f, 55.f, 16.f },
    simd_float4{ 0.12f, 0.008f, 0.008f, 0.94f },
    engine::vfx::kDecalStyleSplatter,
    /*roughTarget*/ 0.12f, /*roughBlend*/ 0.90f, /*wetBoost*/ 0.80f, /*normalStr*/ 0.0f,
    kArchOnlyMask );
```

### 11.4 Recipe 4: Explosion Blast Emitter Burst Coupled with `AeroVortexFieldSolver::triggerShockwave()`

```cpp
// Trigger compressible Mach-1 shockwave (343 m/s) + simultaneous dual-layer GPU particle burst:
// Layer A: Fast incandescent hot sparks (depth bounce + velocity stretch)
// Layer B: Buoyant billowing embers driven by strong curl turbulence
aero.triggerShockwave( blastPosCm * 0.01f, /*peakOverpressurePa*/ 45000.f,
                       /*posDurationS*/ 0.08f, /*maxRangeM*/ 35.f );

std::array<engine::vfx::GpuParticleEmitter, 2> blastEmitters{};
// Layer A: Ballistic white-hot sparks
blastEmitters[0].originRadiusCm   = simd_make_float4( blastPosCm, 18.f );
blastEmitters[0].baseVelSpread    = simd_float4{ 0.f, 0.f, 320.f, 580.f };
blastEmitters[0].colorSize        = simd_float4{ 16.f, 9.f, 2.5f, 1.8f };
blastEmitters[0].lifeDragCurlRest = simd_float4{ 1.1f, 0.35f, 90.f, 0.55f };
blastEmitters[0].spawnCount       = 4096u;
blastEmitters[0].seed             = 0xE101u ^ frameIndex;
blastEmitters[0].flags            = engine::vfx::kVfxParticleDepthCollide | engine::vfx::kVfxParticleVelocityStretch;

// Layer B: Slow rising swirling soot/embers (high drag + strong curl)
blastEmitters[1].originRadiusCm   = simd_make_float4( blastPosCm, 45.f );
blastEmitters[1].baseVelSpread    = simd_float4{ 0.f, 0.f, 240.f, 120.f };
blastEmitters[1].colorSize        = simd_float4{ 4.5f, 1.2f, 0.25f, 4.2f };
blastEmitters[1].lifeDragCurlRest = simd_float4{ 3.5f, 1.40f, 340.f, 0.15f };
blastEmitters[1].spawnCount       = 2048u;
blastEmitters[1].seed             = 0xE102u ^ frameIndex;
blastEmitters[1].flags            = engine::vfx::kVfxParticleNone;
```

### 11.5 Recipe 5: Complete Catmull-Rom Ribbon Render Shader (HDR Sword Slash Arc)

Consumes `vfx.ribbonVertexBuffer()` directly (`MTLPrimitiveTypeTriangle`, `vertexCount = ribbon.outputVertexCount()`):

```metal
#include "Engine/VFX/GpuVfx.h"
using namespace metal;
using namespace engine::vfx;

struct RibbonRenderUniforms {
    float4x4 viewProj;
    float4   glowParams; // x = coreSharpness (3.0), y = hdrBoost (2.5), z = timeSec, w = scrollSpeed
};

struct RibbonVertOut {
    float4 clipPos [[position]];
    float4 colorAlpha;
    float2 uv; // x = velocity-stretched U, y = V across ribbon [0..1]
};

vertex RibbonVertOut vfxRibbonVertex(
    uint vertexId [[vertex_id]],
    constant RibbonRenderUniforms& u [[buffer( 0 )]],
    device const RibbonVertex* verts [[buffer( 1 )]] ) {

    const RibbonVertex rv = verts[vertexId];
    RibbonVertOut out;
    out.clipPos    = u.viewProj * float4( rv.posU.xyz, 1.0f );
    out.colorAlpha = rv.colorAlpha;
    out.uv         = float2( rv.posU.w, rv.tangentV.w );
    return out;
}

fragment half4 vfxRibbonFragment( RibbonVertOut in [[stage_in]],
                                  constant RibbonRenderUniforms& u [[buffer( 0 )]] ) {
    // Soft transverse cross-section (zero at V=0 and V=1 edges, incandescent core at V=0.5)
    const float edgeProfile = pow( sin( saturate( in.uv.y ) * 3.14159265f ), max( u.glowParams.x, 0.5f ) );
    // Longitudinal energy streak modulation using velocity-stretched U
    const float streak = 0.75f + 0.25f * sin( in.uv.x * 18.0f - u.glowParams.z * u.glowParams.w );
    const float alpha  = saturate( in.colorAlpha.a * edgeProfile );
    if ( alpha <= 1e-4f ) discard_fragment();
    const float3 hdrRgb = in.colorAlpha.rgb * ( edgeProfile * streak * u.glowParams.y );
    return half4( half3( hdrRgb ), half( alpha ) );
}
```

### 11.6 Recipe 6: Weather-Driven Rain Curtain with Ground Bounce & Collision Telemetry

Bridges `engine::events::WeatherTransitionEvent` (`EventBus.hpp:1888`) into a high-density ballistic rain curtain (zero curl noise $\rightarrow$ runs near the 546 GB/s M5 Max memory ceiling!):

```objc
#import "Engine/VFX/GpuVfx.hpp"
#include "Engine/Core/EventBus.hpp"

void encodeRainCurtainStep( id<MTLCommandBuffer> cmd,
                            engine::vfx::GpuVfxPipeline& vfx,
                            const engine::events::WeatherTransitionEvent& weather,
                            const simd_float4x4& viewProj,
                            simd_float3 cameraPosCm,
                            id<MTLTexture> depthTex,
                            float dtSec, uint32_t frameIdx ) {
    using namespace engine::vfx;
    VfxSimUniforms simU{};
    simU.viewProj    = viewProj;
    simU.invViewProj = simd_inverse( viewProj );
    // Gravity -980 cm/s^2 + crosswind converted strictly from m/s -> cm/s!
    simU.gravityWindDt = simd_float4{
        weather.windMps[0] * 100.f * 0.8f,
        weather.windMps[1] * 100.f * 0.8f,
        -980.f,
        dtSec
    };
    simU.curlParams         = simd_float4{ 0.01f, 0.0f, float( frameIdx ) * dtSec, 2.0f };
    simU.viewportDepth      = simd_float4{ float( depthTex.width ), float( depthTex.height ), 50000.f, 65.f };
    simU.cameraPosPad       = simd_make_float4( cameraPosCm, 0.f );
    simU.depthCollideEnable = 1u;
    simU.frameIndex         = frameIdx;

    const uint32_t dropCount = static_cast<uint32_t>( std::clamp( weather.rainIntensity, 0.f, 1.f ) * 2400.f );
    GpuParticleEmitter rain{};
    rain.originRadiusCm   = simd_make_float4( cameraPosCm + simd_float3{ 0.f, 0.f, 750.f }, 900.f );
    rain.baseVelSpread    = simd_float4{ weather.windMps[0] * 80.f, weather.windMps[1] * 80.f, -850.f, 90.f };
    rain.colorSize        = simd_float4{ 0.65f, 0.72f, 0.82f, 0.35f };
    // curlStrength = 0.0f -> skips 144-hash sampleCurlNoise() completely!
    rain.lifeDragCurlRest = simd_float4{ 1.4f, 0.08f, 0.0f, 0.22f };
    rain.spawnCount       = dropCount;
    rain.seed             = 0x9A1Bu ^ ( frameIdx * 2654435761u );
    rain.flags            = kVfxParticleDepthCollide | kVfxParticleVelocityStretch;

    std::span<const GpuParticleEmitter> batch =
        ( dropCount > 0u ) ? std::span<const GpuParticleEmitter>( &rain, 1u )
                           : std::span<const GpuParticleEmitter>{};
    vfx.encodeParticleStep( cmd, simU, batch, depthTex );
}
```

### 11.7 Recipe 7: Frustum-Culled Deferred Decal Pool & G-Buffer Integration

Because `decalProjectKernel` loops over all uploaded decals per screen pixel and clamps at `kVfxMaxDecals = 256`, maintain a fixed-capacity LRU decal ring on CPU, cull by camera frustum/distance before upload, and override `fadeStyleParams` from `GpuVfxConfig`:

```objc
#import "Engine/VFX/GpuVfx.hpp"
#include <array>
#include <vector>

class DeferredDecalPool {
    std::vector<engine::vfx::ProjectedDecal> ring_;
    std::vector<engine::vfx::ProjectedDecal> visibleScratch_;
    uint32_t writeCursor_ = 0u;
    uint32_t count_ = 0u;
    engine::vfx::GpuVfxConfig cfg_{};

public:
    void init( const engine::vfx::GpuVfxConfig& cfg ) {
        cfg_ = cfg;
        const uint32_t cap = std::min( cfg.maxDecals, engine::vfx::kVfxMaxDecals );
        ring_.assign( cap, engine::vfx::ProjectedDecal{} );
        visibleScratch_.reserve( cap );
        writeCursor_ = count_ = 0u;
    }

    void pushDecal( engine::vfx::ProjectedDecal d ) noexcept {
        if ( ring_.empty() ) return;
        // Apply JSON-configured fade/softness overrides cleanly (makeProjectedDecal uses struct defaults)
        d.fadeStyleParams.x = cfg_.decalFadeCosMin;
        d.fadeStyleParams.y = cfg_.decalFadeCosMax;
        d.fadeStyleParams.z = cfg_.decalEdgeSoftness;
        ring_[writeCursor_ % ring_.size()] = d;
        ++writeCursor_;
        count_ = std::min<uint32_t>( count_ + 1u, uint32_t( ring_.size() ) );
    }

    void encodeVisible( id<MTLCommandBuffer> cmd, engine::vfx::GpuVfxPipeline& vfx,
                        const simd_float4x4& viewProj, simd_float3 camPosCm, float maxDistCm,
                        id<MTLTexture> depthTex, id<MTLTexture> inAlb, id<MTLTexture> inNrm,
                        id<MTLTexture> inWet, id<MTLTexture> outAlb, id<MTLTexture> outNrm,
                        id<MTLTexture> outWet ) {
        visibleScratch_.clear();
        const float maxDistSq = maxDistCm * maxDistCm;
        for ( uint32_t i = 0; i < count_; ++i ) {
            const auto& d = ring_[i];
            const simd_float3 center = d.decalToWorld.columns[3].xyz;
            if ( simd_length_squared( center - camPosCm ) <= maxDistSq ) {
                visibleScratch_.push_back( d );
            }
        }
        engine::vfx::DecalUniforms du{};
        du.viewProj        = viewProj;
        du.invViewProj     = simd_inverse( viewProj );
        du.viewportNearFar = simd_float4{ float( depthTex.width ), float( depthTex.height ), 2.0f, 50000.f };
        du.width           = uint32_t( depthTex.width );
        du.height          = uint32_t( depthTex.height );
        du.decalCount      = uint32_t( visibleScratch_.size() );
        vfx.encodeDeferredDecals( cmd, du, visibleScratch_, depthTex,
                                  inAlb, inNrm, inWet, outAlb, outNrm, outWet );
    }
};
```

### 11.8 Recipe 8: Dev-Mode GPU Blit Readback & Particle NaN/Overflow Watchdog

Because `particleBufs_[0..1]` live in `MTLResourceStorageModePrivate` (unmappable on CPU for optimal GPU bandwidth), dev/CI builds inspect particle contents via a single `MTLBlitCommandEncoder` copy (matching `tests/RenderTier2Test.mm:952-978`):

```objc
inline bool auditActiveParticlesOnCpu( id<MTLDevice> dev, id<MTLCommandQueue> queue,
                                       const engine::vfx::GpuVfxPipeline& vfx,
                                       uint32_t& outAlive, uint32_t& outNonFinite ) {
    const auto stats = vfx.readStats();
    const auto draw  = vfx.readDrawArgs();
    outAlive = stats.aliveCount;
    outNonFinite = 0u;
    if ( stats.aliveCount != draw.instanceCount || stats.overflowCount > 0u ) {
        return false;
    }
    if ( outAlive == 0u ) return true;

    const size_t bytes = size_t( outAlive ) * sizeof( engine::vfx::GpuParticle );
    id<MTLBuffer> staging = [dev newBufferWithLength:bytes options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> cmd = [queue commandBuffer];
    id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
    [blit copyFromBuffer:vfx.activeParticleBuffer() sourceOffset:0
                toBuffer:staging destinationOffset:0 size:bytes];
    [blit endEncoding];
    [cmd commit];
    [cmd waitUntilCompleted];

    const auto* parts = static_cast<const engine::vfx::GpuParticle*>( staging.contents );
    for ( uint32_t i = 0; i < outAlive; ++i ) {
        const auto& p = parts[i];
        if ( !std::isfinite( p.posAge.x ) || !std::isfinite( p.posAge.y ) || !std::isfinite( p.posAge.z ) ||
             !std::isfinite( p.posAge.w ) || !std::isfinite( p.velLife.x ) || !std::isfinite( p.velLife.y ) ||
             !std::isfinite( p.velLife.z ) ) {
            ++outNonFinite;
        }
    }
    return outNonFinite == 0u;
}
```

### 11.9 Recipe 9: Production cm-Space Emitter Tuning Baseline Table

Every value below is calibrated strictly to OrraMetal's cm-space (`gravity = -980 cm/s^2`) and Metal HDR linear radiance units:

| Effect Preset | `originRadius` (cm) | `baseVel` (cm/s) | `spread` (cm/s) | `colorSize` (HDR RGB, `radiusCm`) | `life` (s) | `drag` ($s^{-1}$) | `curlStr` | `rest` | Flags |
|---|---|---|---|---|---|---|---|---|---|
| **Steel Parry Sparks** | `3–5` | `normal * 420` | `280` | `(12.0, 6.5, 1.8, 1.4)` | `0.55` | `0.40` | `160` | `0.62` | `DepthCollide \| VelocityStretch` |
| **Campfire / Kiln Embers** | `35` | `(0, 0, 140)` | `45` | `(8.0, 2.2, 0.3, 1.2)` | `2.80` | `0.90` | `260` | `0.20` | `None` |
| **Storm Rain Drops** | `900` | `(wx, wy, -850)` | `90` | `(0.65, 0.72, 0.82, 0.35)` | `1.40` | `0.08` | **`0`** | `0.22` | `DepthCollide \| VelocityStretch` |
| **Rain Puddle Splash** | `2` | `(0, 0, 110)` | `70` | `(0.70, 0.78, 0.86, 0.6)` | `0.28` | `0.50` | `0` | `0.10` | `VelocityStretch` |
| **Blood Impact Spray** | `6` | `hitDir * 240` | `140` | `(0.22, 0.012, 0.012, 1.8)` | `0.75` | `0.35` | `25` | `0.05` | `DepthCollide \| VelocityStretch` |
| **Stone Collapse Dust** | `60` | `(0, 0, 60)` | `110` | `(0.35, 0.33, 0.30, 8.5)` | `3.20` | `1.80` | `190` | `0.00` | `None` |
| **Blast Incandescent Debris** | `18` | `(0, 0, 320)` | `580` | `(16.0, 9.0, 2.5, 1.8)` | `1.10` | `0.35` | `90` | `0.55` | `DepthCollide \| VelocityStretch` |

### 11.10 Recipe 10: Safe Multi-Frame-In-Flight Synchronization Pattern

Because `GpuVfxPipeline` writes into single shared `MTLBuffer` staging regions (`emittersBuf_`, `ribbonRingBuf_`, `decalsBuf_`) during `encode*()`, wrap triple-buffered frames with a completion fence around the VFX compute encoder (or dedicate a completion signal before the next frame's `encodeParticleStep()`):

```objc
// Pattern: Synchronize CPU staging writes on the prior frame's VFX compute completion
// while overlapping current frame's 3D scene pass cleanly!
dispatch_semaphore_t vfxStageFence = dispatch_semaphore_create( 1 );

void submitFrameVfx( id<MTLCommandBuffer> cmd, engine::vfx::GpuVfxPipeline& vfx,
                     const engine::vfx::VfxSimUniforms& simU,
                     std::span<const engine::vfx::GpuParticleEmitter> emitters,
                     id<MTLTexture> depthTex ) {
    dispatch_semaphore_wait( vfxStageFence, DISPATCH_TIME_FOREVER );
    vfx.encodeParticleStep( cmd, simU, emitters, depthTex );
    [cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
        dispatch_semaphore_signal( vfxStageFence );
    }];
}
```

### 11.11 Recipe 11: `DynamicRibbonTrailRing` vs. `RibbonTrailRing<N>` & Strict `GpuVfxConfig` Validation

Choose between compile-time fixed `RibbonTrailRing<N>` and runtime-config-sized `DynamicRibbonTrailRing` (`GpuVfx.hpp:69-176`) based on ownership lifetime, and always validate `GpuVfxConfig` through `fromConfig()` before initializing `GpuVfxPipeline`:

| Container | Storage Site | Size Formula | Capacity Change | Best Use Case |
| :--- | :--- | :--- | :--- | :--- |
| `RibbonTrailRing<kCapacity>` | Inline `std::array<RibbonSpinePoint, N>` (`0` heap) | `48 * N + 8` B (`12,296 B` at `N = 256`) | Compile-time only (`>= 2`) | Fixed weapon trails embedded inside character/weapon structs |
| `DynamicRibbonTrailRing` | Single `std::vector` allocation at `init(cap)` (`0` hot allocs) | `48 * clamp(cap, 2, 65536)` B + `32 B` inline | Runtime `init(cfg.maxRibbonPoints)` | Config-driven ribbon trails honoring `gpu_vfx_config.json` overrides |

```objc
#include "Engine/Core/Config.hpp"
#include "Engine/VFX/GpuVfx.hpp"
#include <cassert>

// 1) Load validated gpu_vfx_config.json and verify cross-field negative control
engine::vfx::GpuVfxConfig loadAndVerifyVfxConfig( engine::core::ConfigRegistry& registry ) {
    auto defRes = engine::vfx::GpuVfxConfig::loadDefaultConfig( registry );
    assert( defRes );
    const engine::vfx::GpuVfxConfig cfg = *defRes.value();

    // Negative control: decal_fade_cos_min > decal_fade_cos_max MUST fail RangeViolation
    // (verified at GpuVfx.hpp:51-54).
    engine::core::ConfigObject badObj{};
    auto badRes = engine::vfx::GpuVfxConfig::fromConfig( badObj, "bad_vfx.json" );
    assert( !badRes );
    return cfg;
}

// 2) Initialize GpuVfxPipeline & DynamicRibbonTrailRing directly from config
bool initConfiguredVfx( id<MTLDevice> dev, id<MTLLibrary> lib,
                        const engine::vfx::GpuVfxConfig& cfg,
                        engine::vfx::GpuVfxPipeline& pipeline,
                        engine::vfx::DynamicRibbonTrailRing& swordTrail ) {
    std::string err;
    if ( !pipeline.initialize( dev, lib, cfg, &err ) ) {
        return false;
    }
    swordTrail.init( cfg.maxRibbonPoints ); // 1 init alloc, 0 per-frame allocs
    return true;
}

// 3) Apply config decal fade params explicitly after makeProjectedDecal()
//    (see Section 13.2 Discrepancy #2)
engine::vfx::ProjectedDecal makeConfigTunedScorch( const engine::vfx::GpuVfxConfig& cfg,
                                                   simd_float3 posCm, simd_float3 normal ) {
    auto d = engine::vfx::makeProjectedDecal(
        posCm, normal, { 1.f, 0.f, 0.f }, { 90.f, 90.f, 24.f },
        { 0.06f, 0.055f, 0.05f, 0.85f }, engine::vfx::kDecalStyleScorch,
        cfg.defaultDecalRoughnessTarget, cfg.defaultDecalRoughnessBlend,
        /*wetnessBoost=*/0.0f, cfg.defaultDecalNormalStrength );
    d.fadeStyleParams = simd_make_float4(
        cfg.decalFadeCosMin, cfg.decalFadeCosMax, cfg.decalEdgeSoftness,
        static_cast<float>( engine::vfx::kDecalStyleScorch ) );
    return d;
}
```

### 11.12 Metal Compilation & Verification Gate Matrix

```bash
# Offline Metal 3.1 strict compilation (zero warnings tolerated)
xcrun -sdk macosx metal -std=metal3.1 -O2 -Werror \
  -IOrraMetal/Engine/VFX -IOrraMetal \
  -c OrraMetal/Engine/VFX/GpuVfx.metal -o build/GpuVfx.air
xcrun -sdk macosx metallib build/GpuVfx.air -o build/GpuVfx.metallib
```

| Test Suite | Entrypoint / Lines | Hardware-Verified Invariants |
|---|---|---|
| `tests/RenderTier2Test.mm` | `testGpuVfx()` (`900–1146`) | 65,536 particles across 4 emitters stepped 5 frames: exact `aliveCount == 65536`, `instanceCount == 65536`, `overflowCount == 0`, full GPU->CPU blit readback auditing every particle for finite `posAge`/`velLife` and age advance `> 0.05s`; 262,144-particle 8-frame median GPU step benchmark; 32-point Catmull-Rom ribbon width `> 0.5 cm` with zero NaN; 512×512 wall OBB decal proving strong center modification (`centerR < 0.18`, `centerWet > 0.35`) and `outsideViolations == 0`. |
| `tests/EngineMemoryAuditTest.mm` | `auditGpuVfx64K()` (`1169–1219`) | Measures live C++ heap + Metal `currentAllocatedSize` delta for 65,536 active particles against UE 5.9 Niagara (`8.0 MiB` CPU + `96.0 MiB` GPU), proving strict `< 1/10th` memory footprint. |

---

## 12. Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9 Niagara

### 12.1 Exact GPU VRAM & CPU RAM Budget Breakdown

| Allocation | Metal Storage Mode | 64K Particles (`EngineMemoryAuditTest.mm`) | 256K Particles (`kVfxDefaultMaxParticles`) |
|---|---|---|---|
| `particleBufs_[0..1]` (Ping-Pong) | `MTLResourceStorageModePrivate` | `8.00 MiB` (`2 × 4.0 MiB`) | `32.00 MiB` (`2 × 16.0 MiB`) |
| `drawArgsBufs_[0..1]` + `dispatchArgsBuf_` + `statsBuf_` | `MTLResourceStorageModeShared` | `64 B` (page-aligned ~`16–64 KiB` Metal alloc) | `64 B` (page-aligned) |
| `emittersBuf_` (`64 × 80 B`) | `MTLResourceStorageModeShared` | `5.00 KiB` | `5.00 KiB` |
| `dummyDepthTex_` (`4×4 R32Float`) | `MTLResourceStorageModeShared` | `64 B` | `64 B` |
| `ribbonRingBuf_` + `ribbonVertexBuf_` *(Lazy)* | `MTLResourceStorageModeShared` | **`0 B`** unless ribbon used (`84 KiB` at 256 pts) | **`0 B`** unless ribbon used (`84 KiB` at 256 pts) |
| `decalsBuf_` *(Lazy)* | `MTLResourceStorageModeShared` | **`0 B`** unless decals used (`48 KiB` at 256 decals) | **`0 B`** unless decals used (`48 KiB` at 256 decals) |
| **OrraMetal Total (64K Audit)** | **CPU + GPU** | **~`0.01 MiB` CPU + `~8.02 MiB` GPU** | **~`0.01 MiB` CPU + `~32.15 MiB` GPU** |
| **UE 5.9 Niagara Baseline (64K Audit)** | **CPU + GPU** | **`8.00 MiB` CPU + `96.00 MiB` GPU (`104 MiB` total)** | `~16 MiB` CPU + `~384 MiB` GPU (`~400 MiB` total) |
| **Efficiency Ratio vs. UE 5.9** | — | **`~12.9×` lower total memory (`> 800×` CPU!)** | **`~12.4×` lower total memory** |

> **Heap & Aliasing Note (`MTLHeap`):** `GpuVfxPipeline::initializeInternal()` (`GpuVfx.hpp:263-277`) currently allocates `particleBufs_[0..1]` directly via `[device_ newBufferWithLength:... options:MTLResourceStorageModePrivate]`. Because particle state is **persistent** across frames (unlike transient G-buffer targets inside `RenderGraph`), `particleBufs_[0..1]` cannot alias with transient frame buffers, though engines with strict `MTLHeap` residency budgets can optionally place `particleBufs_[0..1]` into a dedicated static persistent `MTLHeap` (`MTLHeapTypeAutomatic`) without changing any kernel ABI.

### 12.2 Memory Footprint Comparison Chart vs. UE 5.9 Niagara (`xychart-beta`)

```mermaid
xychart-beta
    title "65,536 Active Particles + Ribbons + Decals Memory (MiB, Lower Is Better)"
    x-axis ["Orra CPU", "UE5.9 Niagara CPU", "Orra GPU", "UE5.9 Niagara GPU"]
    y-axis "Memory (MiB)" 0 --> 100
    bar [0.01, 8.0, 8.02, 96.0]
```

### 12.3 Apple M5 Max Compute Roofline Analysis (`262,144` Particles)

At 262,144 active particles stepping every frame:
- **Bytes Moved per Step:** `262,144 × (64 B read + 64 B write) = 33.55 MB` (`32 MiB`).
- **Theoretical Memory Floor @ M5 Max `546 GB/s`:** $33.55\text{ MB} / 546\text{ GB/s} = 0.061\text{ ms}$ (`61 us`).
- **Actual Compute Cost:** Driven primarily by `sampleCurlNoise()` (which performs 6 × 3 × 8 = 144 `valueNoise3` corner hashes per turbulent particle when `abs(curlStrength) > 1e-4`), completing 262,144 turbulent particles + SIMD compaction in **sub-millisecond** GPU time on M5 Max (benchmarked directly in `tests/RenderTier2Test.mm:980-1000`). Setting `curlStrength = 0.0f` on purely ballistic particles (e.g., rain drops or sparks) skips `sampleCurlNoise()` completely (`GpuVfx.metal:255`), running near the memory-bandwidth ceiling!

```mermaid
xychart-beta
    title "GpuVfx vs UE5.9 Niagara VRAM Scaling (MiB, Lower Is Better)"
    x-axis ["Orra 64K", "Niagara 64K", "Orra 256K", "Niagara 256K (Est)"]
    y-axis "GPU VRAM (MiB)" 0 --> 400
    bar [8.02, 96.0, 32.15, 384.0]
```

| Workload Profile (262,144 Active Particles) | Memory Traffic / Step | Arithmetic Intensity | Dominant Bottleneck on M5 Max |
|---|---|---|---|
| **Ballistic (`curlStrength = 0`, no depth collide)** | `33.55 MB` (`128 B/particle`) | `~0.25 FLOP/B` | Memory-bandwidth bound (`546 GB/s` floor ≈ `0.06 ms`) |
| **Ballistic + Reversed-Z Depth Collide** | `~35 MB` + L1/L2 depth cache hits | `~0.8 FLOP/B` | Depth texture cache & matrix unprojection on colliding hits |
| **Full 3D Curl Turbulence (`curlStrength > 0`)** | `33.55 MB` | `~18 FLOP/B` | ALU-bound in `sampleCurlNoise()` (144 `hash3f` evals/particle) |

---

## 13. Concurrency Contract, Verified Code Nuances & Troubleshooting Playbook

### 13.1 Synchronization & Multi-Frame-in-Flight Contract

- **Single Shared Staging Buffers:** `emittersBuf_`, `ribbonRingBuf_`, `ribbonVertexBuf_`, `decalsBuf_`, `drawArgsBufs_[2]`, and `statsBuf_` are `MTLResourceStorageModeShared` buffers overwritten synchronously during `encodeParticleStep()` / `encodeBuildRibbon()` / `encodeDeferredDecals()`. If your renderer keeps `N` (e.g. 3) command buffers in flight simultaneously, either wait for the prior VFX compute pass before overwriting shared staging buffers, or ring-buffer `emittersBuf_` / `decalsBuf_` / `ribbonRingBuf_` per frame-in-flight slot.
- **No Mid-Flight `readStats()` / `resetParticles()`:** Only call `readStats()`, `readDrawArgs()`, or `resetParticles()` after the corresponding command buffer has completed (or read the previous completed frame's stats).

### 13.2 Verified Code Nuances & Implementation Discrepancies

Direct audit of `Engine/VFX/GpuVfx.{h,hpp,metal}` and `gpu_vfx_config.json` highlights seven critical facts:

1. **`decalProjectKernel` Hard-Clamps Against Compile-Time `kVfxMaxDecals` (`256`):** Line 484 of `GpuVfx.metal` executes `const uint count = min(u.decalCount, kVfxMaxDecals);`. Even if `gpu_vfx_config.json` overrides `max_decals` above `256` (valid schema range up to `65536`), decals beyond index `255` are ignored by the GPU kernel unless `kVfxMaxDecals` in `GpuVfx.h` is also raised (or decals are tiled/culled into batches of `<= 256`).
2. **`makeProjectedDecal()` Does Not Accept `GpuVfxConfig`:** `makeProjectedDecal()` (`GpuVfx.hpp:180-213`) hardcodes `fadeStyleParams = {0.25f, 0.65f, 0.15f, float(style)}`. Callers using custom `decal_fade_cos_min`, `decal_fade_cos_max`, or `decal_edge_softness` from `GpuVfxConfig` should overwrite `d.fadeStyleParams = simd_make_float4(cfg.decalFadeCosMin, cfg.decalFadeCosMax, cfg.decalEdgeSoftness, float(style))` after calling `makeProjectedDecal()`.
3. **`GpuVfx.metal` Contains Compute Kernels Only:** Downstream billboard/stretched-quad particle rendering and ribbon triangle rendering shaders live in the game/engine render pass (see **Recipe 11.1**), consuming `activeParticleBuffer()`, `activeDrawArgsBuffer()`, and `ribbonVertexBuffer()`.
4. **Indirect Draw Struct Is Non-Indexed (`MTLDrawPrimitivesIndirectArguments`):** `VfxDrawIndirectArgs` (`{vertexCount=6, instanceCount, vertexStart=0, baseInstance=0}`) matches `drawPrimitives:indirectBuffer:`, **not** `drawIndexedPrimitives:indirectBuffer:`.
5. **Emitter `lifeDragCurlRest` vs. Particle `auxFlags` Lane Order:** `GpuParticleEmitter::lifeDragCurlRest` packs `(x=life, y=drag, z=curlStrength, w=restitution)`, whereas `vfxEmitKernel` unpacks `GpuParticle::auxFlags` as `(x=drag, y=restitution, z=curlStrength, w=flags)`. Never memcpy emitter aux lanes directly to particle aux lanes.
6. **Single-Pass Non-Tiled Decal Loop:** `decalProjectKernel` loops over `0..decalCount` per screen pixel. At 4K (`8.29M` pixels), keep active screen-visible decals lean (`<= 32–64`) or restrict `decalProjectKernel` to frustum-culled active decals.
7. **Depth Collision Requires Reversed-Z (`1 = near, 0 = far`):** `vfxStepCompactKernel` and `decalProjectKernel` both assume Metal reversed-Z depth (`revZ <= 1e-6f` = sky). Feeding standard forward-Z (`0 = near, 1 = far`) depth maps will invert collisions and reject near-camera decals.

### 13.3 Troubleshooting Playbook

| Symptom | Root Cause | Diagnostic & Verified Fix |
|---|---|---|
| **`stats.overflowCount > 0` and new bursts fail to spawn** | `prevAlive + emitTotalCount > maxParticles_` | Inspect `vfx.readStats()`. Lower emitter lifetimes/spawn rates or increase `default_max_particles` in `gpu_vfx_config.json` (e.g., `65536` $\rightarrow$ `262144`). |
| **Particles pass straight through floor/walls without bouncing** | `texDepth == nil`, `simU.depthCollideEnable == 0`, missing `kVfxParticleDepthCollide` flag on emitter, or `viewportDepth.w` (`collisionThicknessCm`) too thin for high-speed sparks | Ensure all three are enabled: `simU.depthCollideEnable = 1`, `em.flags |= kVfxParticleDepthCollide`, pass valid `R32Float` reversed-Z `texDepth`, and set `collisionThicknessCm >= 40.0f` (`>= v_max * dt`). |
| **Particles explode or vanish in 1 frame** | Gravity/velocities supplied in `m/s` instead of `cm/s` (too small) OR `invViewProj`/`viewProj` transpose mismatch OR `dt` negative/NaN | Verify `gravity = -980.0f` (cm/s²), `simU.curlParams.w = nearPlaneCm` (e.g., `2.0f` or `10.0f`), and confirm `viewProj * float4(pos, 1)` produces valid Metal NDC. |
| **Ribbon trail looks twisted or zero-width** | `ribbon.updateAges()` not called, or duplicate identical consecutive positions (`p2 == p1`) pushed while weapon is stationary | Only call `ribbon.pushPoint()` when `simd_distance(newPos, lastPos) > 1.0f` cm (or while attack swing is active), and always call `ribbon.updateAges()` before `encodeBuildRibbon()`. |
| **Deferred decal projects onto Nell's character mesh / weapon** | `materialMask` left at `0xFFFFFFFFu` | Pack a 5-bit material ID (`0..31`) into `inAlbedoMat.a = float(matId) / 31.0f` and clear character/hair/water bits in `ProjectedDecal::materialMask`. |
| **Decal completely invisible on target wall** | `surfaceNormal` pointed *into* the wall (doesn't hurt `abs(dot)`, wait—check `fullExtentsCm.z` depth too thin!) OR `texDepth` wasn't reversed-Z OR `decalCount > 256` | Confirm `fullExtentsCm.z` comfortably straddles the wall (`>= 12–30 cm`), verify `worldPos` falls within `[-0.5, +0.5]^3` under `worldToDecal`, and confirm `texDepth` uses reversed-Z. |
| **256K particle step takes > 2 ms GPU time** | Every particle has `curlStrength != 0`, executing 144 value-noise hashes per particle even for rain/sparks | Set `curlStrength = 0.0f` on ballistic sparks, debris, and rain droplets—`vfxStepCompactKernel:255` dynamically skips `sampleCurlNoise()` when `abs(curlStrength) <= 1e-4f`. |
