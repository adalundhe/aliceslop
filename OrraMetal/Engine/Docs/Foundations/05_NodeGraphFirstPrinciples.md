# Chapter 5: NodeGraph First Principles — Visual Scripting Without VM Overhead

> **Reading Time:** ~20 minutes  
> **Audience:** Technical artists, animation/audio/shader programmers, gameplay engineers, and AI designers  
> **What You Will Learn:** Why OrraMetal's `Engine/Graph/` rejects bytecode VMs and compiles visual node graphs **Ahead-of-Time (AOT)** into scalar C++20, 8-wide ARM64 NEON SoA, forward-mode automatic differentiation (`Dual`/`Dual3`), Metal `.metal` shaders, and macOS live hot-reloading `.dylib`s; how `Blend<N>`, exact matrix-exponential `Spring<T>`/`SpringBank<N>`, and 6-gate `TypedGraphReloader` work; how to build and hot-reload your first NodeGraph without snapping live spring velocity; and how NodeGraphs plug directly into stack-only HTN AI plans and `Entity::dispatch()`.  
> **Primary Files Referenced:** `Engine/Graph/Program.hpp`, `Engine/Graph/Blend.hpp`, `Engine/Graph/Spring.hpp`, `Engine/Graph/HotReload.hpp`, `Engine/Graph/compile.py`, `Engine/Graph/studio.py`, `Engine/Graph/preview.py`, `Engine/Graph/editor/index.html`, `Game/Graphs/FibreProfile.json`, `Game/Graphs/Generated/FibreProfile.hpp`, `Game/AI/Domains/OrraEncounter.htn.json`, `Game/AI/EncounterBridge.hpp`

---

## Table of Contents

