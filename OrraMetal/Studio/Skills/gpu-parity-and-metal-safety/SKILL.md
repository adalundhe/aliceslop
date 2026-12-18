---
name: gpu-parity-and-metal-safety
description: "Use when writing dual C++20/Metal 3.1 compute shaders, guaranteeing CPU/GPU bit-exact or ULP-bounded parity, trapping in-shader NaNs/Infs, or managing Metal staging, VRAM budgets, dual-queue sync, and bindless slots. Covers OrraSharedMath.h, OrraGpuDiagnosticBuffer, OrraParityHarness, OrraGpuStagingArena, OrraBudgetedGpuAllocator, OrraDualQueueSyncScope, and OrraSafeBindlessPool."
---

# GPU parity and Metal 3.1 safety primitives

OrraMetal enforces CPU/GPU numerical parity and Metal memory safety through shared dual-mode headers (`OrraMetal/Engine/Render/Diagnostics/OrraSharedMath.h` and `OrraGpuParityAndSafetyKit.metal`, namespace `engine::render::diag`) and four Metal 3.1 host safety primitives.

## 1. Dual-mode math (`OrraSharedMath.h`)

`OrraSharedMath.h` compiles cleanly under pure C++20 (`-std=c++20 -Wall -Wextra -Werror`), Objective-C++, and Metal 3.1 (`-std=metal3.1 -Wall -Werror`) so CPU reference solvers and Metal kernels execute identical formulas:

| Primitive | What it guarantees |
|---|---|
| `orraEdgeFuncCanonical2D(a, b, p)` | Canonicalizes undirected edge `(a, b)` lexicographically before `metal::precise::fma` / `std::fma` and negates on swap, making shared triangle diagonals sign-antisymmetric and crack-free under FMA contraction |
| `orraPreciseFma`, `orraPreciseDivide`, `orraPreciseSin/Cos/Exp/Log/Sqrt/Acos/Atan2/Pow` | Portable `metal::precise::*` <-> `std::*` wrappers with domain guards (`exp` clamped to `[-80, 80]`, `log` floored at `1e-30`, `acos` clamped to `[-1, 1]`, `atan2(0, 0) == 0`) |
| `orraBuildOrthonormalBasis(n, outT, outB)` | Branch-free Duff et al. (JCGT 2017) Pixar ONB using `copysign(1.0f, n.z)` — identical tangent frames on CPU and GPU |
| `orraIsFiniteFloat(x)`, `orraClampPreserveNan(x, lo, hi)` | IEEE-754 bit-level finiteness test (`(bits & 0x7F800000u) != 0x7F800000u`) immune to `-ffast-math` optimization, plus NaN-preserving clamp |
| 64-bit carry-propagating atomic add | Lock-free 64-bit accumulation over two `atomic_uint` words (`lo` / `hi`) with carry propagation for Metal 3.1 kernels without native 64-bit float/uint atomics |

Avoid C++17 nested namespaces (`namespace a::b`) inside `.h` files shared with Metal 3.1 — use nested `namespace a { namespace b { ... } }` blocks (checked by `FeatureShaderGraph`'s tri-mode header hygiene pass).

## 2. In-shader NaN/Inf traps (`OrraGpuDiagnosticBuffer`)

Bind the lock-free diagnostic ring buffer (`GpuDiagRingHeader`, 32 bytes; `GpuDiagEvent`, 48 bytes) to compute and fragment stages to catch silent GPU corruption on the exact thread that produces it:

- Record thread ID (`uint3`), pass/kernel tag, check ID, and offending float/uint payload whenever a shader encounters `NaN`, `Inf`, out-of-range index, or failed invariant.
- Read back the ring on the host after command-buffer completion and fail loudly in tests or attach the trap record directly to a `.orrarepro` Time-Travel Repro Capsule (`kReproFlagHasGpuTrap`).

## 3. 100%-element CPU vs. GPU verification (`OrraParityHarness`)

Never spot-check a handful of pixels or rely on averages when verifying a GPU port. Use `OrraParityHarness` to compare **100% of output elements** between the pure-C++20 reference and the live Metal 3.1 kernel:

- Checks every element for finiteness (zero `NaN`/`Inf`), absolute error, relative error, and ULP distance.
- Reports worst-element index, coordinates, CPU value, GPU value, and histogram of deltas so FMA divergence, wrong buffer strides, or uninitialized tail threads fail immediately.

## 4. The 4 Metal 3.1 safety primitives

Use these four host primitives instead of ad-hoc `newBufferWithLength:` calls or raw `MTLSharedEvent` / bindless indices:

| Primitive | Purpose |
|---|---|
| `OrraGpuStagingArena` | Frame-ringed `MTLResourceStorageModeShared` bump allocator for CPU->GPU staging uploads; zero steady-state `newBuffer` calls and automatic frame-slot recycling |
| `OrraBudgetedGpuAllocator` | Enforces explicit per-domain VRAM ceilings (loaded from mirrored JSON config, never hard-coded policy limits) over `MTLHeap` / `MTLBuffer` / `MTLTexture`, feeding live counts to `MemoryAndVramLeakProfiler` |
| `OrraDualQueueSyncScope` | RAII `MTLSharedEvent` signal/wait guard coordinating Graphics and Async-Compute queues so cross-queue hazards and deadlocks cannot be forgotten on early returns |
| `OrraSafeBindlessPool` | Generational slot table for bindless buffers, textures, samplers, and TLAS handles; prevents use-after-free, double-free, and out-of-bounds descriptor indexing |

## Checklist before shipping any Metal shader

1. Compile every `.metal` file with `-std=metal3.1 -Wall -Werror` (zero warnings).
2. Share POD structs in a tri-mode `.h` header with `static_assert(sizeof(...) == ...)` and `alignas(16)` matching Metal alignment.
3. Run `OrraParityHarness` over 100% of elements and verify `OrraGpuDiagnosticBuffer` recorded zero traps.
4. Confirm zero steady-state heap or `MTLBuffer` allocations inside the frame loop.