1. [Why This Exists: Visual Authoring Without Paying a VM Tax](#1-why-this-exists-visual-scripting-without-paying-a-vm-tax)
2. [The Plain-English Mental Model: Visual Circuit Diagrams That Print Real Silicon](#2-the-plain-english-mental-model-visual-circuit-diagrams-that-print-real-silicon)
3. [The Complete AOT Compilation Pipeline (JSON -> ASG -> SSA IR -> Native C++/NEON/Metal/Dylib)](#3-the-complete-aot-compilation-pipeline-json---asg---ssa-ir---native-cneonmetaldylib)
4. [Inside a Real Compiled Graph: `FibreProfile.json` -> `FibreProfile.hpp`](#4-inside-a-real-compiled-graph-fibreprofilejson---fibreprofilehpp)
5. [Anatomy of a NodeGraph JSON Specification (`compile.py` Schema)](#5-anatomy-of-a-nodegraph-json-specification-compilepy-schema)
6. [The Four Zero-Overhead Runtime Primitives (`Program`, `Blend`, `Spring`/`Dual`, `HotReload`)](#6-the-four-zero-overhead-runtime-primitives-program-blend-springdual-hotreload)
7. [Live `.dylib` Hot-Reload & State-Preserving Migration State Machine](#7-live-dylib-hot-reload--state-preserving-migration-state-machine)
8. [Interactive Authoring in Graph Studio (`studio.py` & `preview.py`)](#8-interactive-authoring-in-graph-studio-studiopy--previewpy)
9. [Hands-On Tutorial: Build, Compile & Hot-Reload Your First NodeGraph](#9-hands-on-tutorial-build-compile--hot-reload-your-first-nodegraph)
10. [Bridging NodeGraphs, Stack-Only HTN AI Plans & `Entity::dispatch()`](#10-bridging-nodegraphs-stack-only-htn-ai-plans--entitydispatch)
11. [Decision Tree: NodeGraph vs. Native C++20 vs. HTN AI Planner](#11-decision-tree-nodegraph-vs-native-c20-vs-htn-ai-planner)
12. [What NOT to Do: Six NodeGraph & Visual-Scripting Anti-Patterns](#12-what-not-to-do-six-nodegraph--visual-scripting-anti-patterns)
13. [Where to Go Next](#13-where-to-go-next)

---

## 1. Why This Exists: Visual Scripting Without Paying a VM Tax

Every studio faces the same painful trade-off:
- **Hardcoded C++ formulas** run at peak hardware speed, but every curve tweak, spring damping adjustment, hair-fibre scatter change, or audio chime response requires a programmer, a rebuild, and a restart.
- **Traditional visual scripting (Blueprints, Bolt, Lua/bytecode VMs)** lets technical artists iterate fast, but evaluates graphs through a runtime interpreter: heap-allocated node objects, pointer-chasing wire tables, per-node virtual function dispatch, thunking overhead, and zero SIMD vectorization — often **`10x` to `100x` slower** than native C++! Worse, shipping games end up with a "rewrite the hot Blueprints in C++" crunch phase every milestone.

OrraMetal refuses that trade-off completely:

> **In OrraMetal, a NodeGraph is NOT interpreted at runtime. There is NO virtual machine, NO bytecode interpreter, NO heap-allocated node objects, and NO wire-walking loop. Every visual graph compiles Ahead-of-Time (AOT) straight into idiomatic C++20, 8-wide ARM64 NEON SIMD, Forward-Mode Automatic Differentiation, and Metal GPU shaders — while still supporting instant live `.dylib` hot-reloading in development!**

Designers get live visual sliders, real-time wire inspection, and sub-second hot reload while artists iterate; the shipping binary runs **pure, inlined ARM64 machine code with zero graph runtime overhead**.

---

## 2. The Plain-English Mental Model: Visual Circuit Diagrams That Print Real Silicon

Think of the difference between a **breadboard simulator** and a **fast PCB fabrication press**:

- A **VM visual script** simulates a circuit board in software one wire at a time every frame: *"Look up wire #14 in a hash map -> box float -> call virtual node `Add` -> allocate output -> follow wire #15..."*
- **OrraMetal's `Engine/Graph/`** takes your visual circuit diagram (`*.json`), runs a real optimizing compiler (`Engine/Graph/compile.py`) that folds constants, merges multiply-adds into hardware `FMA` instructions, and strips dead wires, then **stamps out a real native C++20 / NEON / Metal function**:
  - **During Development (Live Iteration):** `compile.py --dylib` stamps out a tiny versioned `.dylib` in a fraction of a second. `TypedGraphReloader` verifies 6 ABI safety checks (`magic`, `version`, `UUID`, `schemaHash`, struct byte sizes, and spring/blend state migration) and atomically swaps the live function pointer — **while keeping running animation springs and blends smooth with zero visual snap!**
  - **In Shipping Builds:** You link the generated `.hpp` / `.metal` directly. `clang++ -O3` inlines the entire graph directly into your simulation or shader loop with **zero indirection**!

| Axis | Traditional Blueprint / Bytecode VM | OrraMetal `Engine/Graph/` AOT Compiler |
|---|---|---|
| **Runtime execution** | Bytecode loop + virtual thunks + heap graph objects | Inlined native C++20 / 8-wide ARM64 NEON / Metal shader |
| **Throughput on M5 Max** | ~`200–2,000 ns` per evaluation (scalar only) | **Sub-nanosecond** scalar (`~2–8 ns`), **`8-wide NEON SoA`** batch with inline transcendentals (`exp`/`log`/`sin`/`cos`/`pow`) |
| **Live wire debugging** | Slows down shipping runtime or requires debug VM | `if constexpr (Inspect)` generates `inspect(in, trace)` parity with **`0` overhead** in `evaluate(in)`! |
| **Live artist iteration** | Fast via VM, slow at runtime | Fast via macOS `.dylib` hot-reload (`TypedGraphReloader`), full native speed even during dev! |
| **Stateful springs/blends** | Frame-rate dependent Euler hacks; resets on reload | Analytical matrix-exponential `Spring` (`springMatrixExp`), bitmask `Blend<N>`, and **zero-snap `StateSnapshot` migration** on hot-reload! |
| **Analytical gradients** | Finite-difference hacks (noisy, 2x–4x evals) | Free compiler-emitted `evaluateDual(DualInputs)` via `Dual<float>` / `Dual3`! |

---

## 3. The Complete AOT Compilation Pipeline (JSON -> ASG -> SSA IR -> Native C++/NEON/Metal/Dylib)

Trace every stage from dragging a node in Graph Studio to executing instructions on Apple M5 Max:

```mermaid
flowchart LR
    Studio["Graph Studio UI\n(studio.py + editor/studio.js)"] --> JSON["Canonical Graph JSON\n(Game/Graphs/Name.json)"]
    JSON --> Parse["1. Strict Parser & Validator\n(Schema, Types, Cycles, UUIDv5, schemaHash)"]
    Parse --> ASG["2. ASG -> SSA IR Lowering\n(Explicit typed SSA values)"]

    subgraph Opt["3. Four-Pass SSA Optimizer (compile.py)"]
        direction TB
        P1["Pass 1: Constant Folding"] --> P2["Pass 2: Algebraic Simplify\n(1/c -> *rcp, mix_const, smoothstep_const)"]
        P2 --> P3["Pass 3: CSE + Shared-Divisor Rcp CSE\n+ FMA / FMS / FNMA Fusion"]
        P3 --> P4["Pass 4: Split Liveness DCE\n(Separate eval / event / inspect sets)"]
    end

    ASG --> P1
    P4 --> Codegen["4. Multi-Target Code Generator"]

    Codegen --> Scalar["Scalar C++20 (.hpp)\nevaluate() / inspect() / asEffect()"]
    Codegen --> NEON["ARM64 NEON SIMD (.hpp)\nevaluateBatch() AoS + 8-wide SoA"]
    Codegen --> AD["Forward-Mode AD (.hpp)\nDual / Dual3 -> evaluateDual()"]
    Codegen --> Ev["Event Emitter (.hpp)\nemitEvents() / asEventEffect()"]
    Codegen --> Metal["Metal GPU Shader (.metal)\n(auto shader/lighting/vfx or gpu:true)"]
    Codegen --> Dylib["Live Dev Hot-Reload (.dylib)\n(--dylib C ABI + 6-gate verify)"]

    Scalar --> Ship["Shipping Binary\n(Static link, 0 VM overhead!)"]
    Dylib --> Live["TypedGraphReloader\n(Atomic fn swap + StateSnapshot)"]
```

Look closely at **Pass 4 (Split Liveness DCE)**:
- When `FMA` fusion merges `mul(a, b)` followed by `add(tmp, c)` into `std::fmaf(a, b, c)`, the intermediate wire `tmp` is **dead for `evaluate()`** — so Pass 4 removes it completely from release execution!
- However, Graph Studio's wire inspector (`inspect(in, trace)`) still wants to display `tmp`'s value on screen! So `compile.py` computes **separate liveness sets** (`eval`, `event`, and `trace`) and emits the pruned intermediates strictly inside `if constexpr (Inspect)` — giving artists 100% live wire visibility at **0 nanoseconds of release cost**!

---

## 4. Inside a Real Compiled Graph: `FibreProfile.json` -> `FibreProfile.hpp`

Let's inspect real live disk output straight from `OrraMetal/Game/Graphs/Generated/FibreProfile.hpp` (compiled from `FibreProfile.json`, a 40-node hair-fibre scatter profile in the `"shader"` domain):

```text
BEFORE OPTIMIZATION (Authored JSON Nodes in FibreProfile.json):
  below   = sub(pixelsPerMm, 0.5)
  scaled  = div(below, 2.1)            <-- expensive float divide!
  phase   = clamp(scaled, 0.0, 1.0)
  six     = mul(phase, 6.0)
  slope   = add(six, -15.0)            <-- separate mul + add!
  turn    = mul(slope, phase)
  curve   = add(turn, 10.0)            <-- separate mul + add!

AFTER compile.py 4-PASS SSA OPTIMIZER (Real lines 75-115 of FibreProfile.hpp):
  const float v_below  = (source.pixelsPerMm - 0.5f);
  const float v_scaled = (v_below * 0.476190507f);             // Pass 2: /2.1 -> *rcp!
  const float v_phase  = std::fmin(std::fmax(v_scaled, 0.0f), 1.0f);
  const float v_slope  = std::fmaf(v_phase, 6.0f, -15.0f);     // Pass 3: FMA fusion!
  const float v_curve  = std::fmaf(v_slope, v_phase, 10.0f);   // Pass 3: FMA fusion!
  ...
  if constexpr (Inspect) {                                     // Pass 4: ONLY in inspect()!
      const float v_six  = (v_phase * 6.0f);
      const float v_turn = (v_slope * v_phase);
      trace->six = v_six;
      trace->turn = v_turn;
  }
```

### Important Namespace Distinction (Read Once, Remember Forever!)

Notice the deliberate namespace boundary between engine runtime primitives and generated game graphs:
- **Reusable Engine Runtime Primitives (`Engine/Graph/*.hpp`):** Live in **`namespace engine::graph`** (`engine::graph::Program`, `engine::graph::Playback<S>`, `engine::graph::Blend<N>`, `engine::graph::Spring<T>`, `engine::graph::SpringBank<N>`, `engine::graph::TypedGraphReloader`, `engine::graph::Dual<float>`).
- **Generated Graph Headers (`compile.py` output, e.g., `Game/Graphs/Generated/FibreProfile.hpp`):** Emit into **`namespace orra::graph::<GraphName>`**, containing:
  - `inline constexpr ::engine::core::Resource<::engine::graph::Program> resource` (permanent `Uuid` + `Program{ name, domain, inputs, nodes, outputs, states }`)
  - `inline constexpr uint64_t schemaHash` (64-bit structural ABI fingerprint)
  - `Inputs`, `Outputs`, `Trace`, optional `State` (when `states` or `springs` are declared)
  - `evaluate(...)`, `inspect(...)`, `asEffect(...)`
  - `evaluateBatch(...)` (4/8-wide NEON AoS) and `InputsSoA` / `OutputsSoA` / `evaluateBatchSoA(...)` (8-wide NEON SoA with inline ARM64 NEON transcendentals!)
  - `DualInputs` / `DualOutputs` / `evaluateDual(...)` (forward-mode automatic differentiation)
  - `emitEvents(...)` / `asEventEffect(...)` (when `"events"` are declared)

---

## 5. Anatomy of a NodeGraph JSON Specification (`compile.py` Schema)

Every authored NodeGraph is a strict, deterministic JSON document (`Game/Graphs/<Name>.json`) validated exhaustively by `Engine/Graph/compile.py`:

| Top-Level Key | Requirement & Limits | Purpose |
|---|---|---|
| `"version"` | Must equal `1` | Schema lock |
| `"name"` | Capitalized identifier matching `<Name>.json` | Becomes `namespace orra::graph::<Name>` |
| `"uuid"` | Optional canonical UUID string | Auto-derived deterministically via UUIDv5 if omitted; duplicate UUIDs across graphs fail build! |
| `"domain"` | One of 11 valid `DOMAINS` | Auto-GPU: `"shader"`, `"lighting"`, `"vfx"`. GPU opt-in (`"gpu": true`): `"placement"`, `"environment"`, `"physics"`, `"ai"`. CPU-only: `"gameplay"`, `"animation"`, `"audio"`, `"combat"` |
| `"gpu"` | Optional `bool` | Enables `.metal` codegen on opt-in domains (`placement`, `environment`, `physics`, `ai`) |
| `"inputs"` | JSON **object** (`{ "name": "type", ... }`, `<= 128` ports) | Supported types: **`float`**, **`float3`**, **`uint`**, **`bool`** |
| `"states"` | Optional `Blend` array (`<= 64`: `{ "id", "enter", "exit", "initial"? }`) | Generates `State` holding `engine::graph::Blend<N>`; referenced directly by `"id"` inside node `"args"`! |
| `"springs"` | Optional `SpringBank` array (`<= 64`: `{ "id", "omega", "zeta", "initial"? }`) | Generates `State` holding `engine::graph::SpringBank<N>` + `exportSnapshot()`/`importSnapshot()`; every spring exposes a `float` port referenced directly by `"id"` inside node `"args"`! (CPU graphs only: GPU graphs pass explicit weights.) |
| `"nodes"` | Acyclic list of typed SSA ops (`{ "id", "op", "args": [...] }`, **36 `OPS`**) | See exact operator table below! |
| `"outputs"` | JSON **object** (`{ "portName": "nodeOrInputId", ... }`, `1..128` ports) | Becomes `struct Outputs` |
| `"events"` | Optional typed event array (`<= 32` across 5 `EVENT_SCHEMAS`) | Supports `HtnAlertEvent`, `CombatImpactEvent`, `FootstepContactEvent`, `WeatherTransitionEvent`, `CheckpointDirtyEvent`; emits `emitEvents()` + `asEventEffect()`! |

### 5.1 Complete Operator & Event Schema Reference (`Engine/Graph/compile.py`)

Every single one of the **36 built-in SSA operators** lowers cleanly to scalar C++20, 8-wide ARM64 NEON, forward-mode `Dual`/`Dual3` AD, and Metal Shading Language:

| Arity | Exact Operators (`OPS` in `compile.py:29-33`) | Commutative (CSE Canonicalized) |
|---|---|---|
| **Unary (15)** | `sat`, `abs`, `neg`, `sqrt`, `exp`, `log`, `sin`, `cos`, `not`, `x`, `y`, `z`, `floor`, `ceil`, `round` | — |
| **Binary (16)** | `add`, `sub`, `mul`, `div`, `min`, `max`, `pow`, `dot`, `lt`, `le`, `gt`, `ge`, `eq`, `ne`, `and`, `or` | `add`, `mul`, `min`, `max`, `dot`, `eq`, `ne`, `and`, `or` |
| **Ternary (5)** | `mix`, `clamp`, `smoothstep`, `select`, `vec3` | — |

And here are all **5 validated EventBus schemas** (`EVENT_SCHEMAS`) that a NodeGraph can emit directly with zero C++ glue code:

| Event Schema | Validated Payload Fields | Typical NodeGraph Trigger |
|---|---|---|
| `HtnAlertEvent` | `alertPosCm` (`float3`), `threatLevel` (`float`), `alertKind` (`uint`), `groupId` (`uint`) | Stealth detection threshold crossed in `"ai"` / `"gameplay"` graph |
| `CombatImpactEvent` | `worldPosCm`, `normal`, `impulseNs`, `energyJ`, `materialId`, `parried`, `hitZone` | Weapon arc / parry window graph in `"combat"` domain |
| `FootstepContactEvent` | `worldPosCm`, `normal`, `loadN`, `slipMps`, `surfaceMaterialId`, `footSide`, `wetSurface` | Foot plant curve in `"animation"` / `"audio"` domain |
| `WeatherTransitionEvent` | `rainIntensity`, `windMps`, `airTempC`, `humidity`, `timeOfDayHours`, `lightningFlash`, `stormActive` | Climate curve in `"environment"` domain |
| `CheckpointDirtyEvent` | `reasonFlags` (`uint`), `playerPosCm` (`float3`) | Quest/zone milestone gate in `"gameplay"` domain |

### 5.2 Complete Catalog of Symbols Emitted Inside `namespace orra::graph::<Name>`

| Generated Symbol | Present When | What It Gives You |
|---|---|---|
| `resource` | Always | `constexpr engine::core::Resource<engine::graph::Program>` with permanent `Uuid` & node counts |
| `schemaHash` | Always | `constexpr uint64_t` structural ABI fingerprint checked by `TypedGraphReloader` |
| `Inputs`, `Outputs`, `Trace` | Always | Plain POD structs matching JSON ports and every intermediate node wire |
| `State` | `states` or `springs` present | Owns `Blend<N>` and/or `SpringBank<M>` + `exportSnapshot(StateSnapshot&)` / `importSnapshot(...)` |
| `evaluate(in [, state])` | Always | Release-optimized scalar C++20 (`if constexpr (Inspect == false)`, zero dead wires!) |
| `inspect(in [, state], trace)` | Always | Exact output parity with `evaluate()` + populates all `Trace` wire fields |
| `asEffect(in [, state])` | Always | Wraps evaluation as pure `engine::fx::Effect<Outputs, fx::Never, fx::Unit, ...>` |
| `evaluateBatch(in*, [state,] out*, n)` | Always | Contiguous AoS batch evaluation using 4/8-wide ARM64 NEON vectors |
| `InputsSoA`, `OutputsSoA`, `evaluateBatchSoA(...)` | Always | Peak-throughput **8-wide ARM64 NEON SoA** with inline NEON `exp`/`log`/`sin`/`cos`/`pow`! |
| `DualInputs`, `DualOutputs`, `evaluateDual(...)` | Always | Forward-mode AD (`Dual<float>` `.v` primal & `.d` tangent derivative; `DualInputs::fromPrimal(in)`) |
| `emitEvents(...)`, `asEventEffect(...)` | `events` present | Conditionally publishes typed `EventBus` envelopes when graph predicate fires |
| `<Name>.metal` | `domain in GPU` or `"gpu": true` | Ready-to-compile Metal Shading Language function with identical math & FMA lowering |

```mermaid
xychart-beta
    title "Illustrative Cost per 40-Node Graph Eval (ns -- Lower is Faster!)"
    x-axis ["BytecodeVM", "ScalarCpp", "NEON-AoS", "NEON-SoA-8W"]
    y-axis "Nanoseconds per Evaluation (ns)" 0 --> 350
    bar [320, 8, 2.5, 1.1]
```

Because every graph must be a **finite acyclic DAG (no cycles, no loops, no dynamic allocations)**, `compile.py` guarantees **bounded O(nodes) worst-case execution time** — a rogue artist node can *never* hang a 120 Hz simulation tick!

---

## 6. The Four Zero-Overhead Runtime Primitives (`Program`, `Blend`, `Spring`/`Dual`, `HotReload`)

### 6.1 `Program` & `Playback<S>` (`Engine/Graph/Program.hpp`)

```cpp
namespace engine::graph {
struct Program {
    std::string_view name, domain;
    uint16_t inputs, nodes, outputs, states;
};
template <class S> using Playback = ::engine::core::Instance<Program, S>;
}
```

Recognize that pattern from Chapter 2? Every compiled graph publishes ONE immutable `Resource<Program>` (0 copies across 1,000 actors!), and each stateful actor holds a tiny `Playback<MyGraph::State>` (`Instance<Program, State>`)!

### 6.2 `Blend<N>` (`Engine/Graph/Blend.hpp`) — Zero-Idle Smoothstep Layer Blending

`Blend<N>` (`1 <= N <= 64`) tracks active layer transitions using a single **64-bit `uint64_t pending` bitmask**:
- Construct from `std::array<Blend<N>::Timing, N>` (`{ enter, exit, initial }`), with defaults calibrated from `Engine/Config/Graph/blend_config.json` (`BlendConfig`).
- Retarget any layer with `blend.set(layerIdx, targetWeight)` (`0.f..1.f`).
- Step with `blend.advance(dtSeconds)` — **if `pending == 0`, returns `false` in one branch with ZERO loop iterations!** When layers are moving, it iterates strictly the set bits (`for (uint64_t open = pending; open; open &= open - 1)`) applying smoothstep easing!
- Query weights in O(1) via `blend.weight<I>()` or `blend.weight(i)`, and snapshot/restore cleanly via `visit(...)` and `restore(...)`.

### 6.3 `Spring<T>`, `SpringBank<N>`, `StateSnapshot` & `Dual<T>` (`Engine/Graph/Spring.hpp`)

Naive game springs (`vel += (target - pos) * k * dt; pos += vel * dt;`) explode violently whenever frame rate dips or stiffness (`omega`) rises! `Engine/Graph/Spring.hpp` replaces Euler integration with the **exact closed-form 2x2 matrix exponential (`springMatrixExp(dt, omega, zeta)`)**:

- **Unconditionally stable at ANY `dt`, ANY `omega > 0`, and ALL three damping regimes** (`zeta < 1` underdamped overshoot, `zeta == 1` critically damped fastest no-overshoot settle, `zeta > 1` overdamped).
- **Zero-trig hot path:** `Spring<T>` (`float` or `simd_float3`) caches `SpringCoeffs { p0, p1, v0, v1 }` whenever `(dt, omega, zeta)` stay constant — each `advance(dt)` becomes just **4 multiply-adds**!
- **`SpringBank<N>`:** Manages up to 64 named springs with an `active` bitmask (settled springs sleep at 0 CPU!), supporting `setTarget`, `impulse`, `snap`, `advance`, and **`StateSnapshot` (`kStateSnapshotMagic = 'ORST'`) + `migrateSpringBank(...)`**: when a designer edits a graph, adds a new spring, or reorders springs, `migrateSpringBank` matches every surviving spring **by name hash** and preserves its live `position` and `velocity` with **zero visual pop**!
- **Exact framerate-independent decay helpers:** `expDecay(current, target, ratePerSec, dt)` and `expAttenuate(value, ratePerSec, dt)` (`std::exp(-rate * dt)`).
- **Forward-Mode Automatic Differentiation (`Dual<float>`, `Dual3`, `engine::graph::ad::*`):** Computes exact value AND exact analytical derivative `df/dx` simultaneously in one single pass — powering IK Jacobians, camera focus slopes, and material roughness derivatives with zero finite-difference noise!

#### Choosing `omega` and `zeta` Intuitively (`Engine/Config/Graph/spring_config.json`)

| Regime (`zeta`) | Physical Feel | Example Use in OrraMetal | Defaults (`spring_config.json`) |
|---|---|---|---|
| **Underdamped (`0.3 <= zeta < 1.0`)** | Lively bounce & overshoot | Lantern chain sway, weapon follow-through, bell clapper recoil | — |
| **Critically Damped (`zeta == 1.0`)** | Fastest smooth arrival with **zero overshoot** | Camera boom tracking, UI focus spring, breathing/posture settling | `"default_omega": 12.0`, `"default_zeta": 1.0` |
| **Overdamped (`zeta > 1.0`)** | Heavy, viscous, syrupy approach | Heavy stone door damper, water-logged cloak drag | `"settle_pos_eps": 0.0001`, `"settle_vel_eps": 0.0001` |
| **Pure Exponential (`expDecay`)** | First-order framerate-independent easing (no inertia) | UI opacity, audio gain fade, exposure adaptation | `"default_exp_rate_per_sec": 8.0` |

Because `springMatrixExp(dt, omega, zeta)` computes the exact closed-form analytical solution of `x'' + 2*zeta*omega*x' + omega^2*(x - target) = 0`, stepping `1 x 16.67 ms` produces the **exact same curve** as stepping `2 x 8.33 ms` or `4 x 4.17 ms` — zero frame-rate dependence!

### 6.4 `GraphHotReloader` & `TypedGraphReloader` (`Engine/Graph/HotReload.hpp`)

On macOS, `dlopen("/tmp/MyGraph.dylib", ...)` hits a notorious trap: **`dyld` caches open libraries by path!** If you recompile `/tmp/MyGraph.dylib` in place and call `dlopen` on the same path again, macOS silently hands you the **old code**!

`GraphHotReloader` solves this cleanly for production macOS workflows:
1. Detects edits via fast `mtime` + FNV-1a file content hash (`hasSourceChanged()`).
2. Copies the rebuilt `.dylib` to a **unique versioned staging file** inside `orra_graph_hotreload/` before calling `dlopen()`, defeating macOS's `dyld` path cache completely!
3. Verifies **six strict ABI gates** via `dlsym()` before touching live pointers:
   - Gate 1: `kDylibAbiMagic == 0x4F524744u` (`'ORGD'`)
   - Gate 2: `kDylibAbiVersion == 1u`
   - Gate 3: Exact 16-byte `Uuid` match
   - Gate 4: Exact 64-bit `schemaHash` match (when `requireExactSchema == true`)
   - Gate 5: Exact `sizeof(Inputs)`, `sizeof(Outputs)`, and `sizeof(State)` match
   - Gate 6: Optional live state migration (`exportState` -> `StateSnapshot` -> `importState` into new `.dylib`)
4. Atomically swaps `liveEval_` and `liveEvalBatch_` with `std::memory_order_release` (`liveEval()` reads with `acquire`), pushes the superseded handle into `retired_` (never unmapping code while a worker thread might still be inside it!), and reclaims safely when you call `purgeRetired()` at a frame barrier!
5. **Zero-crash rollback:** If compilation fails or any of the 6 gates rejects the candidate, `ReloadStatus` reports the exact `ReloadError` (`CompileFailed`, `SchemaMismatch`, `LayoutMismatch`, `StateMigrationFailed`, ...) while **keeping the previous valid `.dylib` running uninterrupted!**

#### Diagnostic Reference: Every `ReloadError` Code (`HotReload.hpp:32-45`)

| `ReloadError` | Meaning | Fast Fix |
|---|---|---|
| `FileMissing` | Watched `.dylib` or `.json` does not exist yet | Run `compile.py <Graph> --dylib <path>` or check `watch()` path |
| `CopyFailed` | Staging directory not writable | Pass a writable `stagingDir` or check `/tmp/orra_graph_hotreload` |
| `DlOpenFailed` | Dynamic linker rejected binary (wrong arch / corrupt file) | Check `clang++` stderr; verify arm64 native target |
| `MissingSymbol` | `.dylib` wasn't built by `compile.py --dylib` | Rebuild using `compile.py <Graph> --dylib <out>` |
| `AbiMagicMismatch` / `AbiVersionMismatch` | Stale `.dylib` compiled with an older engine ABI | Recompile `.dylib` with current `Engine/Graph/compile.py` |
| `UuidMismatch` | Loaded a `.dylib` belonging to a *different* graph! | Check `watch()` path matches the graph bound to this reloader |
| `SchemaMismatch` / `LayoutMismatch` | You added/removed/retyped an `Inputs`/`Outputs`/`State` port! | Structural port edits require regenerating `.hpp` and rebuilding the C++ host (tweaking constants/nodes inside existing ports hot-reloads live!) |
| `CompileFailed` | `pollJsonAndReload` compiler callback returned failure | Fix syntax/type error reported by `compile.py` (previous live code stays running!) |
| `StateMigrationFailed` | `StateSnapshot` (`'ORST'`) export/import failed | Check finite spring/blend values; ensure matching state version |

---

## 7. Live `.dylib` Hot-Reload & State-Preserving Migration State Machine

```mermaid
stateDiagram-v2
    [*] --> FallbackStatic: "TypedGraphReloader initialized (points to compiled-in .hpp)"
    FallbackStatic --> Polling: "watch(dylibPath) / pollAndReload() or pollJsonAndReload()"

    state Polling {
        [*] --> IdleCheck: "Check mtime + FNV-1a contentHash"
        IdleCheck --> IdleCheck: "Unchanged (ReloadStatus.changed == false)"
        IdleCheck --> Compiling: "JSON changed (pollJsonAndReload only)"
        IdleCheck --> StagingCopy: ".dylib changed"
        Compiling --> StagingCopy: "compile.py --dylib succeeded"
        Compiling --> KeepPrevious: "CompileFailed -> retain live version!"

        StagingCopy --> VerifySixGates: "Copy to unique versioned path (defeats macOS dyld cache!) + dlopen"
        VerifySixGates --> MigrateState: "Magic + Version + UUID + SchemaHash + Sizes ALL PASSED"
        VerifySixGates --> KeepPrevious: "Any gate failed -> dlclose candidate, retain live version!"

        MigrateState --> AtomicSwap: "exportSnapshot('ORST') -> importSnapshot (0 spring snap!)"
        MigrateState --> KeepPrevious: "StateMigrationFailed -> retain live version!"

        AtomicSwap --> RetireOld: "liveEval_.store(release) + liveEvalBatch_.store(release)"
        RetireOld --> IdleCheck: "Old handle queued in retired_ (reclaim via purgeRetired())"
        KeepPrevious --> IdleCheck: "Return ReloadError detail cleanly (0 crashes)"
    }
```

---

## 8. Interactive Authoring in Graph Studio (`studio.py` & `preview.py`)

Technical artists do not have to hand-edit JSON. Launch the built-in browser-based **Graph Studio** directly from the repo root:

```sh
Tools/orra graph serve
```

What happens under the hood (`Engine/Graph/studio.py`, `Engine/Graph/preview.py`, and `Engine/Graph/editor/{index.html,studio.js,studio.css}`):
1. Opens a local web node editor where you drag inputs, math/curve/blend nodes, inspect live wire plots across `121` samples at `60 Hz`, and view the generated C++20 / NEON / Metal code side by side.
2. `preview.py` compiles a real native C++ preview executable using `xcrun clang++ -std=c++20` and **actively asserts `inspect() == evaluate()` parity** so what you see on the preview graph is bitwise faithful to the compiled engine code!
3. When you publish from Studio to disk, `studio.py` acquires the project's shared `AliceSlop/Saved/UnrealJob.lock` before writing generated files so concurrent engine builds never collide.
4. You can also batch-compile or CI-verify all graphs from the terminal at any time:
   ```sh
   # Compile all Game/Graphs/*.json -> Game/Graphs/Generated/*.{hpp,metal}
   Tools/orra graph compile

   # CI freshness check (fails if any generated file is stale or orphaned!)
   Tools/orra graph check

   # Build a single live hot-reloadable macOS .dylib
   Tools/orra graph compile FibreProfile --dylib /tmp/FibreProfile.dylib
   ```

> **Two Current Tooling Nuances to Know (Live Disk Behavior):**
> 1. **`preview.py` and `springs`-only graphs:** `compile.py` fully supports `"springs"` (`SpringBank<N>`) and emits `State` whenever `states` or `springs` are present, but `preview.py` currently only checks `states` (`Blend`) when building its Studio preview harness. For graphs using `"springs"` without `"states"`, compile and hot-reload via `compile.py` / `--dylib` directly until `preview.py` adds spring channel plotting.
> 2. **`studio.py` Metal tab on opt-in GPU domains:** `compile.py` emits `.metal` for both auto-GPU domains (`shader`, `lighting`, `vfx`) AND opt-in GPU domains (`placement`, `environment`, `physics`, `ai` with `"gpu": true`), whereas `studio.py`'s `/api/code` Metal preview currently checks only the 3 auto-GPU domains. Running `compile.py` from CLI always emits the full `.metal` file for opt-in GPU domains!

### 8.1 Day-One Graph Studio & CLI Command Card

| Task | Exact Command / File | What It Does |
|---|---|---|
| **Launch visual editor** | `Tools/orra graph serve` | Serves `Engine/Graph/editor/{index.html,studio.js,studio.css}` locally with live wire plots & C++/Metal code panes |
| **Compile all project graphs** | `Tools/orra graph compile` | Compiles every `Game/Graphs/*.json` -> `Game/Graphs/Generated/*.{hpp,metal}`, rejecting duplicate UUIDs or stale orphans |
| **CI freshness & parity check** | `Tools/orra graph check` | Fails loudly if any checked-in `Generated/*` header differs from its `.json` source |
| **Build live hot-reload `.dylib`** | `Tools/orra graph compile FibreProfile --dylib /tmp/FibreProfile.dylib` | Emits arm64 `-O3 -fPIC` shared library with `'ORGD'` C ABI + state migration exports |
| **Emit raw C++ `.dylib` wrapper** | `Tools/orra graph compile FibreProfile --dylib /tmp/FibreProfile_wrap.cpp` | Writes the C ABI wrapper source directly when inspecting symbol exports or integrating into custom build systems |
| **Run standalone native preview** | `Tools/orra graph interpret` | Samples `121` frames @ `60 Hz` in native C++20 and asserts `inspect() == evaluate()` parity |
| **Run NodeGraph unit test suite** | `python3 -B OrraMetal/tests/GraphTest.py` | Verifies parser rejection cases, SSA optimizations, NEON SoA, AD gradients, and `.dylib` builds |

---

## 9. Hands-On Tutorial: Build, Compile & Hot-Reload Your First NodeGraph

Let's walk progressively from **Level 1 (calling a real compiled graph statically + NEON SoA + AD)** -> **Level 2 (using `Spring<T>` + `Blend<N>` directly)** -> **Level 3 (Production live `.dylib` hot-reload with `TypedGraphReloader`!)**.

### Level 1: Calling a Real Compiled Graph (`FibreProfile` — Scalar, 8-Wide NEON SoA & Forward-Mode AD!)

Include `Game/Graphs/Generated/FibreProfile.hpp` directly — zero VM, 100% inlineable native code:

```cpp
#include "Game/Graphs/Generated/FibreProfile.hpp"
#include <array>
#include <cstdio>

int main() {
    namespace FP = orra::graph::FibreProfile;

    // 1. Scalar evaluation (0 overhead, fused FMA, inspect intermediates dead-code eliminated!)
    const FP::Inputs in{ /*pixelsPerMm=*/ 1.6f, /*coordinate=*/ 0.5f, /*loose=*/ 0.25f };
    const FP::Outputs out = FP::evaluate( in );

    // 2. Wire inspection (identical outputs, ALSO fills all 40 Trace wire values!)
    FP::Trace trace{};
    const FP::Outputs inspected = FP::inspect( in, trace );
    std::printf( "FibreProfile: sigma=%.5f (inspect=%.5f), moment=%.5f, f0=%.5f, degree=%.4f\n",
                 out.sigma, inspected.sigma, out.moment, out.f0, trace.degree );

    // 3. 8-wide ARM64 NEON SoA batch evaluation (for 1,000+ hair strands in parallel!)
    constexpr size_t kN = 8;
    std::array<float, kN> ppm{ 0.6f, 0.9f, 1.2f, 1.5f, 1.8f, 2.1f, 2.4f, 2.7f };
    std::array<float, kN> coord{ 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f };
    std::array<float, kN> loose{ 0.0f, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f };
    std::array<float, kN> sigmaOut{}, momentOut{}, f0Out{};

    const FP::InputsSoA inSoa{ ppm.data(), coord.data(), loose.data() };
    FP::OutputsSoA outSoa{ sigmaOut.data(), momentOut.data(), f0Out.data() };
    FP::evaluateBatchSoA( inSoa, outSoa, kN );
    std::printf( "NEON SoA strand[4]: sigma=%.5f, moment=%.5f\n", sigmaOut[4], momentOut[4] );

    // 4. Exact analytical derivative via Forward-Mode AD (d(sigma)/d(pixelsPerMm)!)
    //    Dual<float> stores `.v` (primal value) and `.d` (directional tangent derivative)!
    auto dualIn = FP::DualInputs::fromPrimal( in );
    dualIn.pixelsPerMm.d = 1.0f; // Seed dx = 1.0 to differentiate w.r.t. pixelsPerMm!
    const FP::DualOutputs dualOut = FP::evaluateDual( dualIn );
    std::printf( "Exact primal sigma=%.5f, d(sigma)/d(pixelsPerMm)=%.6f\n",
                 dualOut.sigma.v, dualOut.sigma.d );
    return 0;
}
```

---

### Level 2: Analytical `Spring<float>` & Bitmask `Blend<2>` (Unconditionally Stable at Any `dt`)

When building responsive camera booms, cape sway, or breathing-layer fades, pair `Spring<T>` with `Blend<N>`:

```cpp
#include "Engine/Graph/Blend.hpp"
#include "Engine/Graph/Spring.hpp"
#include <cstdio>

using namespace engine::graph;

int main() {
    // 1. Critically damped spring (omega = 14 rad/s, zeta = 1.0 -> zero overshoot, stable at ANY dt!)
    Spring<float> capeAngle( /*angularFrequency=*/ 14.0f, /*dampingRatio=*/ 1.0f, /*initial=*/ 0.0f );
    capeAngle.setTarget( 0.45f );
    capeAngle.impulse( 1.2f ); // Instant gust of wind!

    // 2. Two-layer smoothstep Blend: layer 0 = CalmBreath, layer 1 = ExertionGasp
    Blend<2> breathLayers({{
        { /*enter=*/ 0.30f, /*exit=*/ 0.40f, /*initial=*/ true  },
        { /*enter=*/ 0.15f, /*exit=*/ 0.50f, /*initial=*/ false },
    }});
    breathLayers.set( /*layer=*/ 1u, 1.0f ); // Trigger exertion gasp!

    constexpr float dt = 1.0f / 60.0f;
    for ( int frame = 0; frame < 30; ++frame ) {
        (void)capeAngle.advance( dt );
        (void)breathLayers.advance( dt );
    }

    std::printf( "After 0.5s: capeAngle=%.4f rad (vel=%.4f), gaspWeight=%.4f (moving=%d)\n",
                 capeAngle.value(), capeAngle.vel(), breathLayers.weight<1>(),
                 breathLayers.moving() ? 1 : 0 );
    return 0;
}
```

---

### Level 3: Production Pattern — Authoring & Live Hot-Reloading a `.dylib` With `TypedGraphReloader`

Suppose you want to live-tune `FibreProfile` (or your own `LanternSway.json`) while the engine stays running at 60 FPS:

**Step 1 — Author or edit a graph JSON** (notice `"inputs"` and `"outputs"` are JSON objects mapping port name -> type / node id, and `"states"` / `"springs"` can be referenced directly by `"id"` inside any node's `"args"`):

```json
{
  "version": 1,
  "name": "LanternSway",
  "domain": "animation",
  "inputs": {
    "windMps": "float",
    "damping": "float"
  },
  "states": [
    { "id": "stormBoost", "enter": 0.25, "exit": 0.60, "initial": false }
  ],
  "nodes": [
    { "id": "gain",   "op": "mix",   "args": [0.06, 0.14, "stormBoost"] },
    { "id": "raw",    "op": "mul",   "args": ["windMps", "gain"] },
    { "id": "damped", "op": "mul",   "args": ["raw", "damping"] },
    { "id": "angle",  "op": "clamp", "args": ["damped", -0.75, 0.75] }
  ],
  "outputs": {
    "swayRad": "angle"
  }
}
```

**Step 2 — Compile to a macOS live hot-reload `.dylib`** (takes ~250 ms; you can pass either a graph name under `Game/Graphs/` or a path to any standalone `.json` file!):

```sh
# Compile built-in FibreProfile directly to a live hot-reload .dylib
Tools/orra graph compile FibreProfile --dylib /tmp/FibreProfile.dylib

# Or compile your standalone custom graph JSON directly!
Tools/orra graph compile /tmp/LanternSway.json --dylib /tmp/LanternSway.dylib
```

**Step 3 — Bind `TypedGraphReloader` in your dev runtime** (falling back seamlessly to the compiled-in static header if no `.dylib` is present!):

```cpp
#include "Engine/Graph/HotReload.hpp"
#include "Game/Graphs/Generated/FibreProfile.hpp"
#include <cstdio>

int main() {
    namespace FP = orra::graph::FibreProfile;

    // 1. Bind strongly-typed reloader to compiled-in UUID, schemaHash, and static fallback!
    engine::graph::TypedGraphReloader<FP::Inputs, FP::Outputs> reloader(
        FP::resource.uuid,
        FP::schemaHash,
        &FP::evaluate,
        &FP::evaluateBatch );

    reloader.watch( "/tmp/FibreProfile.dylib" );

    // 2. Call once per frame on dev builds (fast mtime + FNV-1a hash check; 0 work if unchanged!)
    //    For stateful graphs with Blend/SpringBank (e.g., EffortExpression::State):
    //      TypedGraphReloader<In, Out, State> statefulReloader(...);
    //      statefulReloader.pollAndReload(myLiveState);
    //    which automatically runs exportSnapshot('ORST') -> importSnapshot() with ZERO spring snap!
    const engine::graph::ReloadStatus st = reloader.pollAndReload();
    if ( !st ) {
        std::printf( "Reload rejected safely (keeping previous live code!): %s\n", st.detail.c_str() );
    } else if ( st.changed ) {
        std::printf( "Hot-reloaded FibreProfile generation #%llu!\n", st.generation );
    }

    // 3. Hot evaluation: ONE atomic acquire load -> direct call to live .dylib OR static fallback!
    const FP::Inputs in{ 1.6f, 0.5f, 0.25f };
    const FP::Outputs out = reloader.evaluate( in );
    std::printf( "Live sigma=%.5f, moment=%.5f, f0=%.5f (dylib loaded=%d)\n",
                 out.sigma, out.moment, out.f0, reloader.loaded() ? 1 : 0 );

    // 4. Reclaim superseded dlopen handles cleanly at a safe frame barrier
    reloader.purgeRetired();
    return 0;
}
```

### Bonus: Zero-Snap `SpringBank` Migration Across Structural Graph Edits

Here is a complete stateful **spring-driven** NodeGraph JSON (`CameraRecoil.json`) using exact `compile.py` `"springs"` syntax (`"id"`, `"omega"`, `"zeta"`, optional `"initial"`):

```json
{
  "version": 1,
  "name": "CameraRecoil",
  "domain": "gameplay",
  "inputs": {
    "aimZoom": "float"
  },
  "springs": [
    { "id": "pitchKick", "omega": 18.0, "zeta": 0.65, "initial": 0.0 },
    { "id": "rollSway",  "omega": 10.0, "zeta": 1.0,  "initial": 0.0 }
  ],
  "nodes": [
    { "id": "zoomScale", "op": "mix", "args": [1.0, 0.35, "aimZoom"] },
    { "id": "pitchOut",  "op": "mul", "args": ["pitchKick", "zoomScale"] },
    { "id": "rollOut",   "op": "mul", "args": ["rollSway", "zoomScale"] }
  ],
  "outputs": {
    "pitchRad": "pitchOut",
    "rollRad":  "rollOut"
  }
}
```

When compiled with `compile.py`, `orra::graph::CameraRecoil` emits a ready-to-use `State` struct holding `engine::graph::SpringBank<2>` — which you wrap cleanly inside **`engine::graph::Playback<CameraRecoil::State>`** (`Instance<Program, State>`, sharing ONE immutable `Resource<Program>` across every camera in the game!):

```cpp
// Pseudocode showing generated State + Playback<State> lifecycle:
//   engine::graph::Playback<CameraRecoil::State> camRecoil( &CameraRecoil::resource );
//   camRecoil.state.springs.impulse( /*pitchKick=*/ 0u, 3.5f ); // Sword clash camera kick!
//   camRecoil.state.advance( 1.0f / 60.0f );                     // Analytical matrix-exp step!
//   const auto out = CameraRecoil::evaluate( CameraRecoil::Inputs{ 0.5f }, camRecoil.state );
```

What if a designer edits a stateful graph and **adds a new spring channel or reorders existing springs** while a character is mid-leap? `Engine/Graph/Spring.hpp` preserves motion continuity cleanly via `StateSnapshot` (`magic = 'ORST'`) and `migrateSpringBank`:

```text
BEFORE EDIT (Graph v1 SpringBank<2>):
  slot 0: hash("capePitch") -> pos = +0.34 rad, vel = +1.85 rad/s
  slot 1: hash("collarLag") -> pos = -0.11 rad, vel = -0.40 rad/s

  ==== exportSnapshot('ORST') packs each spring tagged by its 64-bit name hash ====

AFTER EDIT (Graph v2 SpringBank<3> -- designer inserted "scarfRoll" at slot 0!):
  slot 0: hash("scarfRoll") -> NEW! Initialized cleanly at rest (pos = 0, vel = 0)
  slot 1: hash("capePitch") -> MATCHED BY HASH! Restores pos = +0.34, vel = +1.85 (ZERO SNAP!)
  slot 2: hash("collarLag") -> MATCHED BY HASH! Restores pos = -0.11, vel = -0.40 (ZERO SNAP!)
```

Notice how `TypedGraphReloader<In, Out, State>::pollAndReload(liveState)` runs that entire `'ORST'` export -> import migration automatically whenever a `.dylib` hot-reloads — zero visual stutter even while the character is moving at 60 FPS!

### Bonus: Zero-Click Live JSON Watching (`pollJsonAndReload`) & Opt-In Metal Shaders

In an active studio workflow, you don't even have to run `compile.py` by hand after saving a JSON tweak — `GraphHotReloader::pollJsonAndReload(jsonPath, dylibOutPath, compileFn, liveState)` watches the source `.json` directly, invokes your compiler callback on save, and keeps the last known-good `.dylib` running seamlessly if the artist saves mid-edit with invalid JSON!

```cpp
// Watch Game/Graphs/FibreProfile.json directly during dev look-dev:
const auto status = reloader.raw().pollJsonAndReload(
    "OrraMetal/Game/Graphs/FibreProfile.json",
    "/tmp/FibreProfile.dylib",
    []( const std::filesystem::path& jsonIn, const std::filesystem::path& dylibOut ) -> bool {
        const std::string cmd =
            "Tools/orra graph compile \"" + jsonIn.string() +
            "\" --dylib \"" + dylibOut.string() + "\"";
        return std::system( cmd.c_str() ) == 0;
    } );
// If compile fails (e.g., typo in JSON), status.error == ReloadError::CompileFailed
// and reloader.evaluate(...) keeps executing the previous valid generation with 0 crashes!
```

And if your graph runs in an **opt-in GPU domain** (`"placement"`, `"environment"`, `"physics"`, or `"ai"`), add a single `"gpu": true` flag to the JSON root:

```json
{
  "version": 1,
  "name": "SlopeDensity",
  "domain": "placement",
  "gpu": true,
  "inputs": { "normalZ": "float", "altitudeM": "float" },
  "nodes": [
    { "id": "flat",   "op": "smoothstep", "args": [0.65, 0.92, "normalZ"] },
    { "id": "timber", "op": "smoothstep", "args": [900.0, 200.0, "altitudeM"] },
    { "id": "prob",   "op": "mul",        "args": ["flat", "timber"] }
  ],
  "outputs": { "spawnWeight": "prob" }
}
```

Running `Tools/orra graph compile SlopeDensity` emits **both**:
1. `Generated/SlopeDensity.hpp` — for CPU unit tests, deterministic validation, and 8-wide ARM64 NEON SoA tools; AND
2. `Generated/SlopeDensity.metal` — using the **exact same 4-pass SSA optimizer** (so Metal GPU placement scatter and CPU placement validation produce identical math with zero manual shader porting!).

### Bonus: Using `asEffect()` & `asEventEffect()` Directly Inside `SystemScheduler`

Every compiled graph also plugs cleanly into Chapter 4's pure `fx::Effect` + `EventBus` ecosystem:
- **`MyGraph::asEffect(in)`** returns an `fx::Effect<Outputs, fx::Never, fx::Unit, ...>` you can compose directly with `.map(...)`, `.flatMap(...)`, or `.lift<TickEnv>()`.
- If a graph declares `"events"` (validated against `compile.py`'s `EVENT_SCHEMAS`), **`MyGraph::asEventEffect(in, targetEntity)`** returns an `fx::Effect<Outputs, events::EventError, events::EventRuntime, ...>` that both computes `Outputs` AND emits every triggered `EventBus` envelope!

Here is a complete **event-emitting NodeGraph** JSON (`StealthPing.json`) using exact `compile.py` `"events"` syntax (`id`, `type`, `when`, `fields`):

```json
{
  "version": 1,
  "name": "StealthPing",
  "domain": "ai",
  "inputs": {
    "noiseDb": "float",
    "distanceCm": "float",
    "posCm": "float3",
    "squadId": "uint"
  },
  "nodes": [
    { "id": "falloff",   "op": "div", "args": [100.0, "distanceCm"] },
    { "id": "threat",    "op": "mul", "args": ["noiseDb", "falloff"] },
    { "id": "clamped",   "op": "sat", "args": ["threat"] },
    { "id": "triggered", "op": "gt",  "args": ["clamped", 0.55] }
  ],
  "outputs": {
    "threatLevel": "clamped",
    "alerted":     "triggered"
  },
  "events": [
    {
      "id": "notifySquad",
      "type": "HtnAlertEvent",
      "when": "triggered",
      "fields": {
        "alertPosCm":  "posCm",
        "threatLevel": "clamped",
        "alertKind":   1,
        "groupId":     "squadId"
      }
    }
  ]
}
```

Watch how cleanly `compile.py` validates every single line of `"events"` at compile time:
1. `"type"` must be one of the 5 canonical `EVENT_SCHEMAS` (`HtnAlertEvent`, `CombatImpactEvent`, `FootstepContactEvent`, `WeatherTransitionEvent`, `CheckpointDirtyEvent`).
2. `"when"` must resolve to type `"bool"` — if you accidentally wire a `"float"` node into `"when"`, `compile.py` rejects it immediately!
3. Every key in `"fields"` is type-checked against the exact field type in `Engine/Core/EventBus.hpp` (`"alertPosCm"` must be `"float3"`, `"groupId"` must be `"uint"`!).
4. Inside any `SystemScheduler` tick domain, lift it directly with **one line**:
   ```cpp
   // Computes StealthPing::Outputs AND conditionally publishes HtnAlertEvent onto EventBus!
   // auto tickRes = engine::tick::inTick(
   //     orra::graph::StealthPing::asEventEffect( inputs, guardEntity ) ).run( env );
   ```

Zero boilerplate glue, zero untyped strings, zero VM overhead, and full causal wave ordering on `EventBus`!

### Bonus: Inspecting Generated Code Parity (`evaluate` vs. `inspect` vs. `evaluateDual`)

Whenever you build a custom NodeGraph and want a 10-second confidence check before wiring it into a character or shader, verify all three invariants in a tiny test:

```cpp
// 1. Scalar evaluate() and Studio inspect() MUST return bitwise-identical outputs:
const auto fastOut = FP::evaluate( in );
FP::Trace tr{};
const auto dbgOut  = FP::inspect( in, tr );
// assert( fastOut.sigma == dbgOut.sigma && fastOut.moment == dbgOut.moment );

// 2. Forward-mode AD primal (.v) matches scalar evaluate(), and tangent (.d) matches finite diff:
auto dIn = FP::DualInputs::fromPrimal( in );
dIn.pixelsPerMm.d = 1.0f;
const auto dOut = FP::evaluateDual( dIn );
// Finite difference check: (evaluate(x + eps) - evaluate(x - eps)) / (2 * eps) ~= dOut.sigma.d!

// 3. 8-wide NEON SoA batch matches scalar evaluate() across every lane [0..N-1]!
```

`OrraMetal/tests/GraphTest.py` and `OrraMetal/tests/HtnAndGraphTest.cpp` run these exact parity checks across all checked-in graphs automatically in CI.

---

## 10. Bridging NodeGraphs, Stack-Only HTN AI Plans & `Entity::dispatch()`

One of OrraMetal's cleanest architectural synergies is how **three distinct layers compose without stepping on each other's toes** — verified live in `Game/AI/Domains/OrraEncounter.htn.json` and `Game/AI/EncounterBridge.hpp`:

```text
+------------------------------------------------------------------------------+
|  1. HTN AI PLANNER (20 Hz, Engine/AI/HTN/ -- 0 heap allocs, ~63 ns/plan!)    |
|     OrraEncounter.htn.json (compiled via htn_compile.py -> OrraEncounterHtn) |
|     Decides WHAT tactical step to execute next:                              |
|       Primitive "SoundAlarmBell" -> { graph: "ReplyBell",                    |
|                                       message: "TriggerAudioMsg" }           |
|       Primitive "EvadeRoll"      -> { graph: "EvasionLoad",                  |
|                                       message: "MoveCommandMsg" }            |
|       Primitive "BraceCover"     -> { graph: "CombatCover",                  |
|                                       message: "ApplyImpulseMsg" }           |
+-------------------------------------+----------------------------------------+
                                      |  Dispatches typed Entity message
                                      v
+------------------------------------------------------------------------------+
|  2. ENTITY MESSAGE HANDLER (Entity::dispatch + EncounterBridge.hpp)          |
|     Component declaring `using Handles = Messages<MoveCommandMsg>;`          |
|     calls the AOT-compiled NodeGraph `orra::graph::EvasionLoad::evaluate()`  |
|     to compute exact continuous speedScale / coverScale curves!              |
+-------------------------------------+----------------------------------------+
                                      |  Publishes typed EventEnvelope
                                      v
+------------------------------------------------------------------------------+
|  3. EVENTBUS -> DOWNSTREAM DOMAINS (AudioHaptics 60 Hz, RigidPhysics 240 Hz) |
|     Acoustic bell chime, evasion locomotion impulse, or squad HtnAlertEvent! |
+------------------------------------------------------------------------------+
```

Look how clean every layer's job stays:
- **HTN AI (`Engine/AI/HTN/`)** makes discrete **multi-step tactical decisions** (`WorldState` + `ByrdTrace` debugging, zero heap allocation).
- **NodeGraph (`Engine/Graph/`)** computes **continuous designer-tuned math curves, blends, and springs** (`ReplyBell`, `EvasionLoad`, `CombatCover`).
- **Entity + `EventBus` (`Engine/Core/`)** delivers **decoupled actuation and cross-domain notifications**!

### 10.1 Worked Bridge Code: HTN Action -> `Entity::dispatch()` -> `orra::graph::ReplyBell` -> `EventBus`

See how cleanly a single component connects an HTN tactical action to the compiled `ReplyBell` NodeGraph (`Game/Graphs/Generated/ReplyBell.hpp`) and publishes an `HtnAlertEvent` onto `EventBus`:

```cpp
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Game/Graphs/Generated/ReplyBell.hpp"
#include <cstdio>

using namespace engine;
using namespace engine::ecs;
using namespace engine::events;

struct AudioTrait {};

struct BellServices {
    EventBus* bus = nullptr;
    SimTimeNs simTimeNs = 0;
    DomainId sourceDomain = 6; // AiHtnPlanning
};

struct TriggerBellMsg {
    struct Reply { bool struck = false; float panCode = 0.f; };
    struct Error { int code = 0; };
    using Services = BellServices;

    Entity sourceActor{};
    bool open = true, eligible = true, latched = false;
    float lateralCm = 45.f, rangeCm = 180.f;
    Reply initial() const noexcept { return { false, 0.f }; }
};

struct AlarmBellComponent {
    using Traits  = TraitsList<AudioTrait>;
    using Handles = Messages<TriggerBellMsg>;
    bool addressed = true;

    auto receive( const TriggerBellMsg& m, const TriggerBellMsg::Reply& ) const {
        return fx::ask<BellServices, TriggerBellMsg::Error>().map( [this, m]( const BellServices& svc ) {
            // 1. Evaluate AOT-compiled NodeGraph (0 VM overhead, inlined native code!)
            const orra::graph::ReplyBell::Inputs in{
                addressed, m.open, m.eligible, m.latched, m.lateralCm, m.rangeCm
            };
            const auto out = orra::graph::ReplyBell::evaluate( in );

            // 2. If graph says `strike == true`, emit typed HtnAlertEvent onto EventBus!
            if ( out.strike && svc.bus ) {
                HtnAlertEvent alert{};
                alert.sourceEntity = m.sourceActor;
                alert.threatLevel  = 0.85f;
                alert.alertKind    = 1u;
                (void)svc.bus->tryPublish( svc.simTimeNs, svc.sourceDomain, alert, m.sourceActor );
            }
            return TriggerBellMsg::Reply{ out.strike, out.panCode };
        } );
    }
};
```

Look at what that 40-line component accomplishes:
- The **HTN AI planner** only knows *"dispatch `TriggerBellMsg` to entity `bellEntity`."*
- The **Audio Designer** can tune the bell's stereo pan clamp and strike conditions visually in `ReplyBell.json` and hot-reload it live.
- Every nearby guard's **20 Hz `AiHtnPlanning`** domain and **60 Hz `AudioHaptics`** domain automatically receive the causal `HtnAlertEvent` on the next wave barrier!

---

## 11. Decision Tree: NodeGraph vs. Native C++20 vs. HTN AI Planner

Never force everything into one hammer. Pick the right tool using this decision tree:

```mermaid
flowchart TD
    Start["You need to author new logic or behavior"] --> Q1{"Is it multi-step goal/task\nplanning over discrete world state?"}
    Q1 -- "Yes: tactics, patrol, cover, squad roles" --> R_HTN["Use Stack-Only HTN AI Domain\n(Engine/AI/HTN/htn_compile.py)\n0 heap allocs, ~63 ns replan, ByrdTrace"]

    Q1 -- "No" --> Q2{"Is it a continuous math formula,\nartist curve, blend, spring, or shader?"}
    Q2 -- "Yes: bounded acyclic DAG" --> Q3{"Do artists/designers need\nlive visual tweaking & hot-reload?"}
    Q3 -- "Yes" --> R_Graph["Use AOT NodeGraph (Engine/Graph/)\nstudio.py -> compile.py -> NEON/Metal/.dylib\n(0 VM overhead in shipping!)"]
    Q3 -- "No: fixed engine math" --> R_Cpp["Write clean Native C++20 in Engine/\n(with tunable params in *_config.json)"]

    Q2 -- "No: dynamic loops, allocation,\nspatial BVH, I/O, or solver state" --> R_Cpp2["Write Native C++20 Subsystem\n(wired into SystemScheduler + EventBus\nand configured via *_config.json)"]
```

---

## 12. What NOT to Do: Six NodeGraph & Visual-Scripting Anti-Patterns

| Anti-Pattern | Why It Breaks OrraMetal | Do This Instead |
|---|---|---|
| **1. Trying to build a runtime VM / dynamic node interpreter on top of `Engine/Graph/`** | Reintroduces heap allocations, virtual call overhead, and breaks 8-wide NEON + Metal + AD codegen. | Author graphs as canonical JSON, use `TypedGraphReloader` (`.dylib`) for live dev iteration, and link generated `.hpp`/`.metal` statically for ship! |
| **2. Writing frame-rate-dependent Euler springs (`pos += (target - pos) * 0.1f`)** | Behaves completely differently at 30 / 60 / 120 FPS and explodes on frame hitches. | Use `engine::graph::Spring<T>` / `SpringBank<N>` (`springMatrixExp`) or `expDecay(cur, target, rate, dt)`. |
| **3. Calling `dlopen()` directly on an overwritten `.dylib` path on macOS** | macOS `dyld` caches the path and silently returns the stale library image! | Always load through `GraphHotReloader` / `TypedGraphReloader`, which stages unique versioned copies and verifies all 6 ABI gates. |
| **4. Calling `purgeRetired()` while parallel worker threads are still executing `liveEval()`** | Unmaps code pages out from under an active worker thread (`EXC_BAD_ACCESS`). | Call `reloader.purgeRetired()` strictly at a quiescent frame barrier after all worker waves join! |
| **5. Stuffing complex imperative loops, inventory search, or AI planning into a NodeGraph** | NodeGraphs are strictly finite acyclic DAGs (`nodes` with zero dynamic loops) for bounded latency. | Put multi-step AI tactics in `Engine/AI/HTN/` and imperative data structures in C++20, calling NodeGraphs for the continuous math curves. |
| **6. Committing edited `.json` graphs without regenerating `Generated/*.hpp` / `.metal`** | Leaves checked-in headers out of sync with JSON and breaks CI (`compile.py --check`). | Always run `Tools/orra graph compile` (or `compile.py --check` in CI) after editing any graph JSON! |

---

## 13. Where to Go Next

You now know how OrraMetal turns visual artist curves, blends, springs, and shaders into zero-VM native ARM64 NEON & Metal code — with instant live macOS `.dylib` hot-reloading and seamless HTN AI integration. In the final Foundations chapter, we unite **every single pillar** with data-driven JSON configuration overrides and build a complete interactive scene from scratch!

### Next in Foundations (Recommended Onboarding Path)
- **Final Chapter:** [Chapter 6: Config, Data-Driven Defaults & Your First Project](06_ConfigDataDrivenDefaultsAndFirstProject.md) — master mirrored `*_config.json`, the 4-layer partial override cascade, lifting skin/material caps in 3 lines of JSON, and build a complete interactive courtyard scene combining all 5 chapters!
- **Previous Chapter:** [Chapter 4: Typed Effects, Messages & Independent Ticks](04_TypedEffectsMessagesAndIndependentTicks.md)
- [Chapter 1: The OrraMetal Mental Model & Decima Philosophy](01_MentalModelAndDecimaPhilosophy.md)
- [Chapter 2: Resources & Instances](02_ResourcesAndInstances.md)
- [Chapter 3: Entities, Components & Traits](03_EntitiesComponentsAndTraits.md)

### Deep Reference Manuals
- **NodeGraph & Compiler Deep Dive:** [NodeGraph Compiler & Studio Reference](../Graph/NodeGraphCompilerAndStudio.md) · [Frontier NodeGraph Debugger & GPU IR](../Graph/FrontierNodeGraphDebuggerAndGpuIr.md) · [Substrate Materials & Graph Compiler Reference](../Materials/SubstrateMaterialsAndGraphCompiler.md)
- **HTN AI & Encounter Tactics:** [HTN Planner & Core Tactics Reference](../AI/HtnPlannerAndCoreTactics.md) · [Living World, A-Life & Arena Reference](../AI/LivingWorldALifeAndArena.md) · [Frontier Influence, Utility, MCTS & Neural AI](../AI/FrontierInfluenceUtilityMctsAndNeural.md) · [Boss Encounter End-to-End Cookbook](../Cookbooks/BossEncounterEndToEnd.md)
- **Animation & Rigging Consumers:** [Animation Graph, Motion Matching & Warping](../Animation/AnimationGraphMotionMatchingAndWarping.md) · [Rigging, Geometry & Workbench](../Rigging/RiggingGeometryAndWorkbench.md) · [Hero Character Art-to-Runtime Cookbook](../Cookbooks/HeroCharacterArtToRuntime.md)
