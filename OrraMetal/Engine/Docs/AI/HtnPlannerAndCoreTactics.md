# OrraMetal HTN Planner & Core Tactical AI — Studio Engineering Reference

> **Scope:** Exhaustive C++20 engineering manual covering OrraMetal's compiled stack-only HTN planner (`Engine/AI/HTN/*`), multi-channel `PerceptionSystem`, spatial `TacticalQuerySystem` (EQS) & destructible `CoverGraph`, dual-tier `SquadDirector`, 18-core mass-weighted ORCA `CrowdSteeringSystem`, weather-reactive `SmartObjectRegistry`, and unified `ArchetypeBuilder` / `AiRuntimeWorld` facade.  
> **Target Platform:** Apple Silicon M5 Max (`18` cores via `engine::core::allCoreTeam()` + ARM64 NEON + ARMv8 hardware CRC32), **100% bitwise `1T == 18T` deterministic**, **`0` steady-state heap allocations**.  
> **Mirror Path:** `OrraMetal/Engine/Docs/AI/HtnPlannerAndCoreTactics.md` mirrors `OrraMetal/Engine/AI/`.  
> **Companion AI Manuals:** [FrontierInfluenceUtilityMctsAndNeural.md](FrontierInfluenceUtilityMctsAndNeural.md) · [LivingWorldALifeAndArena.md](LivingWorldALifeAndArena.md) · [ComposableFiveSensesAndCortex.md](Senses/ComposableFiveSensesAndCortex.md)

---

## Executive Summary & Core Tactical AI Atlas

OrraMetal's core tactical AI stack is engineered around Guerrilla's **Decima Resources vs. Instances** separation, **compile-time ahead-of-time HTN planning**, **Apple Silicon cache-line packing (`128 B` lines)**, and **strict fail-loudly mirrored JSON configuration** (`OrraMetal/Engine/Config/AI/*_config.json`). Across all five core tactical subsystems unified by `AiRuntimeWorld`, a live enemy combatant consumes exactly **`421 bytes/agent`** (`>25×` smaller than an equivalent Unreal Engine 5.9 `AAIController` + `UBrainComponent` + `UBlackboardComponent` + `UAIPerceptionComponent` + `UCrowdFollowingComponent` stack), while an entire `512`-agent battle with `512` destructible cover segments, `512` ambient smart-object slots, and `32` coordinated squads fits in **`< 512 KiB`** total RAM.

| Subsystem | Live Header / Tool | Mirrored Config JSON | Namespace | Instance / Unit Size | Shared Resource / Pool | Verified M5 Max Cost |
|---|---|---|---|---|---|---|
| **HTN Relational WorldState** | `Engine/AI/HTN/WorldState.hpp` | `Engine/Config/AI/HTN/world_state_config.json` | `engine::ai::htn` | `QueryCursor` (`32 B` stack) | `WorldStateBase<512,64,512>` (`RelChunk` 64-row SoA) | Sub-µs CRC32 exact / keyed / NEON scan |
| **HTN Byrd-Box Trace** | `Engine/AI/HTN/Trace.hpp` | `Engine/Config/AI/HTN/trace_config.json` | `engine::ai::htn` | `TraceEvent` (`40 B`) | `ByrdTraceBuffer<256>` / `NullTrace` (`0 B`) | `0 ns` overhead when `nullptr` |
| **HTN AOT Transpiler** | `Engine/AI/HTN/htn_compile.py` | `Game/AI/Domains/*.htn.json` (v1) | `orra::ai::<Domain>` | Stack `Plan` (`max_plan_steps`) | Compiled C++20 `goto` & `switch` planner | Sub-µs plan & surgical branch repair |
| **Perception & Belief Memory** | `Engine/AI/Perception.hpp` | `Engine/Config/AI/perception_config.json` | `engine::ai` | **`296 B/agent`** (`188 B` state + `32 B` LOS + `76 B` scratch) | Deduplicated `PerceptionProfile` | 4-wide NEON + 18C, `0` allocs, `1T==18T` |
| **Tactical Query (EQS) & Cover** | `Engine/AI/TacticalQuery.hpp` | `Engine/Config/AI/tactical_query_config.json` | `engine::ai` | **`48 B/cover segment`** (`2.67` per 128 B line) | **`~16 KiB`** shared `TacticalQueryScratch` (512 cands) | **`4.25 µs/query`** (`250+` cands, `0` allocs) |
| **Squad Director & Tokens** | `Engine/AI/SquadDirector.hpp` | `Engine/Config/AI/squad_director_config.json` | `engine::ai` | **`32 B/member`** (`4` per 128 B line) | Deduplicated `RoleAffinityTable` + `HungarianScratch` | Sub-5 µs Kuhn-Munkres + token pools |
| **Crowd Steering (ORCA+PBD)** | `Engine/AI/CrowdSteering.hpp` | `Engine/Config/AI/crowd_steering_config.json` | `engine::ai` | **`69 B/agent`** pure SoA (20 flat vectors) | Deduplicated `CrowdKinematics` (`32 B`) + sparse corridors | **`0.366 ms`** (`512` agents, 18C, `0` overlaps) |
| **Smart Objects & Weather** | `Engine/AI/SmartObjects.hpp` | `Engine/Config/AI/smart_objects_config.json` | `engine::ai` | **`60 B/slot`** (`40 B` inst + `12 B` atomic lease + `8 B` hash) | Deduplicated `SmartObjectTemplate` | Lock-free CAS 18C parallel claim (`0` allocs) |
| **Archetype Facade & DebugDraw** | `Engine/AI/ArchetypeBuilder.hpp` | `Engine/Config/AI/archetype_builder_config.json` | `engine::ai` | **`24 B` `AiAgentHandle`** (**`421 B/agent`** combined) | `EnemyArchetypeResource` registry | Unified zero-alloc world tick + live overlays |

---

## 1. Architectural Foundations: Decima Resources vs. Instances & Core Execution Flow

### 1.1 Memory Compactness & Deduplication Rules

Every subsystem in the core tactical stack strictly separates **immutable authoring definitions** from **mutable per-instance simulation state**:

1. **Automatic Resource Deduplication:** Registering identical `PerceptionProfile`, `RoleAffinityTable`, `CrowdKinematics`, or `SmartObjectTemplate` structs automatically deduplicates them via `std::memcmp` and returns a compact `uint16_t` index. Spawning `512` agents across `4` enemy archetypes stores exactly **`4` profiles** in `PerceptionSystem`, **`4` affinity tables** in `SquadDirector`, **`4` kinematic structs** in `CrowdSteeringSystem`, and **`2` templates** in `SmartObjectRegistry`.
2. **Quantized Instance Packing:** Per-instance state packs unit normals into `int16_t` `Q15`, probabilities/health/fatigue into `uint16_t` `Q16`, velocities into `int16_t` `cm/s`, angles into `int16_t` `Q13`, and relative entry/exit offsets into `int16_t` `cm` (`±327.67 m`). Every hot instance struct carries `static_assert(std::is_trivially_copyable_v<T>)` and exact `static_assert(sizeof(T) == ...)` checks.
3. **Zero Steady-State Heap Allocations:** All working arrays, spatial hashes, stimulus queues, Hungarian matrices, and EQS scratch pools are pre-reserved during construction from strict JSON configs. Even when capacity overrides exceed inline stack thresholds (e.g., `> 4` beliefs/agent, `> 32` ORCA neighbors, `> 16` Hungarian squad members, `> 16` EQS top results), overflow buffers are pre-allocated at construction so steady-state `tick()`, `step()`, and `evaluate()` perform **`0` calls to `operator new`**.
4. **Fail-Loudly Strict Config Loading:** Every `*Config::fromConfig()` uses `engine::core::ConfigReader` with `requireSchemaVersion(1u)`, explicit `[min, max]` range gates, cross-field monotonicity checks, and `finishStrict()`—rejecting any typo, unknown key, or schema mismatch at startup rather than silently falling back.

### 1.2 Decision Tree: Selecting Core Tactical Subsystems

```mermaid
flowchart TD
    Root["Design Core Tactical Actor"] --> NeedMove{"Moves dynamically among other actors?"}
    NeedMove -- "Yes" --> UseCrowd["CrowdSteeringSystem (69 B/agent, 18C ORCA + 4x Jacobi PBD)"]
    NeedMove -- "No (turret / fixed guard)" --> NeedSense

    UseCrowd --> NeedSense{"Needs tactical sight/hearing awareness & belief memory?"}
    NeedSense -- "Combat awareness + squad share" --> UsePerc["PerceptionSystem (296 B/agent, 7-state FSM, LOS budget)"]
    NeedSense -- "Physical 5-sense biology" --> RefFive["Engine/AI/Senses/* (See ComposableFiveSensesAndCortex.md)"]
    NeedSense -- "Ambient civilian routine only" --> UseSO["SmartObjectRegistry (60 B/slot, weather + ToD tags)"]

    UsePerc --> NeedTeam{"Fights in coordinated — 2..256 member squad?"}
    RefFive --> NeedTeam
    NeedTeam -- "Yes" --> UseSquad["SquadDirector (32 B/member, Hungarian roles + Attack Tokens)"]
    NeedTeam -- "Solo" --> NeedPos

    UseSquad --> NeedPos{"Selects cover, flanks, vantage, or reacts to breaches?"}
    NeedPos -- "Yes" --> UseEQS["TacticalQuerySystem + CoverGraph (48 B/cover, ~16 KiB scratch, 4.25 us)"]
    NeedPos -- "No" --> NeedPlan

    UseEQS --> NeedPlan{"Requires deterministic multi-step action plans?"}
    NeedPlan -- "Yes (standard & elite)" --> UseHTN["Compiled HTN via htn_compile.py (Stack goto + WorldState + ByrdTrace)"]
    NeedPlan -- "Needs continuous curves / — MCTS / Neural footwork" --> RefFront["Layer Frontier AI opt-in (See FrontierInfluenceUtilityMctsAndNeural.md)"]

    UseHTN --> Bundle{"Want single facade wiring all 5 core systems + DebugDraw?"}
    Bundle -- "Yes" --> UseWorld["AiRuntimeWorld + ArchetypeBuilder (421 B/agent total, 0 steady-state allocs)"]
    Bundle -- "No (custom pipeline)" --> DirectUse["Compose standalone headers directly"]
    UseSO --> DirectUse
    RefFront --> DirectUse
```

### 1.3 Unified `AiRuntimeWorld::tick()` Execution & Dataflow Pipeline

`AiRuntimeWorld::tick(dtSec, simTimeSec, params)` orchestrates all five core subsystems in an exact race-free, deterministic order every simulation step:

```mermaid
flowchart LR
    EB["EventBus (StructureBreachedEvent, WeatherTransitionEvent)"] -->|"1. Drain Events"| T1["TacticalQuerySystem consumeDestructionEvents() -> CoverInvalidatedEvent"]
    EB -->|"1. Drain Weather"| SO["SmartObjectRegistry tickWeatherInvalidation() + tickExpirations()"]
    EB -.->|"Wind & Rain"| P["2. PerceptionSystem::tick() (18C NEON Broadphase -> Time-Sliced LOS -> 18C Belief & FSM -> AlertSharedEvent)"]

    P -->|"3. Push LOS & Predicted — Threat Pos (Alert/Combat)"| SD["4. SquadDirector::tick() (Token Timers -> Maneuver FSM -> Kuhn-Munkres Hungarian Roles)"]
    SD -->|"Role & Token Events"| EBOut["EventBus Outbound (StimulusPerceived, AlertShared, SquadManeuver, SquadRoleAssigned, AttackToken, SmartObject)"]

    CS["5. CrowdSteeringSystem::step() (Hash -> 18C NEON ORCA -> Integrate -> 4x Jacobi PBD)"] -->|"6. Write Pose & Heading (pos + eyeZ)"| P
    CS -->|"6. Write World Pos"| SD

    P -->|"7. syncToHtnWorldState() (SeesTarget, HeardStimulus, LastKnownPos, AlertState)"| WS["htn::WorldState (const Read-Only Snapshot)"]
    SD -->|"7. syncToHtnWorldState() (HasRole, HasAttackToken, SquadState)"| WS
    WS -->|"18C Race-Free Planning"| HTN["Compiled HTN Planner (Tier 1 Herd + Tier 2 Agent)"]
```

### 1.4 Core AI Memory & Latency Charts (M5 Max vs. UE 5.9)

```mermaid
xychart-beta
    title "Core AI Per-Agent Memory Breakdown (Bytes, Total = 421 B vs UE 5.9 ~12,288 B)"
    x-axis ["Perception (296B)", "Crowd ORCA (69B)", "Squad Member (32B)", "Agent Handle (24B)", "Combined Core (421B)"]
    y-axis "Bytes per Agent" 0 --> 450
    bar [296, 69, 32, 24, 421]
```

```mermaid
xychart-beta
    title "512-Agent Core Runtime Benchmarks on M5 Max (Microseconds)"
    x-axis ["TacticalQuery (250+ cands)", "Crowd 512 Agents (18C)"]
    y-axis "Latency (us)" 0 --> 400
    bar [4.25, 366]
```

> **Memory Proof (`AiRuntimeTest` Suite 8):** For `512` live agents across `32` squads + `512` destructible cover segments (`48 B` each = `24 KiB`) + `512` smart-object slots (`60 B` each = `30 KiB`) + ONE shared `512`-candidate EQS scratch pool (`~16 KiB`), `AiRuntimeWorld::memoryReport().totalRuntimeBytes` stays strictly **`< 512 KiB`**—over **`25×` smaller** than UE 5.9's multi-megabyte equivalent.

---

## 2. Compiled Stack-Only HTN Planner, Named-Tuple `WorldState` & Byrd-Box Tracing

**Files:**
- `OrraMetal/Engine/AI/HTN/WorldState.hpp` (`namespace engine::ai::htn`)
- `OrraMetal/Engine/AI/HTN/Trace.hpp` (`namespace engine::ai::htn`)
- `OrraMetal/Engine/AI/HTN/htn_compile.py` (AOT `.htn.json` → C++20 transpiler)
- `OrraMetal/Engine/Config/AI/HTN/world_state_config.json`
- `OrraMetal/Engine/Config/AI/HTN/trace_config.json`

### 2.1 Named-Tuple Relational `WorldStateBase` Internals

`WorldState` (`using WorldState = WorldStateBase<512u, 64u, 512u>;`) stores typed 1-to-4-field `uint32_t` relational tuples (`kMaxTupleArity = 4u`) with **zero heap allocations**. Sentinel constants are `kAny = 0xFFFFFFFFu`, `kInvalidFact = 0xFFFFFFFFu`, and `kTombstoneSlot = 0xFFFFFFFEu`.

#### Handle Encoding & Dense 64-Row `RelChunk` Layout
Each relation maintains an intrusive doubly-linked list of `RelChunk` pages (`kChunkCap = 64u`, `kChunkShift = 6u`, `kChunkMask = 63u`). The chunk pool size is `kMaxChunks = min(MaxFacts, MaxRelations + MaxFacts / 64 + 1)` (`73` chunks for default `WorldState`). Because `73 * 64 = 4,672 <= 65,534`, `kUse16BitHandle` evaluates to `true`, selecting `HandleT = uint16_t` (`kEmptyHandle = 0xFFFFu`, `kTombstoneHandle = 0xFFFEu`), packing `(chunkIdx << 6) | slot` into 2 bytes.

`RelChunk` is intentionally trivial (no constructor zero-fill of unused chunks) so `WorldState::clear()` only resets the compact index arrays (`relHead_`, `relTail_`, `relCount_`, `keyHead_`, `keyTail_`, `exactTable_` ≈ `4.5 KiB`):

```text
RelChunk (alignas(16) SoA columns, 64 rows per chunk, 1,360 B per chunk)
+--------+--------+------------------------------------------------------------------+
| Offset | Size   | Member & Purpose                                                 |
+--------+--------+------------------------------------------------------------------+
| 0x000  | 256 B  | alignas(16) uint32_t col0[64]  — Primary key column (NEON aligned) |
| 0x100  | 256 B  | alignas(16) uint32_t col1[64]  — Field 1 column (NEON aligned)   |
| 0x200  | 256 B  | alignas(16) uint32_t col2[64]  — Field 2 column (NEON aligned)   |
| 0x300  | 256 B  | alignas(16) uint32_t col3[64]  — Field 3 column (NEON aligned)   |
| 0x400  |  64 B  | uint8_t  arity[64]             — Per-row arity (1..4)            |
| 0x440  | 128 B  | HandleT  prevInKey[64]         — Intrusive (rel,col0) chain prev |
| 0x4C0  | 128 B  | HandleT  nextInKey[64]         — Intrusive (rel,col0) chain next |
| 0x540  |   8 B  | uint64_t activeMask            — 1 bit per live slot in [0..63]  |
| 0x548  |   2 B  | HandleT  prevChunk             — Previous chunk in relation list |
| 0x54A  |   2 B  | HandleT  nextChunk             — Next chunk in relation list     |
| 0x54C  |   2 B  | uint16_t relation              — Owning relation ID              |
| 0x54E  |   1 B  | uint8_t  highWater             — Monotonic bump cursor (0..64)   |
| 0x54F  |   1 B  | uint8_t  uniformArity          — Single arity or 0xFF if mixed   |
+--------+--------+------------------------------------------------------------------+
```

#### Three-Tier Automatic Query Indexing
All query methods are `const noexcept`, enabling lock-free concurrent planning on all 18 cores against one shared snapshot:

1. **Tier 1 (`QueryMode::Exact`) — Hardware CRC32 Open-Addressed Hash:** Used automatically when all `arity` fields are bound (`!= kAny`). Computes `exactBucket()` using ARMv8 hardware CRC32 instructions (`__crc32cd(0x9e3779b9u, w0)` + optional `w1` for arity `> 1` + `__crc32cw` for arity `> 3`; portable 64-bit multiply fallback on non-CRC32 CPUs). `kExactCap` is the next power of two `>= 2 * MaxFacts` (`1024` buckets for `512` facts, keeping load factor `<= 0.5`).
2. **Tier 2 (`QueryMode::KeyedIndex`) — `(relation, field[0])` Bucket Chains:** Used automatically when `p0 != kAny` and at least one trailing field is `kAny`. Hashes `(uint64_t(rel) << 32) | key0` via `__crc32cd` into `keyHead_[KeyBuckets]` and walks only live handles in `nextInKey`. Also exposed via zero-cursor fast paths `findFirstKeyed2(rel, key0, outF1)` and `forEachKeyed2(rel, key0, fn)`.
3. **Tier 3 (`QueryMode::RelationScan`) — 4-Row/Cycle ARM64 NEON Chunk Filter:** Used when `p0 == kAny`. Walks only chunks belonging to `relation`. When `c.uniformArity == arity` on ARM64 NEON, `computeChunkMatchMask()` iterates in quads `r = 0, 4, ... < (highWater + 3) & ~3`, skips empty quads via `((active >> r) & 0xFu) == 0u`, evaluates `vceqq_u32` across bound columns, combines masks with `vandq_u32` + `{1, 2, 4, 8}` + `vaddvq_u32`, and stores the matching 64-bit mask in `QueryCursor::scanMask`. Subsequent `next()` calls extract rows in $O(1)$ using `std::countr_zero(mask)` and `mask &= mask - 1u`. (Padding tail slots on quad boundaries are zeroed via `zeroQuadTail()` during insertion/compaction so NEON loads never read uninitialized memory.)

#### Mutation, Tombstone Rehashing & In-Place Compaction
- `assertFact()` rejects out-of-range relation IDs, invalid arities (`0` or `> 4`), duplicates (`findExactSlot != kEmptyHandle`), and full capacity (`totalFacts_ >= MaxFacts`).
- Whenever `tombstones_ > kExactCap / 4u`, `rehashExactTable()` clears tombstones cleanly with zero heap allocation.
- If a relation's tail chunk reaches `highWater == 64` while containing holes (`activeMask != ~0ull`), `compactSingleChunk()` + `rebuildIndices()` packs live rows forward; if `allocChunk()` exhausts `kMaxChunks`, `compactAllChunks()` defragments every relation across the entire database and rebuilds all indices. When `retractFact()` or `retractMatching()` empties a chunk (`activeMask == 0u`), `unlinkAndFreeChunk()` immediately recycles it onto `freeChunkHead_`.

### 2.2 Ahead-of-Time `.htn.json` Transpiler (`htn_compile.py`)

`OrraMetal/Engine/AI/HTN/htn_compile.py` validates and compiles declarative `.htn.json` domain files in `OrraMetal/Game/AI/Domains/` into native C++20 headers under `OrraMetal/Game/AI/Generated/<Name>Htn.hpp`, stamping each generated header with a canonical SHA-256 digest of the source JSON.

```bash
# Compile all .htn.json domains into C++20 headers
Tools/orra htn compile

# CI staleness gate (fails with non-zero exit if generated headers are out of date)
Tools/orra htn check
```

#### Domain Schema v1 & Supported Constructs

| Top-Level Key | Requirement | Constraints & Generated C++20 Output |
|---|---|---|
| `version` | Required | Must equal `1`. |
| `name` | Required | PascalCase identifier (`[A-Z][a-zA-Z0-9_]{0,62}`, no `__`, not reserved). Emits `namespace orra::ai::<name>`. |
| `max_plan_steps` | Optional (`64`) | `[4, 256]`. Emits `kMaxPlanSteps` (array size of `Plan::steps`). |
| `max_depth` | Optional (`16`) | `[2, 64]`. Emits `kMaxPlanDepth` (hard recursion ceiling protecting stack). |
| `max_branches` | Optional (`16`) | `[2, 64]`. Emits `kMaxBranches` (array size of `Plan::branches` for repair). |
| `symbols` | Optional | Map `Name -> uint32_t`. Emits `enum class Symbol : uint32_t`. |
| `relations` | Required | List of `{ name, fields: [1..4] }`. Emits `enum class Relation : uint16_t` + typed `assert<Rel>()` / `retract<Rel>()` inline helpers. |
| `primitives` | Required | List of `{ name, params: [0..4], graph?, message? }`. Emits `enum class Action : uint16_t` + `actionName()`, `actionGraph()`, `actionMessage()`. |
| `tasks` | Required | List of compound tasks `{ name, params: [0..4], methods: [1..16], utility_ordered?, repairable?, subject_param? }`. Emits `enum class TaskId` + `task_<Name>()` templates. |
| `entry_points` | Required | List of `{ name, task, tier: 1|2 }`. Emits `plan<Name>(const WorldState&, Plan&, params..., ByrdTrace* = nullptr, const UtilityContext* = nullptr)`. |

#### Method Step Primitives & Compiler Optimizations
Inside each method (`preconditions`, `let`, `subtasks` or unified `steps` list):
- **`query`:** Queries `WorldState`. Arguments may be constants, symbols, already-bound `$var`, wildcards `*`/`_`, or binding variables `?var`. If `?var` is already in scope, it unifies directly into the query pattern; if `?var` appears twice in one tuple, `htn_compile.py` emits an explicit equality check (`extra_eq`). Ground queries compile directly to `world.containsExact<Arity>(...)`; pure existence checks with wildcards compile to `world.exists(...)`; binding queries allocate a stack `QueryCursor` and emit structured `goto` backtracking labels.
- **`not_exists`:** Negated query (`!world.containsExact<Arity>(...)` if ground, else `!world.exists(...)`). Cannot introduce `?var` bindings.
- **`guard`:** Pure boolean expression over `eq`, `ne`, `lt`, `le`, `gt`, `ge`, `and`, `or`, `not`.
- **`let`:** Pure `uint32_t` arithmetic (`add`, `sub_sat`, `mul`, `min`, `max`) implementing **stateless future-state parameter passing** (e.g., passing `staminaAfter = sub_sat($stamina, 25)` down to subsequent subtasks without ever mutating or cloning `WorldState`!).
- **`task`:** Dispatches a primitive (`plan.push(...)`) or recursively calls `task_<Subtask>(...)` at `depth + 1`.
- **Keyed-Dispatch `switch` Optimization (`_detect_keyed_dispatch`):** When a non-utility-ordered compound task has `>= 2` leading methods all beginning with a ground 2-ary query `Rel($param, CONST_i)` (for example `ActIndividual` dispatching `HasRole($agent, Flanker | Vanguard | Suppressor | Lookout)`), the compiler automatically generates a single $O(1)$ `world.findFirstKeyed2(...)` + `switch` jump table rather than linearly testing every method.
- **Utility-Weighted Method Ordering (`utility_ordered: true`):** Scores methods at runtime against `UtilityContext{ threatPressure, fatigue, spacingCrowding, alertLevel, activeRole, previousMethod }` using linear feature terms (`threat_pressure`, `fatigue`, `stamina_ratio`, `spacing_crowding`, `role_affinity`, `alert_level`), `base`, and `hysteresis` (awarded when `methodIndex == utility->previousMethod`), sorts method indices on the stack, and attempts decomposition in descending utility order.

### 2.3 Stack-Only Prolog Backtracking, Byrd-Box Tracing & Incremental Subtree Repair

Every compiled method saves `entryPlanSize = plan.size` and `entryBranchCount = plan.branchCount`. When any guard, `not_exists`, or downstream compound subtask fails, the planner truncates `plan.size` and `plan.branchCount` back to entry, emits `Port::Redo`, and jumps via `goto` to advance the innermost open `QueryCursor` to its next valid binding.

```mermaid
sequenceDiagram
    participant Ctrl as EncounterController (20 Hz / Event)
    participant Task as task_AssignFlankerBranch
    participant M0 as M[0]: CommitClearFlankSlot
    participant WS as const htn::WorldState
    participant Trace as ByrdTraceBuffer<256>

    Ctrl->>Task: planHerdPlan(..., &trace) -> CALL AssignFlankerBranch(squad=1, flanker=2)
    Task->>Trace: [000] CALL (step=1) AssignFlankerBranch(1, 2)
    Task->>M0: Enter Method 0 (entryPlanSize=1, entryBranchCount=1)
    M0->>Trace: [001] CALL (step=1) M[0]:CommitClearFlankSlot(1, 2)

    M0->>WS: openQuery(FlankSlot, 4, squad=1, kAny, kAny, SlotFree)
    WS-->>M0: next() -> slot=1, zone=101
    M0->>WS: containsExact<1>(ZoneClear, 101)
    WS-->>M0: false (Zone 101 under fire!)

    Note over M0,Trace: Backtrack via goto: rewind planSize=1, advance cursor
    M0->>Trace: [002] REDO (step=1) M[0]:CommitClearFlankSlot(1, 2)
    M0->>WS: next(cur) -> slot=2, zone=102
    M0->>WS: containsExact<1>(ZoneClear, 102)
    WS-->>M0: true (Zone 102 clear!)

    M0->>Trace: [003] CALL/EXIT (step=2) !AssignRole(1, 2, Flanker)
    M0->>Trace: [004] CALL/EXIT (step=3) !ReserveFlankSlot(1, 2, 2)
    M0-->>Task: plan.recordBranch(taskId=AssignFlankerBranch, steps=[1..3), subject=2, zone=102)
    Task->>Trace: [005] EXIT (step=3) AssignFlankerBranch(1, 2)
    Task-->>Ctrl: return true (0 heap allocs)

    Note over Ctrl,WS: Later @ t=16.67 ms: HtnAlertEvent compromises Zone 102!
    Ctrl->>WS: retractZoneClear(world, 102), assertZoneClear(world, 104)
    Ctrl->>Task: repairMatchingBranches(world, herdPlan, kAny, 102, anyFailed, &trace)
    Task->>Trace: [006] CALL (step=1) ~REPAIR:AssignFlankerBranch(1, 2)
    Note over Task: Re-plans ONLY steps [1..3) into stack temp Plan, splices in-place. — Sibling steps [0] (Vanguard) & [3..5] (Suppressor/Lookout/Signal) untouched!
    Task-->>Ctrl: repaired=1, herdPlan.repairCount++ (0 heap allocs)
```

#### Incremental Subtree Plan Repair (`BranchSpan`)
Marking a compound task `"repairable": true` with `"subject_param": "flanker"` and method `"zone_var": "zone"` records a `BranchSpan{ taskId, methodIndex, startStep, stepCount, subjectId, zoneId, paramArity, valid, params[4] }` in `Plan::branches`. When a single zone or actor is invalidated (e.g., wall breached, flanker staggered, cover destroyed), `repairBranch()` or `repairMatchingBranches(world, plan, subjectId, zoneId, anyFailed, &trace, &utility)`:
1. Matches only `BranchSpan` entries whose `subjectId` and/or `zoneId` match (`kAny` acts as wildcard).
2. Re-runs ONLY that task into a stack-allocated temporary `Plan`.
3. Splices the replacement steps into `plan.steps[]`, shifting tail steps and updating downstream `BranchSpan::startStep` offsets cleanly—supporting same-size (`2 → 2`), shrinking (`2 → 1` fallback), or growing splices with **`0` heap allocations**.

#### Byrd-Box Tracing (`Engine/AI/HTN/Trace.hpp`)
`ByrdTraceBuffer<Capacity>` is a power-of-two ring buffer (`default Capacity = 256u`, `using ByrdTrace = ByrdTraceBuffer<256u>;`) storing 40-byte `TraceEvent` records across four classic Prolog ports (`Port::Call`, `Port::Exit`, `Port::Redo`, `Port::Fail`) and four kinds (`TraceKind::Compound`, `TraceKind::Method`, `TraceKind::Primitive`, `TraceKind::Repair`).
- **Zero-Cost Disabled Path:** Generated entry points check `if (trace != nullptr && trace->enabled()) [[unlikely]]` once at the root and instantiate `task_<Root><NullTrace>` when tracing is off, guaranteeing `0 ns` instrumentation penalty on hot paths.
- **Zero-Allocation Formatting:** `trace.format(char* dst, size_t dstCap)` renders an indented ASCII tree directly into a caller-provided stack buffer:
  ```text
  [000] CALL (step=0) CoordinateHerd(1, 900)
  [001] CALL (step=0)   M[0]:FullPackEnvelopment(1, 900)
  [002] CALL (step=1)     AssignFlankerBranch(1, 2)
  [003] REDO (step=1)       M[0]:CommitClearFlankSlot(1, 2)
  [004] EXIT (step=3)     AssignFlankerBranch(1, 2)
  ```

### 2.4 Complete HTN API & Mirrored Configuration Reference

#### `Engine/Config/AI/HTN/world_state_config.json` (`WorldStateConfig`)

| JSON Key | C++ Field | Default | Valid Range | Notes |
|---|---|---|---|---|
| `schema_version` | *(validated)* | `1` | `1` | Strict schema gate. |
| `max_facts` | `maxFacts` | `512` | `[16, 65536]` | Matches default `WorldStateBase<512u, 64u, 512u>`. |
| `max_relations` | `maxRelations` | `64` | `[1, 1024]` | Matches default `MaxRelations = 64u`. |
| `key_buckets` | `keyBuckets` | `512` | `[16, 65536]` | Must be power of two (`static_assert` in `WorldStateBase`). |
| `tombstone_rehash_divisor` | `tombstoneRehashDivisor` | `4` | `[2, 16]` | *Header note:* `WorldStateBase` is compile-time templated and hard-codes `kExactCap / 4u`; `WorldStateConfig` has `fromConfig()` but no `loadDefaultConfig()` wrapper. |

#### `Engine/Config/AI/HTN/trace_config.json` (`TraceConfig`)

| JSON Key | C++ Field | Default | Valid Range | Notes |
|---|---|---|---|---|
| `schema_version` | *(validated)* | `1` | `1` | Strict schema gate. |
| `default_enabled` | `defaultEnabled` | `true` | `bool` | Initial enabled state passed to `ByrdTraceBuffer(bool)`. |
| `ring_capacity` | `ringCapacity` | `1024` | `[16, 65536]` | *Header note:* `using ByrdTrace = ByrdTraceBuffer<256u>` defaults to `256`, whereas `trace_config.json` specifies `1024`; instantiate `ByrdTraceBuffer<1024u>` explicitly when deeper traces are required. |
| `format_buffer_bytes` | `formatBufferBytes` | `4096` | `[256, 65536]` | *Header note:* `formatString()` internally uses `std::array<char, 8192>` (`8192 B`); use `format(buf, cfg.formatBufferBytes)` for bounded stack formatting. |

#### Key `WorldStateBase` & `ByrdTraceBuffer` API Summary

| Method | Signature | Semantics |
|---|---|---|
| `WorldStateBase::clear` | `void clear() noexcept` | Resets index arrays & counts (`~4.5 KiB`) without zeroing untouched chunks. |
| `WorldStateBase::assertFact` | `bool assertFact(uint16_t rel, uint8_t arity, uint32_t f0=0, f1=0, f2=0, f3=0) noexcept` | Inserts deduplicated tuple; triggers rehash/compaction as needed; returns `false` on duplicate or full. |
| `WorldStateBase::retractFact` | `bool retractFact(uint16_t rel, uint8_t arity, uint32_t f0=0, ...) noexcept` | $O(1)$ exact tombstone + key-chain unlink + bit clear + empty-chunk reclamation. |
| `WorldStateBase::retractMatching` | `uint32_t retractMatching(uint16_t rel, uint8_t arity, uint32_t p0=kAny, ...) noexcept` | Wildcard retraction via KeyedIndex (`p0 != kAny`) or NEON RelationScan (`p0 == kAny`). |
| `WorldStateBase::containsExact<A>` | `template<uint8_t A> bool containsExact(uint16_t rel, uint32_t f0, ...) const noexcept` | $O(1)$ CRC32 exact membership test (compile-time arity specialized). |
| `WorldStateBase::findFirstKeyed2` | `bool findFirstKeyed2(uint16_t rel, uint32_t key0, uint32_t& outF1) const noexcept` | $O(1)$ primary-key lookup for arity-2 relations (powers keyed `switch` dispatch). |
| `WorldStateBase::forEachKeyed2` | `template<class Fn> void forEachKeyed2(uint16_t rel, uint32_t key0, Fn&& fn) const noexcept` | Zero-alloc callback iteration over all `col1` bound to `(rel, key0)`. |
| `WorldStateBase::openQuery` / `next` | `QueryCursor openQuery(...) const noexcept` / `bool next(QueryCursor&, array<uint32_t,4>&) const noexcept` | Automatic 3-tier (`Exact` / `KeyedIndex` / `RelationScan`) read-only cursor. |
| `WorldStateBase::exists` | `bool exists(uint16_t rel, uint8_t arity, uint32_t p0=kAny, ...) const noexcept` | Short-circuiting existence check without full enumeration. |
| `WorldStateBase::digest` | `uint64_t digest() const noexcept` | Deterministic 64-bit hash across all active relations and tuples. |
| `ByrdTraceBuffer::record` | `void record(Port, TraceKind, uint16_t taskId, uint16_t methodIdx, uint16_t depth, uint16_t planSize, const char* label, array<uint32_t,4> args={}, uint8_t arity=0) noexcept` | Appends event to circular ring (`O(1)`, branch-predicted skip when disabled). |
| `ByrdTraceBuffer::countPort` | `size_t countPort(Port port) const noexcept` | Counts retained events matching a specific port (e.g., `Port::Redo` backtrack counter). |
| `ByrdTraceBuffer::format` | `size_t format(char* dst, size_t dstCap) const noexcept` | Zero-allocation ASCII trace formatter returning bytes written (excluding NUL). |

---

## 3. `PerceptionSystem` — Dual-Cone Sight, Acoustic Masking, Time-Sliced LOS & Belief Memory

**Header:** `OrraMetal/Engine/AI/Perception.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/perception_config.json` (Registry key: `"AI/Perception"`)

`PerceptionSystem` provides a compact **`296 B/agent`** multi-channel combat perception runtime supporting dual-cone vision, environmental visibility attenuation, inverse-square acoustic masking, direct damage/touch/proximity stimuli, time-sliced round-robin LOS ray budgeting, per-target belief memory with linear velocity extrapolation, non-omniscient squad alert sharing, and direct `htn::WorldState` synchronization. *(For physically modeled 5-sense biology with Smell plumes, Taste aversion, Touch surface temperature, and multi-modal Bayesian cortex fusion, see [ComposableFiveSensesAndCortex.md](Senses/ComposableFiveSensesAndCortex.md).)*

### 3.1 Physical Visibility, Acoustic Masking & Time-Sliced LOS Math

#### Dual-Cone Sight & Environmental Attenuation
Given `PerceptionProfile prof` (shared deduplicated resource) and `PerceptionEnvironment env{ ambientLight01, rainIntensity01, fogDensity01, windIntensity01, ambientNoiseFloorDb }`:

$$\text{lightFactor} = \text{prof.lowLightSensitivity} + (1 - \text{prof.lowLightSensitivity}) \cdot \text{clamp}_{01}(\text{env.ambientLight01})$$
$$\text{rainFactor} = 1 - \text{cfg.rainSightAttenuationMax} \cdot \text{clamp}_{01}(\text{env.rainIntensity01})$$
$$\text{fogFactor} = 1 - \text{cfg.fogSightAttenuationMax} \cdot \text{clamp}_{01}(\text{env.fogDensity01})$$
$$\text{envVisMult} = \text{clamp}(\text{lightFactor} \cdot \text{rainFactor} \cdot \text{fogFactor},\ 0.05,\ 1.0)$$

For each active hostile target (`tgtTeam != agent.teamId`), `syncTargetSoA()` precomputes $\text{vis}_t = \text{clamp}(\text{visibilityScale}_t \cdot (\text{crouched}_t ?\ \text{crouchVisibilityFactor} : 1.0),\ 0.05,\ 2.0)$ into 16-byte-aligned SoA arrays padded to a multiple of 4 (`1e9f` sentinels). During Phase 1, `evaluateAgentBroadphase()` processes **4 targets per ARM64 NEON vector** (`vmlaq_f32`, `vcleq_f32`, `vcgeq_f32`, `vaddvq_u32`):
- **Proximity Sphere:** If $d^2 \le \text{proximityRadiusM}^2$ (`2.2 m` default), accumulates awareness independent of facing:
  $$\text{gain}_{\text{prox}} = \text{proximityGainPerSec} \cdot \left(1 - 0.5 \cdot \frac{d}{\max(0.1,\ R_{\text{prox}})}\right)$$
- **Vertical Frustum Reject:** Rejects if $h^2 > 10^{-6}$ and $\Delta z^2 > \tan^2(\theta_{\text{vert}}) \cdot h^2$ (or $|\Delta z| > R_{\text{prox}}$ directly overhead/underfoot).
- **Foveal Cone:** Effective range $R_{\text{fov}} = \text{fovealRangeM} \cdot \text{envVisMult} \cdot \text{vis}_t$. Inside $\theta_{\text{fov}}$ (`0.45 rad` ≈ `25.8°` half-angle):
  $$\text{gain}_{\text{fov}} = \text{fovealGainPerSec} \cdot \text{envVisMult} \cdot \text{vis}_t \cdot \max\!\left(0.15,\ 1 - 0.60 \frac{d}{\max(0.1,\ R_{\text{fov}})}\right)$$
- **Peripheral Cone:** Effective range $R_{\text{per}} = \text{peripheralRangeM} \cdot \text{envVisMult} \cdot \text{vis}_t$. Inside $\theta_{\text{per}}$ (`1.15 rad` ≈ `65.9°` half-angle):
  $$\text{gain}_{\text{per}} = \text{peripheralGainPerSec} \cdot \text{envVisMult} \cdot \text{vis}_t \cdot \max\!\left(0.10,\ 1 - 0.65 \frac{d}{\max(0.1,\ R_{\text{per}})}\right)$$

Top `max_los_candidates_per_agent` (default `4`, configurable up to `64`) highest-gain sight candidates are retained per agent and insertion-sorted deterministically by `(distCm, targetIdx)` before Phase 2.

#### Acoustic Masking & Weather Noise Floor
Each `AcousticStimulus` (`SoundCategory::{Generic, Footstep, Voice, WeaponImpact, Explosion, GlassBreak, Foliage, Whistle}`) from another team within $\min(\text{stim.maxRangeM}, \text{prof.hearingRangeM})$ is evaluated against the dynamic storm floor:

$$\text{weatherNoiseDb} = \text{env.ambientNoiseFloorDb} + \text{cfg.rainHearingNoiseFloorDb} \cdot \text{rain} + \text{cfg.windHearingNoiseFloorDb} \cdot \text{wind}$$
$$\text{effectiveThresholdDb} = \max(\text{weatherNoiseDb},\ \text{prof.hearingSensitivityDb})$$
$$\text{receivedDb} = \text{stim.loudnessDb} - 20 \log_{10}(\max(1.0,\ d)) - \text{stim.surfaceAttenuationDb}$$
$$\text{snrDb} = \text{receivedDb} - \text{effectiveThresholdDb} > 0 \implies \text{strength} = \text{clamp}_{01}\!\left(\frac{\text{snrDb}}{35.0}\right) \cdot \text{prof.hearingGainScale}$$

#### Four-Phase Deterministic Parallel `tick()` Pipeline
1. **Phase 1 (18C + 4-wide NEON Broadphase):** `evaluateAgentBroadphase()` ages each agent's `LosCacheEntry::ageMs`, runs NEON cone/proximity filtering, sorts LOS candidates, and selects the loudest audible `AcousticStimulus` per agent into disjoint `PerAgentScratch`.
2. **Phase 2 (Time-Sliced Round-Robin LOS Budget):** Starting from `losRoundRobinCursor_`, iterates agents modulo `nAgents` and tests candidates via `LosCallback::test(eye, tgtPos, agentId, targetId)` up to `cfg_.losBudgetPerTick` (`64`). Fresh results upsert into the agent's `losCacheFor(i)` (`ageMs = 0`, `flags = 1 | (clear ? 2 : 0)`). Once `losUsed == budget`, remaining candidates gracefully reuse cached visibility if `cached->ageMs <= 1000u` (1-second stale horizon).
3. **Phase 3 (18C Parallel Belief Integration & FSM):** Decays all active beliefs by $e^{-\text{prof.beliefDecayRate} \cdot \Delta t}$ (deactivating below `0.01`), integrates LOS-confirmed sight, proximity, hearing (creating a belief under `sourceId`, or `0x80000000u` if anonymous, without overwriting a currently visible target's exact position), `DamageStimulus` (`impulse = damageAlertImpulse * clamp(mag, 0.1, 2.0)`, belief confidence `>= 0.90`), `TouchStimulus` (belief confidence `>= 0.80`), and `AlertSharedEvent`s from same-team/same-squad allies within `squad_share_radius_m` (`25.0 m`, boosting awareness up to `0.75 * sh.confidence01`). Updates `awareness01` and steps the 7-state hysteresis FSM.
4. **Phase 4 (Deterministic Event Publish & Next-Tick Squad Share):** Iterates agents `0..nAgents-1` serially to publish `StimulusPerceivedEvent` and `AlertSharedEvent` on `EventBus` in bit-exact order. When an agent first enters `Alert` or `Combat` from a lower state and belongs to a non-zero `squadId`, it stages an `AlertSharedEvent` containing **only its own `primaryAgentBelief()` position and velocity** (scaled by `squad_share_confidence_scale = 0.85`) into `sharedAlertQueue_` for consumption on the **next tick**—strictly preventing instant omniscient player leakage.

### 3.2 Seven-State Alertness Hysteresis State Machine

```mermaid
stateDiagram-v2
    [*] --> Unaware

    Unaware --> Curious : "aw >= 0.15"
    Unaware --> Investigating : "aw >= 0.40"
    Unaware --> Alert : "aw >= 0.70"
    Unaware --> Combat : "aw >= 0.95 (Damage / Close Lock)"

    Curious --> Investigating : "aw >= 0.40"
    Curious --> Alert : "aw >= 0.70"
    Curious --> Combat : "aw >= 0.95"
    Curious --> Unaware : "aw < 0.07 (0.15 - h)"

    Investigating --> Alert : "aw >= 0.70"
    Investigating --> Combat : "aw >= 0.95"
    Investigating --> Curious : "aw < 0.32 (0.40 - h)"

    Alert --> Combat : "aw >= 0.95"
    Alert --> Search : "aw < 0.62 AND hadVisualLock"
    Alert --> Investigating : "aw < 0.62 AND !hadVisualLock"

    Combat --> Search : "!anyDirectSight AND aw < 0.87 (0.95 - h)"

    Search --> Combat : "aw >= 0.95"
    Search --> Alert : "anyDirectSight AND aw >= 0.70"
    Search --> Return : "stateTimer >= searchDurationSec (6.0s) AND aw < 0.62"

    Return --> Curious : "aw >= 0.15"
    Return --> Investigating : "aw >= 0.40"
    Return --> Alert : "aw >= 0.70"
    Return --> Combat : "aw >= 0.95"
    Return --> Unaware : "stateTimer >= returnDurationSec (4.0s) AND aw < 0.07 (clears hadVisualLock)"
```

> **Note on `hysteresis_margin` (`h = 0.08`):** Escalation uses exact configured thresholds (`0.15 / 0.40 / 0.70 / 0.95`), whereas de-escalation requires awareness to fall strictly below `threshold - h` (`0.07 / 0.32 / 0.62 / 0.87`), eliminating rapid state-flicker at cone edges or flickering shadows.

### 3.3 Exact Byte-Offset Layouts (`296 B/agent` Baseline)

Four inline `TargetBelief` structs occupy `128 B` (exact 1 Apple Silicon cache line). Configuring `max_beliefs_per_agent > 4`, `max_los_candidates_per_agent > 4`, or `max_los_cache_per_agent > 4` allocates flat overflow strides (`extraBeliefs_`, `extraLosCandidates_`, `losCachesFlat_`) at construction while leaving `sizeof(PerceptionAgentState) == 188 B` unchanged.

```text
TargetBelief (sizeof == 32 B, trivially copyable; 4 inline = 128 B = 1 cache line)
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field                                                           |
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | uint32_t targetId                                               |
| 0x04 | 12 B   | float    lastKnownPosRaw[3] (world meters)                      |
| 0x10 |  4 B   | float    ageSec (seconds since last confirmed sight/sound/hit)  |
| 0x14 |  6 B   | int16_t  velCmps[3] (+-327.67 m/s at 1 cm/s precision)          |
| 0x1A |  2 B   | uint16_t confQ16 ([0..65535] -> [0.0..1.0])                     |
| 0x1C |  2 B   | uint16_t lastSeenCs (centiseconds, clamped at 65535 = 655.35 s) |
| 0x1E |  1 B   | StimulusChannel lastChannel                                     |
| 0x1F |  1 B   | uint8_t  flags (bit 0: kFlagActive, bit 1: kFlagVisible)        |
+------+--------+-----------------------------------------------------------------+

PerceptionAgentState (188 B) + 4x LosCacheEntry (32 B) + PerAgentScratch (76 B) = 296 B/agent
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field                                                           |
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | uint32_t agentId                                                |
| 0x04 | 12 B   | float    eyePosRaw[3]                                           |
| 0x10 | 12 B   | float    forwardRaw[3]                                          |
| 0x1C | 12 B   | float    lastSoundPosRaw[3]                                     |
| 0x28 |  4 B   | float    awareness01                                            |
| 0x2C |  4 B   | float    stateTimerSec                                          |
| 0x30 |  8 B   | uint16_t profileIdx, teamId, squadId, lastSoundStrengthQ16      |
| 0x38 |  4 B   | AlertState alertState, previousAlertState; SoundCategory; flags |
| 0x3C | 128 B  | std::array<TargetBelief, 4> beliefs                             |
+------+--------+-----------------------------------------------------------------+
```

- **`TargetBelief::predictedPosM(maxExtrapolationSec)`:** Returns `lastKnownPosM() + lastKnownVelMps() * min(ageSec, maxExtrapolationSec)`—allowing agents to lead an escaping target for up to `2.5 s` after LOS break without tracking teleported positions.
- **HTN Bridge (`syncToHtnWorldState`):** Retracts and asserts 4 relations (`PerceptionHtnRelations` defaults):
  - `10` (`seesTarget`, arity 2): `(agentId, targetId)`
  - `11` (`heardStimulus`, arity 3): `(agentId, soundCategory, strengthPermille)`
  - `12` (`lastKnownPos`, arity 4): `(agentId, encodeHtnCoordM(x), encodeHtnCoordM(y), encodeHtnCoordM(z))` (reversible 1 cm signed `int32_t` cast to `uint32_t`)
  - `13` (`alertState`, arity 2): `(agentId, AlertState)`

### 3.4 `PerceptionSystem` API & `perception_config.json` Reference

#### `Engine/Config/AI/perception_config.json` (`PerceptionConfig`)

| JSON Key | C++ Field | Default | Valid Range | Notes |
|---|---|---|---|---|
| `max_agents` | `maxAgents` | `512` | `[1, 1048576]` | Initial reserve for agent SoA/scratch vectors. |
| `max_targets` | `maxTargets` | `128` | `[1, 65536]` | Initial reserve for NEON-padded target arrays. |
| `max_acoustic_events_per_tick` | `maxAcousticEventsPerTick` | `256` | `[1, 65536]` | Fixed queue cap for acoustic, damage, touch, and shared-alert inputs. |
| `los_budget_per_tick` | `losBudgetPerTick` | `64` | `[1, 1048576]` | Max `LosCallback` invocations per tick across all agents. |
| `max_beliefs_per_agent` | `maxBeliefsPerAgent` | `4` | `[1, 128]` | Optional key; `> 4` spills to `extraBeliefs_` (use `findAgentBelief()`/`primaryAgentBelief()`). |
| `max_los_candidates_per_agent` | `maxLosCandidatesPerAgent` | `4` | `[1, 64]` | Optional key; `> 4` spills to `extraLosCandidates_`. |
| `max_los_cache_per_agent` | `maxLosCachePerAgent` | `4` | `[1, 128]` | Optional key; sets stride of `losCachesFlat_`. |
| `curious_threshold` | `curiousThreshold` | `0.15` | `[0.01, 0.99]` | Enforced strictly `< investigating_threshold`. |
| `investigating_threshold` | `investigatingThreshold` | `0.40` | `[0.02, 0.99]` | Enforced strictly `< alert_threshold`. |
| `alert_threshold` | `alertThreshold` | `0.70` | `[0.05, 0.99]` | Enforced strictly `< combat_threshold`. |
| `combat_threshold` | `combatThreshold` | `0.95` | `[0.10, 1.0]` | Combat escalation ceiling. |
| `hysteresis_margin` | `hysteresisMargin` | `0.08` | `[0.0, 0.40]` | Downward transition buffer below each threshold. |
| `search_duration_sec` | `searchDurationSec` | `6.0` | `[0.1, 120.0]` | Fallback Search hold when `PerceptionProfile::searchDurationSec <= 0`. |
| `return_duration_sec` | `returnDurationSec` | `4.0` | `[0.1, 120.0]` | Fallback Return hold when `PerceptionProfile::returnDurationSec <= 0`. |
| `default_belief_decay_rate` | `defaultBeliefDecayRate` | `0.12` | `[0.001, 10.0]` | Baseline reference (*note:* `tick()` reads `PerceptionProfile::beliefDecayRate` directly). |
| `default_max_extrapolation_sec` | `defaultMaxExtrapolationSec` | `2.5` | `[0.0, 30.0]` | Baseline reference (*note:* `syncToHtnWorldState` reads `PerceptionProfile::maxExtrapolationSec`). |
| `rain_sight_attenuation_max` | `rainSightAttenuationMax` | `0.45` | `[0.0, 0.95]` | Max sight range reduction under full rain (`1.0`). |
| `fog_sight_attenuation_max` | `fogSightAttenuationMax` | `0.65` | `[0.0, 0.95]` | Max sight range reduction under full fog (`1.0`). |
| `crouch_visibility_factor` | `crouchVisibilityFactor` | `0.60` | `[0.05, 1.0]` | Target visibility multiplier while crouched. |
| `rain_hearing_noise_floor_db` | `rainHearingNoiseFloorDb` | `28.0` | `[0.0, 100.0]` | Additive storm noise floor (dB) at full rain. |
| `wind_hearing_noise_floor_db` | `windHearingNoiseFloorDb` | `18.0` | `[0.0, 100.0]` | Additive wind noise floor (dB) at full wind. |
| `squad_share_confidence_scale` | `squadShareConfidenceScale` | `0.85` | `[0.1, 1.0]` | Confidence attenuation on shared `AlertSharedEvent` beliefs. |
| `squad_share_radius_m` | `squadShareRadiusM` | `25.0` | `[0.5, 500.0]` | Max squad radio/shout propagation distance. |
| `parallel_min_agents` | `parallelMinAgents` | `32` | `[1, 65536]` | Minimum agents to dispatch Phases 1 & 3 on `allCoreTeam()`. |

#### Important `PerceptionSystem` Methods
- `uint16_t registerProfile(const PerceptionProfile& profile)` — Deduplicates shared profile resource.
- `uint32_t addAgent(uint32_t agentId, V3 eyePosM, V3 forwardM, const PerceptionProfile& profile)` / `addAgentWithProfile(...)` — Returns agent slot index.
- `uint32_t addTarget(const PerceptionTarget& target)` / `setTargetState(slot, posM, velMps, crouched, visibilityScale, active)` — Updates NEON target SoA.
- `submitAcousticStimulus(...)` / `submitDamageStimulus(...)` / `submitTouchStimulus(...)` / `submitSharedAlert(...)` — Zero-alloc per-tick queue pushes (return `false` if queue full).
- `findAgentBelief(agentIdx, targetId)` / `primaryAgentBelief(agentIdx)` / `activeAgentBeliefCount(agentIdx)` — **Always prefer these over `agent(i).beliefs`** when `max_beliefs_per_agent > 4`, because they seamlessly scan both inline slots `[0..3]` and `extraBeliefs_`!

---

## 4. `TacticalQuerySystem` (EQS) & Dynamic Destructible `CoverGraph`

**Header:** `OrraMetal/Engine/AI/TacticalQuery.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/tactical_query_config.json` (Registry key: `"AI/TacticalQuery"`)

`TacticalQuerySystem` evaluates spatial positioning candidates inside **ONE shared reusable SoA `TacticalQueryScratch` pool** (`31 B/candidate` → `~16 KiB` for `512` candidates) using 4-wide ARM64 NEON SIMD + `allCoreTeam()` in **`4.25 µs/query`** (`250+` candidates, `0` allocs, `1T == 18T` bitwise identical).

### 4.1 Four Composable Candidate Generators (`tactical_gen::*`)

`generateCandidates()` populates candidates up to `min(cfg_.maxCandidates, scratch.capacity)` in strict deterministic order:

1. **`tactical_gen::kCoverSegments` (`1u << 2u`):** Iterates intact `CoverGraph` segments within `coverSearchRadiusM` that are free (`occupiedByAgentId == 0 || occupiedByAgentId == requesterAgentId`). Emits $\max(1, \lceil \|\vec{s}_1 - \vec{s}_0\| / \text{coverSampleSpacingM} \rceil)$ standing points offset by `-normalM * coverStandOffM` (`0.65 m`). Scales `baseCoverScore = quality01` by `0.65` if `preferHighCover` is set on low cover (`heightM < highCoverMinHeightM`), and by `1.05` (capped at `1.0`) if `LeanSide::Both`.
2. **`tactical_gen::kFlankingArcs` (`1u << 3u`):** Generates `flankArcRings × 2 × flankPointsPerSide` points symmetrically on left (`side = -1`) and right (`side = +1`) arcs around `threatPosM` spanning $\pm 60^\circ$ (`1.04719755 rad`) to $\pm 175^\circ$ (`3.05432619 rad`) from `threatForwardM` across `[flankRadiusMinM, flankRadiusMaxM]`.
3. **`tactical_gen::kConcentricRings` (`1u << 0u`):** Generates `ringCount × pointsPerRing` points around `originM` across `[ringMinRadiusM, ringMaxRadiusM]`, staggering odd rings by $\pi / \text{pointsPerRing}$.
4. **`tactical_gen::kGridSector` (`1u << 1u`):** Generates 2D grid points across `[-gridHalfExtentM, +gridHalfExtentM]` at `gridSpacingM`, optionally filtered by a directional wedge (`gridForwardM`, `gridSectorHalfAngleRad`).

### 4.2 Ten NEON-Vectorized Evaluators & Ranking Pipeline

`scoreQuad()` evaluates 4 candidates simultaneously in NEON `float32x4_t` registers (`vsqrtq_f32`, `vdivq_f32`, `vmlaq_f32`), checks optional `NavMeshWorld::findPolyAt(candPos)` walkability (`requireWalkableNavMesh`), tests optional `TacticalLosCallback` at `candPos + {0,0,eyeHeightOffsetM}` when `w.lineOfSight != 0`, and computes:

$$S_{\text{total}} = \sum_{k=1}^{10} w_k \cdot s_k \in [0,\ \sum w_k]$$

| Evaluator | `TacticalWeights` Default | Normalized Score $s_k \in [0, 1]$ |
|---|---|---|
| **Line of Sight** | `lineOfSight = 0.25` | `1.0` if `clearLos == spec.preferLos`, else `0.0` |
| **Cover Quality** | `coverQuality = 0.30` | `baseCoverScore * clamp01((cosCov - thresh) / max(0.05, 1 - thresh))`, where `cosCov = -dot(dirThreatToCand_h, coverNormal_h)` |
| **Flanking Angle** | `flankingAngle = 0.25` | `clamp01(0.5 * (1 - dot(dirThreatToCand_h, threatFwd_h)))` (`1.0` directly behind threat) |
| **Preferred Range** | `preferredRange = 0.20` | `max(0, 1 - (max(0, rMin - d3) + max(0, d3 - rMax)) / max(2, rMax))` |
| **Elevation** | `elevation = 0.10` | `0.5 + 0.5 * clamp((z_cand - z_threat) / elevationScaleM, -1, 1)` |
| **Crowding Repulsion** | `crowdingRepulsion = 0.20` | `min_{ally} min(1, d2D(cand, ally) / crowdingRadiusM)` |
| **Shelter Preference** | `shelterPreference = 0.10` | `clamp01(rainIntensity01) * (isSheltered ? 1.0 : 0.0)` |
| **Hazard Avoidance** | `hazardAvoidance = 0.35` | `min_{hz} max(0, 1 - max(0, 1 - d2D / max(0.2, hz.radiusM)) * hz.severity01)` |
| **Travel Distance** | `travelDistance = 0.10` | `max(0, 1 - d2D(cand, origin) / max(ringMax, coverSearch, gridHalf, 1))` |
| **Custom Score** | `customWeight = 0.00` | `clamp01(customEval.score(candPos, idx))` |

> **Thread Safety for Concurrent Callers:** `evaluate(spec, maxThreads)` uses the member `defaultScratch_`. To run multiple independent queries concurrently from separate game threads, pass a thread-local `TacticalQueryScratch` to `evaluateInto(spec, myScratch, maxThreads)` (which is `const noexcept`!).

### 4.3 48-Byte `CoverSegment` Layout & Real-Time Destruction Invalidation

```text
CoverSegment (sizeof == 48 B, trivially copyable; 2.67 segments per 128 B cache line)
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field                                                           |
+------+--------+-----------------------------------------------------------------+
| 0x00 | 12 B   | float    startRaw[3] (segment endpoint A, meters)               |
| 0x0C | 12 B   | float    endRaw[3]   (segment endpoint B, meters)               |
| 0x18 |  4 B   | uint32_t id (auto-assigned monotonic if 0)                      |
| 0x1C |  4 B   | uint32_t structureId (link to DestructionSystem building/wall)  |
| 0x20 |  4 B   | uint32_t occupiedByAgentId (0 = unoccupied)                     |
| 0x24 |  6 B   | int16_t  normalQ15[3] (unit normal defender -> threat)          |
| 0x2A |  2 B   | uint16_t heightCm (wall height in cm; default 120 cm)           |
| 0x2C |  1 B   | uint8_t  qualityQ8 ([0..255] -> [0.0..1.0])                     |
| 0x2D |  1 B   | uint8_t  flags: [0..1] CoverHeight (Low/High/Vantage),          |
|      |        |                 [2..3] LeanSide (None/Left/Right/Both),         |
|      |        |                 [4] kFlagSheltered, [5] kFlagIntact             |
| 0x2E |  2 B   | uint16_t pad                                                    |
+------+--------+-----------------------------------------------------------------+
```

```mermaid
sequenceDiagram
    participant Dest as DestructionSystem
    participant Bus as EventBus
    participant TQS as TacticalQuerySystem / CoverGraph
    participant Agent as Displaced AI Agent

    Dest->>Bus: publish(StructureBreachedEvent{ structureId=700, breachCenterCm, openingAreaM2 })
    TQS->>Bus: consumeDestructionEvents(bus, cursor)
    Note over TQS: halfRad = max(0.5, 0.5*sqrt(area)) + destructionBreachMarginM (0.75m) — Exact 3D slab test against base & top cover edges
    TQS->>TQS: seg.setIntact(false), displaced = seg.occupiedByAgentId, seg.occupiedByAgentId = 0
    TQS->>Bus: publish(CoverInvalidatedEvent{ coverId=101, structureId=700, displacedAgentId=42, midpointM })
    Bus-->>Agent: Displaced agent triggers immediate TacticalQuerySystem::evaluate()
    Agent->>TQS: Re-evaluates surviving intact segments -> occupies Cover 102
```

#### `Engine/Config/AI/tactical_query_config.json` (`TacticalQueryConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_candidates` | `maxCandidates` | `512` | `[16, 1048576]` | Scratch pool candidate capacity (padded to mult of 4). |
| `max_cover_segments` | `maxCoverSegments` | `1024` | `[16, 1048576]` | Initial reserved capacity of `CoverGraph`. |
| `max_top_results` | `maxTopResults` | `16` | `[1, 256]` | Optional key; top-K ranked results returned (`> 16` allocates `TacticalQueryResult::extraTop`). |
| `cover_stand_off_m` | `coverStandOffM` | `0.65` | `[0.1, 5.0]` | Standoff distance behind cover normal. |
| `cover_sample_spacing_m` | `coverSampleSpacingM` | `1.5` | `[0.25, 10.0]` | Spacing between candidate samples along a cover edge. |
| `cover_protection_cos_threshold` | `coverProtectionCosThreshold` | `0.45` | `[0.0, 0.99]` | Minimum cosine alignment toward threat for protection credit. |
| `high_cover_min_height_m` | `highCoverMinHeightM` | `1.65` | `[0.8, 4.0]` | Standing full-cover height threshold. |
| `crowding_radius_m` | `crowdingRadiusM` | `3.0` | `[0.2, 25.0]` | Ally separation radius for repulsion scoring. |
| `elevation_scale_m` | `elevationScaleM` | `4.0` | `[0.5, 50.0]` | Vertical advantage normalization scale. |
| `destruction_breach_margin_m` | `destructionBreachMarginM` | `0.75` | `[0.0, 10.0]` | AABB inflation margin on `StructureBreachedEvent`. |
| `parallel_min_candidates` | `parallelMinCandidates` | `128` | `[16, 65536]` | Candidate count threshold for 18C quad dispatch. |

> **Result Access Note:** Use `res.resultAt(i)` (not `res.top[i]`) whenever `max_top_results > 16`, as indices `0..15` live in inline `top[16]` and indices `16..maxTop-1` live in `extraTop`.

---

## 5. `SquadDirector` — Kuhn-Munkres Hungarian Roles & Fair Attack Token Director

**Header:** `OrraMetal/Engine/AI/SquadDirector.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/squad_director_config.json` (Registry key: `"AI/SquadDirector"`)

`SquadDirector` implements Guerrilla's dual-tier group coordination architecture using **`32 B` `SquadMemberState`** records (`4` members per 128 B cache line) and deduplicated `RoleAffinityTable` resources (`std::array<float, 7>`).

### 5.1 Tier 1: Squad Maneuver State Machine & Optimal Bipartite Role Assignment

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Patrol : "aliveCount > 0 AND !anyMemberAlerted AND !threatKnown"
    Patrol --> AlertCascade : "anyMemberAlerted AND !alertCascadeComplete"
    AlertCascade --> AlertCascade : "maneuverTimerSec < 0.5s (sets alertCascadeComplete at 0.5s)"
    AlertCascade --> Regroup : "casualtyRatio >= 0.45 (alive>=2) OR maxSpread > 28m"
    AlertCascade --> FlushFromCover : "threatKnown AND threatBehindCover"
    AlertCascade --> Pincer : "threatKnown AND !threatBehindCover AND alive >= 2"
    AlertCascade --> Investigate : "else (solo or unconfirmed)"

    Pincer --> FlushFromCover : "threatBehindCover == true"
    FlushFromCover --> Pincer : "threatBehindCover == false AND alive >= 2"
    Pincer --> Regroup : "casualtyRatio >= 0.45 OR maxSpread > 28m"
    FlushFromCover --> Regroup : "casualtyRatio >= 0.45 OR maxSpread > 28m"
    Regroup --> Pincer : "regrouped (spread <= 28m, casualties below threshold)"
    Investigate --> Pincer : "threatKnown AND alive >= 2"
    Pincer --> Patrol : "!anyMemberAlerted AND !threatKnown"
    Regroup --> Idle : "aliveCount == 0"
```

*(Designer scripts may pin any squad to a specific maneuver via `orderManeuver(squadId, SquadManeuver)` and release it via `clearForcedManeuver(squadId)`.)*

#### Exact Role Templates & Kuhn-Munkres Utility Scoring
Each maneuver defines a repeating 6-member role blueprint (`fillManeuverRoleTemplate`):

| `SquadManeuver` | Role Slot 0 | Slot 1 | Slot 2 | Slot 3 | Slot 4 | Slot 5 |
|---|---|---|---|---|---|---|
| `Idle` / `Patrol` | `Lookout` | `Anchor` | `Support` | `Lookout` | `Anchor` | `Support` |
| `Investigate` | `Pursue` | `Lookout` | `Flanker` | `Support` | `Anchor` | `Lookout` |
| `AlertCascade` | `Lookout` | `Pursue` | `Suppressor` | `Flanker` | `Anchor` | `Support` |
| `Pincer` | `Anchor` | `Flanker` | `Flanker` | `Suppressor` | `Pursue` | `Support` |
| `FlushFromCover` | `Suppressor` | `Flanker` | `Anchor` | `Flanker` | `Pursue` | `Support` |
| `Regroup` | `Anchor` | `Support` | `Suppressor` | `Lookout` | `Anchor` | `Support` |

For every `(member i, roleSlot j)` pair up to `n = min(aliveCount, hCap)` (`hCap = clamp(max(maxHungarianMembers, maxMembersPerSquad), 1, 256)`), `evaluateRoleUtility()` computes:
- Base: `affinityProfiles_[m.affinityProfileIdx][role]`
- `Anchor`: `+ 0.45 * health01 + (inCover ? 0.35 : 0) + (isBoss ? 0.50 : 0)`
- `Flanker`: `+ 0.45 * (1 - fatigue01) + 0.10 * clamp(maxSpeedMps / 6.0, 0, 1.5)`
- `Suppressor`: `+ (hasLosToThreat ? 0.55 : -0.15) + (inCover ? 0.25 : 0)`
- `Pursue`: `+ 0.60 * (1 / (1 + 0.1 * distToThreat)) + 0.30 * (1 - fatigue01)`
- `Lookout`: `+ (hasLosToThreat ? 0.40 : 0) + 0.25 * (1 - prox01)`
- `Support`: `+ 0.35 * (1 - health01) + 0.25 * (1 - prox01)`
- **Hysteresis & Hold Lock:** If `m.currentRole == role`, adds `+roleSwitchHysteresisBonus` (`+0.45`); if `m.roleHoldTimerSec() < minRoleHoldSec` (`2.5 s`), adds an extra `+roleHoldLockBonus` (`+1.25`).

`solveHungarianMaxWeight()` runs exact $O(n^3)$ Kuhn-Munkres bipartite matching in `double` precision inside pre-allocated `HungarianScratch` (`0` heap allocs). Members beyond `hCap` (in giant `> 256`-member armies) automatically fall back to deterministic per-member greedy best-role selection.

### 5.2 Tier 2: Fair Attack Token Director (`Melee` / `Ranged` / `Heavy`)

`SquadDirector` arbitrates three independent attack-token pools (`AttackTokenKind::{Melee, Ranged, Heavy}`) so encounters remain intense yet readable and fair:

```mermaid
flowchart TD
    Req["requestAttackToken(agentId, kind, priorityScore, isBossOverride, isTelegraphed, holdDur)"] --> Already{"Agent already holds active lease?"}
    Already -- "Yes" --> Refresh["Refresh max(priority) & max(remainingSec) -> TokenRequestResult::AlreadyHeld"]
    Already -- "No" --> CapZero{"effectiveTokenCapacity(kind) == 0?"}
    CapZero -- "Yes" --> DenyFull1["Return DeniedBudgetFull"]
    CapZero -- "No" --> Cool{"!isBossOverride AND isOnCooldown(agentId)?"}
    Cool -- "Yes" --> DenyCool["Return DeniedCooldown (2.0 s post-release cooldown)"]
    Cool -- "No" --> FreeSlot{"pool.activeCount < cap?"}

    FreeSlot -- "Yes" --> Stag{"!isBossOverride AND globalStaggerTimerSec > 0?"}
    Stag -- "Yes" --> DenyStag["Return DeniedStagger (0.45 s inter-attack stagger)"]
    Stag -- "No" --> Grant["Allocate lease, activeCount++, start stagger if !boss, publish AttackTokenEvent::Granted"]

    FreeSlot -- "No (Budget Full)" --> Victim{"Find lowest-priority UNCOMMITTED non-boss (or any uncommitted if boss) victim lease"}
    Victim -- "Found AND (isBossOverride OR effPrio >= lowestPrio + 0.35)" --> Preempt["Evict victim -> Preempted + Granted events -> TokenRequestResult::PreemptedAndGranted"]
    Victim -- "None eligible or margin too small" --> DenyFull2["Return DeniedBudgetFull"]
```

- **Effective Priority Formula:** `effPriority = priorityScore + (isTelegraphed ? 0.40 : 0.0) + (isBossOverride ? 2.50 : 0.0)`.
- **Effective Capacity Formula:** `min(pool.leases.size(), max(1, lround(baseCap * difficultyScale)))` (`0` if `baseCap == 0`). Call `setDifficultyScale(scale)` (`[0.25, 4.0]`) at runtime to smoothly scale pack aggression without reinitializing.
- **Commit Protection (`commitAttackToken`):** Locks `lease.committed = true` once an attack enters active windup, protecting it from preemption even by a boss override until `releaseAttackToken()` or lease expiration (`token_default_hold_sec = 3.0 s`).
- **32-Byte `SquadMemberState` Layout:** `agentId` (`4 B`), `posRaw[3]` (`12 B`), `squadId` (`2 B`), `affinityProfileIdx` (`2 B`), `healthQ16` (`2 B`), `fatigueQ16` (`2 B`), `maxSpeedCmps` (`2 B`), `roleHoldCs` (`2 B`), `currentRole` (`1 B`), `flags` (`1 B`: Alive / HasLos / InCover / IsBoss), `pad` (`2 B`) = **`32 B`**.
- **HTN Bridge (`syncToHtnWorldState`):** Publishes `HasRole` (`rel 20`, arity 2), `HasAttackToken` (`rel 21`, arity 2), and `SquadState` (`rel 22`, arity 2).

#### `Engine/Config/AI/squad_director_config.json` (`SquadDirectorConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_squads` | `maxSquads` | `64` | `[1, 65536]` | Reserved squad vector capacity. |
| `max_members_per_squad` | `maxMembersPerSquad` | `16` | `[1, 1024]` | Reserve multiplier & minimum Hungarian dimension. |
| `max_hungarian_members` | `maxHungarianMembers` | `16` | `[1, 256]` | Optional key; exact Hungarian solver dimension (`<= 256`). |
| `max_token_holders_per_kind` | `maxTokenHoldersPerKind` | `16` | `[1, 1024]` | Optional key; `TokenPool::leases` capacity per attack kind. |
| `max_token_cooldowns` | `maxTokenCooldowns` | `128` | `[1, 65536]` | Optional key; `TokenPool::cooldowns` capacity per attack kind. |
| `min_role_hold_sec` | `minRoleHoldSec` | `2.5` | `[0.0, 30.0]` | Hold window receiving `role_hold_lock_bonus`. |
| `role_switch_hysteresis_bonus` | `roleSwitchHysteresisBonus` | `0.45` | `[0.0, 10.0]` | Sticky bonus for retaining current role. |
| `role_hold_lock_bonus` | `roleHoldLockBonus` | `1.25` | `[0.0, 10.0]` | Extra lock bonus during initial `min_role_hold_sec`. |
| `regroup_casualty_ratio` | `regroupCasualtyRatio` | `0.45` | `[0.05, 0.99]` | Lost-member ratio triggering `Regroup` (when `alive >= 2`). |
| `regroup_spread_radius_m` | `regroupSpreadRadiusM` | `28.0` | `[2.0, 500.0]` | Max distance from squad centroid triggering `Regroup`. |
| `difficulty_scale` | `difficultyScale` | `1.0` | `[0.25, 4.0]` | Dynamic multiplier on melee/ranged/heavy token capacities. |
| `melee_token_base_capacity` | `meleeTokenBaseCapacity` | `2` | `[0, 1024]` | Base simultaneous melee attackers. |
| `ranged_token_base_capacity` | `rangedTokenBaseCapacity` | `2` | `[0, 1024]` | Base simultaneous ranged attackers. |
| `heavy_token_base_capacity` | `heavyTokenBaseCapacity` | `1` | `[0, 1024]` | Base simultaneous heavy attackers. |
| `token_default_hold_sec` | `tokenDefaultHoldSec` | `3.0` | `[0.1, 30.0]` | Lease TTL when `holdDurationSec <= 0`. |
| `token_post_release_cooldown_sec` | `tokenPostReleaseCooldownSec` | `2.0` | `[0.0, 30.0]` | Per-agent wait before reacquiring same token kind. |
| `token_global_reissue_delay_sec` | `tokenGlobalReissueDelaySec` | `0.45` | `[0.0, 10.0]` | Global stagger window after non-boss grant. |
| `preempt_priority_margin` | `preemptPriorityMargin` | `0.35` | `[0.0, 10.0]` | Required priority lead to preempt an uncommitted holder. |
| `telegraphed_priority_bonus` | `telegraphedPriorityBonus` | `0.40` | `[0.0, 10.0]` | Priority bonus for clearly telegraphed attacks. |
| `boss_priority_bonus` | `bossPriorityBonus` | `2.50` | `[0.0, 20.0]` | Priority bonus for `isBossOverride = true` requests. |

---
## 6. 18-Core `CrowdSteeringSystem` — Reciprocal Mass-Weighted ORCA & Jacobi PBD

**Header:** `OrraMetal/Engine/AI/CrowdSteering.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/crowd_steering_config.json` (Registry key: `"AI/CrowdSteering"`)

`CrowdSteeringSystem` solves high-density local collision avoidance, lane/corridor adherence, physical turn/acceleration bounds, and non-penetration projection for **512 dense converging agents in `0.366 ms`** across 18 Apple Silicon cores with **`0` overlaps**, **`0` steady-state heap allocations**, **`69 B/agent`** pure SoA storage, and **100% bitwise identical `1T == 18T` `stateDigest()`**.

### 6.1 Reciprocal Mass-Weighted ORCA Half-Plane Formulation

Rather than treating a `500 kg` armored juggernaut and a `65 kg` scout symmetrically (`50/50` velocity split), OrraMetal computes reciprocal mass responsibility $\alpha_{ij}$ using deduplicated `32 B` `CrowdKinematics` profiles (`invMass = massKg > 1e-4f ? 1.0f / massKg : 0.0f`; `massKg == 0` denotes an infinite-mass kinematic obstacle):

$$\alpha_{ij} = \begin{cases} 0.0 & m_i^{-1} = 0 \\ 1.0 & m_j^{-1} = 0 \\ \text{clamp}\!\left(\frac{m_i^{-1}}{m_i^{-1} + m_j^{-1}},\ \alpha_{\min},\ 1 - \alpha_{\min}\right) & \text{otherwise} \end{cases}$$

where $\alpha_{\min} = \text{cfg.minMassResponsibility}$ (`0.08`). Notice $\alpha_{ij} + \alpha_{ji} = 1.0$ holds identically for every pair $(i, j)$, preserving ORCA's exact mathematical collision-avoidance guarantee while letting heavy enemies cleave through crowds smoothly.

For each neighbor $j$ among the closest `max_neighbors` (`16`, up to `256`):
- Combined safety radius: $R_{ij} = (r_i + r_j) \cdot \text{safetyMarginScale}$ (`1.04`).
- Relative position $\vec{p}_{ij} = \vec{p}_j - \vec{p}_i$ and relative velocity $\vec{v}_{ij} = \vec{v}_i - \vec{v}_j$.
- **Non-colliding ($d^2 > \max(R_{ij}^2, 10^{-8})$):** Projects $\vec{w} = \vec{v}_{ij} - \tau^{-1}\vec{p}_{ij}$ (with $\tau = \max(\Delta t, \text{timeHorizonSec})$) onto the truncated velocity-obstacle boundary (cut-off circle when $\vec{w}\cdot\vec{p}_{ij} < 0$ and $(\vec{w}\cdot\vec{p}_{ij})^2 > R_{ij}^2\|\vec{w}\|^2$, otherwise left or right tangent leg chosen via $\det(\vec{p}_{ij}, \vec{w}) > 0$).
- **Already overlapping ($d^2 \le R_{ij}^2$):** Switches horizon to $\Delta t^{-1}$ to resolve interpenetration in one step, breaking exact zero-distance degeneracies deterministically via golden-angle separation (`agentId[i] * 2.3999632 rad`).
- Half-plane origin: $\text{line.point} = \vec{v}_i + \alpha_{ij}\vec{u}$.

### 6.2 Three-Phase Deterministic `step(dtSec, maxThreads)` Architecture

```mermaid
sequenceDiagram
    participant Caller as Game / AiRuntimeWorld
    participant Hash as 4096-Bucket Spatial Hash
    participant Team as 18-Core allCoreTeam()
    participant SoA as 69 B/agent SoA Arrays

    Caller->>Hash: rebuildSpatialHash() (serial O(N), 3.0m cells)
    Caller->>Team: Phase 1: parallelForDeterministic (or Dynamic if workerScratch > 32 lines)
    loop Every Agent i (Read-Only pos/vel -> Write newVel/heading)
        Team->>Hash: Gather up to max_gather_candidates (96..2048)
        Team->>Team: 4-Wide NEON squared-dist cull -> insertion-sort closest max_neighbors
        Team->>Team: Build mass-weighted ORCA half-planes + Corridor pull + Right-hand bias
        Team->>Team: Solve 2D LP (linearProgram2 + infeasible linearProgram3 fallback)
        Team->>SoA: Clamp accel, speed, turnRate -> write newVelX/Y & headingX/Y
    end

    Caller->>Team: Phase 2: parallelForDeterministic (Commit & Integrate)
    Team->>SoA: vel = newVel, pos += vel * dtSec

    loop separation_iterations (default 4)
        Caller->>Hash: rebuildSpatialHash()
        Caller->>Team: Phase 3a: computeJacobiSeparation(i) (read-only pos -> corrX/Y)
        Caller->>Team: Phase 3b: parallel apply pos += corr (1T == 18T exact!)
    end
```

#### Corridor Lookahead, Right-Hand Bias & Kinematic Constraints
- **Optional Sparse `SteeringCorridor`:** Agents attached to a `SteeringCorridor{ startM, endM, halfWidthM, active }` project `futurePos = pi + pref * corridorLookaheadSec` (`0.65 s`) onto segment `[startM, endM]`. If lateral distance exceeds `usableHalfW = max(0.05, halfWidthM - radius)`, an inward restoring velocity `(latDist - usableHalfW) * corridorPullGain` (`2.5`) is added to `pref` prior to LP solving.
- **Right-Hand Passing Bias:** When `|pref| > 1e-3`, shifts `pref` rightward by `rightPerp * (rightHandBiasScale * maxSpeedMps)` (`0.015 * maxSpeed`) to break symmetric head-on deadlocks organically.
- **Kinematic Limits & Turn-Coupled Slowdown:** Clamps `||solvedVel - vi|| <= maxAccelMps2 * dt`, clamps speed to `maxSpeedMps`, and rotates `heading` by at most `maxTurnRateRadS * dt`. When the requested turn exceeds `maxTurnRateRadS * dt`, velocity aligns to `nextHeading` scaled by `0.35 + 0.65 * max(0, dot(desiredDir, nextHeading))` so agents bank into turns rather than crab-sliding sideways.
- **Why `1T == 18T` Is 100% Bitwise Exact:**
  1. Phase 1 reads immutable `pos`/`vel` and writes exclusively to `newVel[i]` and `heading[i]`.
  2. Neighbor insertion-sort breaks distance ties by `(d2, j)`.
  3. Phase 3 Jacobi PBD computes simultaneous overlap push-outs into `corrX[i]/corrY[i]` (damped by `min(1.0, 1.35 / hitCount)`), applying `pos += corr` only after a barrier—never mutating neighbor positions mid-pass!
  4. `stateDigest()` hashes exact IEEE-754 bit patterns of `(posX, posY, velX, velY, headingX, headingY)` (canonicalizing `-0.0f` to `+0.0f`) via 64-bit FNV-1a for deterministic lockstep/regression verification.

### 6.3 Exact 69 B/Agent SoA Layout & `crowd_steering_config.json`

| SoA Vectors | Type | Bytes / Agent | Notes |
|---|---|---|---|
| `agentId_` | `uint32_t` | `4 B` | Logical external agent ID |
| `posX_, posY_, posZ_` | `3 × float` | `12 B` | World meters (`posZ_` preserved intact) |
| `velX_, velY_` | `2 × float` | `8 B` | Committed planar velocity |
| `prefVelX_, prefVelY_` | `2 × float` | `8 B` | Preferred goal velocity set by gameplay/HTN/EQS |
| `headingX_, headingY_` | `2 × float` | `8 B` | Unit planar heading (race-free private write) |
| `newVelX_, newVelY_` | `2 × float` | `8 B` | Phase 1 double-buffer velocity output |
| `corrX_, corrY_` | `2 × float` | `8 B` | Phase 3 Jacobi PBD position correction |
| `agentNext_` | `int32_t` | `4 B` | Intrusive spatial-hash chain link |
| `agentCellX_, agentCellY_` | `2 × int16_t` | `4 B` | Cached spatial cell coords (`±32767`) |
| `kinematicsIdx_, corridorIdx_` | `2 × uint16_t` | `4 B` | Shared `CrowdKinematics` & sparse corridor handles |
| `active_` | `uint8_t` | `1 B` | Active flag (`0` skips hash, ORCA, PBD) |
| **Total (`bytesPerAgent()`)** | **20 vectors** | **`69 B`** | Plus `32 B` per deduplicated `CrowdKinematics` |

#### `Engine/Config/AI/crowd_steering_config.json` (`CrowdSteeringConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_agents` | `maxAgents` | `1024` | `[16, 1048576]` | Initial SoA reserve capacity. |
| `spatial_cell_size_m` | `spatialCellSizeM` | `3.0` | `[0.5, 256.0]` | 2D spatial hash grid cell width. |
| `max_neighbors` | `maxNeighbors` | `16` | `[1, 256]` | Closest neighbors turned into ORCA half-planes (`> 32` pre-allocates `OrcaWorkerScratch`). |
| `max_gather_candidates` | `maxGatherCandidates` | `96` | `[8, 2048]` | Optional key; max spatial-hash candidates gathered (`> 96` uses `OrcaWorkerScratch`). |
| `safety_margin_scale` | `safetyMarginScale` | `1.04` | `[1.0, 2.0]` | Radius safety multiplier inside ORCA cones. |
| `right_hand_bias_scale` | `rightHandBiasScale` | `0.015` | `[0.0, 0.5]` | Rightward passing bias as fraction of `maxSpeedMps`. |
| `min_mass_responsibility` | `minMassResponsibility` | `0.08` | `[0.0, 0.5]` | Floor/ceiling (`[min, 1-min]`) on finite-mass split. |
| `corridor_lookahead_sec` | `corridorLookaheadSec` | `0.65` | `[0.05, 10.0]` | Lookahead time for corridor lateral containment. |
| `corridor_pull_gain` | `corridorPullGain` | `2.5` | `[0.0, 50.0]` | Proportional inward pull gain outside corridor wall. |
| `separation_iterations` | `separationIterations` | `4` | `[0, 128]` | Jacobi PBD passes guaranteeing `0` overlaps. |
| `separation_padding_m` | `separationPaddingM` | `0.005` | `[0.0, 1.0]` | Minimum clearance gap enforced by Jacobi PBD (`5 mm`). |
| `parallel_min_agents` | `parallelMinAgents` | `32` | `[1, 65536]` | Agent count threshold for `allCoreTeam()` dispatch. |

---

## 7. Weather-Reactive `SmartObjectRegistry`

**Header:** `OrraMetal/Engine/AI/SmartObjects.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/smart_objects_config.json` (Registry key: `"AI/SmartObjects"`)

`SmartObjectRegistry` manages living-world activity slots (`SmartObjectKind::{Generic, Bench, PatrolPost, Shrine, Doorway, RainShelter, LookoutPerch, Campfire, Workstation}`) at **`60 B/slot`** with hierarchical `engine::gameplay::TagBitset` filtering, circular 24-hour time-of-day suitability, weather/storm eviction, and **lock-free atomic CAS claiming** safe for concurrent 18-core parallel queries (`0` double-claims, `0` steady-state allocations).

### 7.1 60 B/Slot Resource/Instance Layout & Atomic Reservation Model

Heavy authoring metadata (`offeredTags`, `requiredUserTags`, `blockedUserTags`, `WeatherSuitability`, `baseDesirability`, `defaultDurationSec`, `kind`) lives once per deduplicated `SmartObjectTemplate`. Each world instance stores only `40 B` + a `12 B` atomic `ReservationState` + `8 B` spatial hash metadata (`slotNext_` `4 B`, `slotCellX_/Y_` `4 B`) = **`60 B/slot`**:

```text
SmartObjectSlotInstance (sizeof == 40 B, trivially copyable)
+------+--------+-----------------------------------------------------------------+
| Off  | Size   | Field                                                           |
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | uint32_t slotId (auto-monotonic if 0)                           |
| 0x04 |  4 B   | uint32_t objectId (owning prop/furniture ID)                    |
| 0x08 | 12 B   | float    activityPosRaw[3] (world meters)                       |
| 0x14 |  6 B   | int16_t  entryOffCm[3] (cm offset from activityPos, +-327.67 m) |
| 0x1A |  6 B   | int16_t  exitOffCm[3]  (cm offset from activityPos, +-327.67 m) |
| 0x20 |  2 B   | int16_t  activityYawQ13 (yawRad * 8192)                         |
| 0x22 |  2 B   | uint16_t templateIdx (index into deduplicated templates_)       |
| 0x24 |  1 B   | uint8_t  enabled                                                |
| 0x25 |  3 B   | uint8_t  pad[3]                                                 |
+------+--------+-----------------------------------------------------------------+

ReservationState (sizeof == 12 B, lock-free atomic per slot)
+------+--------+-----------------------------------------------------------------+
| 0x00 |  4 B   | std::atomic<uint32_t> ownerAgentId (0 = free)                   |
| 0x04 |  4 B   | std::atomic<uint32_t> generation (monotonic CAS ABA guard)      |
| 0x08 |  4 B   | std::atomic<float>    expiresAtSec                              |
+------+--------+-----------------------------------------------------------------+
```

### 7.2 Suitability Predicates, Scoring Formula & Storm Eviction

- **Circular 24-Hour Time-of-Day (`WeatherSuitability::isSuitable`):** Normalizes `tod = fmod(timeOfDayHours, 24.0)` into `[0, 24)`. When `minTimeOfDayHours <= maxTimeOfDayHours` (daytime window, e.g., `6.0..18.0`), requires `tod in [min, max]`; when `minTimeOfDayHours > maxTimeOfDayHours` (overnight wrap-around, e.g., `20.0..6.0`), accepts `tod >= 20.0 || tod <= 6.0`. Also checks `rain in [minRain, maxRain]` and `windSpeedMps <= windToleranceMps`.
- **O(1) GameplayTag Bitset Filtering (`matchesPredicate`):** Requires `tpl.offeredTags.containsAll(q.requiredSlotTags)`, `q.userTags.containsAll(tpl.requiredUserTags)`, and `!q.userTags.intersects(tpl.blockedUserTags)`, plus `requireSheltered` if requested.
- **Slot Scoring Formula (`scoreSlot`):**
  $$S = \text{baseDesirability} - d \cdot \text{distancePenaltyPerMeter} + \text{rainDesirabilityBonus} \cdot \text{rain} + B_{\text{storm}} + B_{\text{kind}}$$
  where when `stormActive || rain >= stormShelterThreshold` (`0.40`):
  - Sheltered slots (`isSheltered || kind == RainShelter`) gain `+$stormShelterBonus * max(rain, 0.5)` (`+3.0 * max(rain, 0.5)`).
  - Exposed slots lose `-$exposedRainPenalty * max(rain, 0.5)` (`-2.5 * max(rain, 0.5)`).
  - Ties break deterministically by lowest `slotId`.
- **18-Core Lock-Free Contention Retry (`findAndClaimBestSlot` / `findAndClaimBatchParallel`):** Runs up to `8` attempts of `findBestSlot()` → atomic CAS `tryClaim()` (`compare_exchange_strong(0 -> agentId, acq_rel)`). If two threads race for the same bench or shelter, the loser immediately re-queries and claims the next-best free slot with **0 double-claims**.
- **Expiration & Weather Eviction:** `tickExpirations(simTimeSec, &bus)` CAS-releases leases where `simTimeSec >= expiresAtSec` (emitting `SmartObjectAction::Expired`); `tickWeatherInvalidation(env, &bus)` CAS-evicts occupants whose active slot became unsuitable under rising rain/wind (emitting `SmartObjectAction::WeatherEvicted`).

#### `Engine/Config/AI/smart_objects_config.json` (`SmartObjectsConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_slots` | `maxSlots` | `2048` | `[16, 1048576]` | Pre-allocated fixed capacity of atomic `reservations_` & slots. |
| `spatial_cell_size_m` | `spatialCellSizeM` | `12.0` | `[1.0, 512.0]` | 2048-bucket 2D spatial hash cell size (meters). |
| `default_claim_duration_sec` | `defaultClaimDurationSec` | `15.0` | `[0.5, 86400.0]` | Fallback claim duration when query & template durations are `0`. |
| `distance_penalty_per_meter` | `distancePenaltyPerMeter` | `0.04` | `[0.0, 5.0]` | Linear score penalty per meter from query origin. |
| `storm_shelter_threshold` | `stormShelterThreshold` | `0.40` | `[0.05, 1.0]` | Rain threshold activating storm shelter bonus / exposed penalty. |
| `storm_shelter_bonus` | `stormShelterBonus` | `3.0` | `[0.0, 20.0]` | Desirability boost for sheltered slots in storms. |
| `exposed_rain_penalty` | `exposedRainPenalty` | `2.5` | `[0.0, 20.0]` | Desirability penalty for exposed slots in storms. |
| `parallel_min_requests` | `parallelMinRequests` | `16` | `[1, 65536]` | Batch query size threshold to dispatch on `allCoreTeam()`. |

---

## 8. `ArchetypeBuilder`, `AiRuntimeWorld` Facade & Live `DebugDraw` Visualizer

**Header:** `OrraMetal/Engine/AI/ArchetypeBuilder.hpp` (`namespace engine::ai`)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/archetype_builder_config.json` (Registry key: `"AI/ArchetypeBuilder"`)

### 8.1 Fluent `ArchetypeBuilder` & Strict `tryBuild()` Validation

`EnemyArchetypeResource` is a single trivially-copyable immutable blueprint capturing `PerceptionProfile`, `TacticalWeights`, engagement range band (`preferredRangeMinM/MaxM`, `preferHighCover`), `RoleAffinityTable`, combat token posture (`primaryAttackToken`, `attackPriorityBonus`, `bossTokenOverride`), kinematics (`eyeHeightM`, `radiusM`, `massKg`, `maxSpeedMps`, `maxAccelMps2`, `maxTurnRateRadS`, `neighborDistM`, `timeHorizonSec`), `smartObjectTags`, `htnDomainId`, and `debugColorRgba8`.

`ArchetypeBuilder("Name")` provides fluent chaining (`withId`, `withTeam`, `withPerception`, `withSight`, `withHearing`, `withTacticalWeights`, `withPreferredRange`, `withRoleAffinity`, `withCombatPosture`, `withKinematics`, `withAvoidance`, `withSmartObjectTags`, `withSmartObjectTag`, `withHtnDomain`, `withDebugColor`) and validates invariants via `tryBuild()` returning `engine::fx::Result<EnemyArchetypeResource, ArchetypeError>`:
- `ArchetypeError::EmptyName`: Empty name string.
- `ArchetypeError::InvalidKinematics`: `radiusM <= 0`, non-finite radius/mass/speed, `massKg < 0`, `maxSpeedMps < 0`, `maxAccelMps2 <= 0`, or `maxTurnRateRadS <= 0`.
- `ArchetypeError::InvalidPerception`: Negative sight ranges or non-positive half-angles.
- `ArchetypeError::InvalidTacticalRange`: Negative `preferredRangeMinM` or `preferredRangeMaxM < preferredRangeMinM`.
- `ArchetypeError::ArchetypeCapacityFull` / `ArchetypeNotFound`: Returned by `ArchetypeRegistry::registerArchetype()`.

### 8.2 `AiRuntimeBundleConfig`, `AiAgentHandle` (24 B) & `AiRuntimeWorld`

- **`AiRuntimeBundleConfig::loadAllFromRegistry(ConfigRegistry&)`:** Atomically loads all 6 mirrored core AI configs (`Perception`, `TacticalQuery`, `SquadDirector`, `CrowdSteering`, `SmartObjects`, `ArchetypeBuilder`), failing loudly with formatted diagnostics if any file is invalid.
- **`AiAgentHandle` (`24 B`, trivially copyable):** Stores `{ agentId, archetypeId, entity, perceptionSlot, squadMemberSlot, crowdSlot, valid, pad }` returned by `world.spawnAgent(archetypeId, posM, forwardM, squadIdOverride, entity)`.
- **`makeTacticalQueryForAgent(handle, threatPosM, threatForwardM)`:** Pre-populates a `TacticalQuerySpec` directly from the agent's live `CrowdSteeringSystem` position and shared `EnemyArchetypeResource` weights, range band, high-cover preference, and eye height.
- **`memoryReport()`:** Returns exact `AiMemoryReport` (`bytesPerAgentPerception = 296`, `bytesPerAgentSquad = 32`, `bytesPerAgentCrowd = 69`, `bytesPerAgentHandle = 24`, `bytesPerAgentTotal = 421`, `bytesPerCoverSegment = 48`, `bytesPerSmartObjectSlot = 60`, `tacticalScratchPoolBytes`, `totalRuntimeBytes`).

### 8.3 Live `DebugDraw` Overlay Specification (`world.drawDebug(dd, opts)`)

Zero-allocation debug rendering controlled by `AiDebugOverlayOptions`:

| Toggle Flag | Primitives Emitted | Color Legend (`engine::telemetry`) |
|---|---|---|
| `drawVisionCones` | Foveal & peripheral horizontal cone arcs (`debug_vision_cone_segments` clamped `[3, 32]`) | Foveal = AlertState color (`Green`=Unaware, `Yellow`=Curious, `Orange`=Investigating, `Magenta`=Alert, `Red`=Combat, `Cyan`=Search, `Blue`=Return); Peripheral = `White` |
| `drawBeliefTrails` | Sightline `eye -> LKP`, extrapolation arrow `LKP -> predicted`, prediction sphere (`r=0.25m`) | Sightline = `Red` (currently visible) / `Yellow` (memory); Extrapolation arrow = `Orange`; Prediction sphere = `Red` |
| `drawTacticalHeatmap` | AABBs (`0.36 × 0.36 × 0.12 m`) for up to `debug_max_heatmap_points` (`256`) valid EQS samples | Normalized gradient red-brown `(240,55,65)` (low score) → bright green `(50,235,65)` (best score) |
| `drawCoverSegments` | Base/top cover bars + `0.8 m` normal arrow (`Green`), or red `X` (`DebugCategory::Destruction`) | Intact sheltered = `Blue`; Intact unsheltered = `Cyan`; Breached = `Red X` |
| `drawSquadLines` | Centroid-to-member lines (`Magenta`), role label text at `z+2.0m` (`White`), attack-token halo sphere at `z+2.2m` (`Red`, `DebugCategory::Combat`) | Identifies active melee/ranged/heavy token holders at a glance |
| `drawSmartObjects` | Activity box (`0.7 m` cube) + entry arrow + exit arrow (`White`) | Claimed = `Orange`; Free sheltered = `Blue`; Free exposed = `Green` |

#### `Engine/Config/AI/archetype_builder_config.json` (`ArchetypeBuilderConfig`)

| JSON Key | C++ Field | Default | Valid Range | Purpose |
|---|---|---|---|---|
| `max_archetypes` | `maxArchetypes` | `128` | `[1, 65536]` | Reserved `ArchetypeRegistry` capacity. |
| `max_world_agents` | `maxWorldAgents` | `512` | `[1, 1048576]` | Max live handles in `AiRuntimeWorld::agents_`. |
| `default_eye_height_m` | `defaultEyeHeightM` | `1.60` | `[0.1, 50.0]` | Fallback eye height if archetype lookup fails. |
| `debug_world_scale` | `debugWorldScale` | `1.0` | `[0.01, 1000.0]` | Default DebugDraw coordinate scale. |
| `debug_vision_cone_segments` | `debugVisionConeSegments` | `8` | `[3, 256]` | Arc tessellation (*note:* `drawVisionCone()` clamps runtime segments to `[3, 32]`). |
| `debug_max_heatmap_points` | `debugMaxHeatmapPoints` | `256` | `[16, 65536]` | Max EQS heatmap boxes rendered per `drawDebug()`. |

---

## 9. Complete Production C++20 Recipes

### Recipe 1: Unified 4-Agent Encirclement Pack (`AiRuntimeWorld` + Compiled HTN + EQS + Dynamic Destruction + Storm Shelter)

```cpp
#include "Engine/AI/ArchetypeBuilder.hpp"
#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Game/AI/Generated/OrraEncounterHtn.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"

using namespace engine::ai;
using namespace engine::core;
using namespace engine::events;
using namespace engine::gameplay;
using namespace engine::telemetry;
using namespace engine::world::destruction;

void runUnifiedPackEncounter( ConfigRegistry& cfgReg, EventBus& bus, DebugDraw& dd ) {
    // 1. Load all 6 strict JSON configs via ConfigRegistry (fails loudly on schema/range error)
    auto bundle = requireConfigOrThrow( AiRuntimeBundleConfig::loadAllFromRegistry( cfgReg ) );
    AiRuntimeWorld world( bundle );
    world.registerEvents( bus ); // Registers & subscribes StructureBreachedEvent + WeatherTransitionEvent

    GameplayTagRegistry tagReg;
    const auto tGuard   = tagReg.registerTag( "Faction.Guard" ).value();
    const auto tShelter = tagReg.registerTag( "Activity.Shelter.Rain" ).value();

    // 2. Author & validate two deduplicated EnemyArchetypeResource blueprints
    auto flankerArch = ArchetypeBuilder( "HarbourFlanker" )
        .withTeam( /*teamId=*/2u, /*defaultSquadId=*/1u )
        .withSight( 28.0f, 0.45f, 16.0f, 1.15f, 0.65f, 0.40f )
        .withHearing( 32.0f, 30.0f, 0.90f )
        .withPreferredRange( 3.5f, 10.0f, /*preferHighCover=*/false )
        .withRoleAffinity( SquadRole::Flanker, 2.4f )
        .withRoleAffinity( SquadRole::Pursue, 1.6f )
        .withCombatPosture( AttackTokenKind::Melee, /*priorityBonus=*/0.25f, /*bossOverride=*/false )
        .withKinematics( 0.38f, 68.0f, 5.2f, 14.0f, 7.5f, 1.62f )
        .withAvoidance( 6.0f, 1.8f )
        .withSmartObjectTag( tagReg, "Faction.Guard"_gtag )
        .withHtnDomain( 1u )
        .withDebugColor( kColorYellow )
        .tryBuild();

    auto anchorArch = ArchetypeBuilder( "BulwarkAnchor" )
        .withTeam( 2u, 1u )
        .withSight( 24.0f, 0.40f, 14.0f, 1.05f )
        .withPreferredRange( 2.0f, 6.5f, /*preferHighCover=*/true )
        .withRoleAffinity( SquadRole::Anchor, 2.8f )
        .withCombatPosture( AttackTokenKind::Heavy, 0.60f, /*bossOverride=*/true )
        .withKinematics( 0.55f, 240.0f, 3.2f, 8.0f, 4.2f, 1.85f )
        .withSmartObjectTag( tagReg, "Faction.Guard"_gtag )
        .withHtnDomain( 1u )
        .withDebugColor( kColorOrange )
        .tryBuild();

    if ( !flankerArch || !anchorArch )
        return;

    const uint32_t flankerId = world.registerArchetype( flankerArch.value() ).value();
    const uint32_t anchorId  = world.registerArchetype( anchorArch.value() ).value();

    // 3. Spawn 4 pack members (total per-agent footprint = 421 B/agent)
    std::array<AiAgentHandle, 4> pack = {
        world.spawnAgent( anchorId,  V3{ 10.f,  0.f, 0.f }, V3{ -1.f, 0.f, 0.f }, 1u ),
        world.spawnAgent( flankerId, V3{ 12.f,  4.f, 0.f }, V3{ -1.f, 0.f, 0.f }, 1u ),
        world.spawnAgent( flankerId, V3{ 12.f, -4.f, 0.f }, V3{ -1.f, 0.f, 0.f }, 1u ),
        world.spawnAgent( flankerId, V3{ 14.f,  0.f, 0.f }, V3{ -1.f, 0.f, 0.f }, 1u ),
    };

    // Register player (Nell) as perception target on team 1
    world.perception().addTarget( PerceptionTarget{
        .targetId = 900u, .posM = V3{ 0.f, 0.f, 1.6f }, .velMps = V3{ 1.5f, 0.f, 0.f },
        .visibilityScale = 1.0f, .teamId = 1u, .crouched = false, .active = true
    } );

    // Add destructible cover segments & a rain shelter smart object
    world.tactical().coverGraph().addSegment( CoverSegment::make(
        /*segId=*/101u, V3{ 6.f, -2.5f, 0.f }, V3{ 6.f, 2.5f, 0.f }, V3{ -1.f, 0.f, 0.f },
        /*heightM=*/1.85f, /*quality=*/1.0f, CoverHeight::High, LeanSide::Both,
        /*structId=*/500u, /*occupiedBy=*/pack[0].agentId, /*sheltered=*/true, /*intact=*/true ) );

    SmartObjectSlotDesc shelter{};
    shelter.kind = SmartObjectKind::RainShelter;
    shelter.activityTransform.posM = V3{ 16.f, 6.f, 0.f };
    shelter.entryTransform.posM    = V3{ 15.f, 6.f, 0.f };
    shelter.exitTransform.posM     = V3{ 15.f, 6.f, 0.f };
    shelter.offeredTags            = tagReg.ancestorMask( tShelter );
    shelter.requiredUserTags.set( tGuard.bit );
    shelter.suitability.isSheltered = true;
    world.smartObjects().addSlot( shelter );

    // 4. Simulation tick (0 steady-state heap allocations!)
    htn::WorldState htnWs{};
    auto losFn = []( V3 /*from*/, V3 /*to*/, uint32_t /*obs*/, uint32_t /*tgt*/ ) noexcept { return true; };

    AiWorldTickParams tickParams{};
    tickParams.perceptionEnv = { .ambientLight01 = 0.85f, .rainIntensity01 = 0.10f };
    tickParams.los           = LosCallback::bind( losFn );
    tickParams.eventBus      = &bus;
    tickParams.simTimeNs     = 16'666'667ull;
    tickParams.htnWorldState = &htnWs;
    tickParams.maxThreads    = 0u; // All 18 M5 Max cores

    world.tick( 1.0f / 60.0f, 1.0f / 60.0f, tickParams );
    bus.flush();

    // 5. Evaluate EQS for Flanker 1 & feed preferred velocity into CrowdSteeringSystem
    TacticalQuerySpec eqs = world.makeTacticalQueryForAgent( pack[1], V3{ 0.f, 0.f, 0.f }, V3{ 1.f, 0.f, 0.f } );
    eqs.generatorMask = tactical_gen::kCoverSegments | tactical_gen::kFlankingArcs;
    const TacticalQueryResult eqsRes = world.tactical().evaluate( eqs );
    if ( eqsRes.valid ) {
        const V3 cur  = world.crowd().position( pack[1].crowdSlot );
        const V3 goal = eqsRes.best().posM;
        const V2 dir{ goal.x - cur.x, goal.y - cur.y };
        const float len = std::hypot( dir.x, dir.y );
        if ( len > 0.1f )
            world.crowd().setPreferredVelocity( pack[1].crowdSlot, dir * ( 4.8f / len ) );
    }

    // 6. Request & commit fair melee attack token for BulwarkAnchor (boss override)
    const TokenRequestResult tok = world.squads().requestAttackToken(
        pack[0].agentId, AttackTokenKind::Heavy, /*priority=*/1.2f,
        /*isBossOverride=*/true, /*isTelegraphed=*/true, /*holdSec=*/2.5f, &bus, tickParams.simTimeNs );
    if ( tok == TokenRequestResult::Granted || tok == TokenRequestResult::PreemptedAndGranted ) {
        world.squads().commitAttackToken( pack[0].agentId, AttackTokenKind::Heavy );
    }

    // 7. Render live zero-alloc DebugDraw overlays & check exact memory telemetry
    world.drawDebug( dd, AiDebugOverlayOptions{} );
    const AiMemoryReport mem = world.memoryReport(); // mem.bytesPerAgentTotal == 421 B
    (void)mem;
}
```

### Recipe 2: Lifted High-Capacity Overrides (Zero Steady-State Allocations Above Inline Defaults)

When a large-scale siege or boss raid requires capacities exceeding inline cache-line defaults (`> 4` beliefs/agent, `> 16` Hungarian squad members, `> 16` token holders, `> 32` ORCA neighbors, `> 16` EQS top results), configure the `*Config` structs **before** constructing the systems so all overflow pools are reserved upfront:

```cpp
#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/TacticalQuery.hpp"

using namespace engine::ai;

void runHighCapacitySiegeOverrides() {
    // 1. 40-member squad solved by exact 40x40 Kuhn-Munkres Hungarian + 24 simultaneous melee tokens
    SquadDirectorConfig sqCfg{};
    sqCfg.maxSquads                 = 8u;
    sqCfg.maxMembersPerSquad        = 40u;
    sqCfg.maxHungarianMembers       = 40u;  // Up to 256 exact; > 256 falls back cleanly to greedy
    sqCfg.maxTokenHoldersPerKind    = 32u;  // Up to 1024
    sqCfg.meleeTokenBaseCapacity    = 24u;
    sqCfg.tokenGlobalReissueDelaySec = 0.0f;
    SquadDirector squads( sqCfg );          // Pre-allocates HungarianScratch(40) + 32 lease slots -> 0 tick allocs

    // 2. 12 beliefs & 12 LOS cache/candidate slots per agent (spills cleanly to extraBeliefs_)
    PerceptionConfig pCfg{};
    pCfg.maxAgents                 = 64u;
    pCfg.maxTargets                = 64u;
    pCfg.maxBeliefsPerAgent        = 12u;   // Up to 128; ALWAYS query via perc.findAgentBelief()!
    pCfg.maxLosCandidatesPerAgent  = 12u;   // Up to 64
    pCfg.maxLosCachePerAgent       = 12u;   // Up to 128
    PerceptionSystem perc( pCfg );

    // 3. 48 ORCA neighbors & 160 gather candidates per agent (pre-allocates per-worker OrcaWorkerScratch)
    CrowdSteeringConfig cCfg{};
    cCfg.maxAgents           = 512u;
    cCfg.maxNeighbors        = 48u;         // > 32 triggers pre-allocated workerScratch_ in ctor
    cCfg.maxGatherCandidates = 160u;        // > 96 triggers pre-allocated workerScratch_ in ctor
    CrowdSteeringSystem crowd( cCfg );

    // 4. Top-24 ranked EQS results (indices 0..15 inline, 16..23 in extraTop -> read via res.resultAt(i))
    TacticalQueryConfig tqCfg{};
    tqCfg.maxCandidates = 1024u;
    tqCfg.maxTopResults = 24u;              // Up to 256
    TacticalQuerySystem tq( tqCfg );

    // Verify accessors on lifted capacities
    (void)squads; (void)perc; (void)crowd; (void)tq;
}
```

### Recipe 3: Compiled HTN Planning, Byrd-Box Trace Inspection & Surgical Subtree Repair

```cpp
#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Game/AI/Generated/OrraEncounterHtn.hpp"

#include <cstdio>

void planAndSurgicallyRepairFlanker() {
    using namespace engine::ai::htn;
    using namespace orra::ai::OrraEncounter;

    WorldState world{};
    assertAlertLevel( world, 1u, uint32_t( Symbol::AlertCombat ) );
    for ( uint32_t a = 1u; a <= 4u; ++a )
        assertSquadMember( world, 1u, a );
    assertWeaponReady( world, 1u, uint32_t( Symbol::WeaponDrawn ) );
    assertFlankSlot( world, 1u, /*slot=*/1u, /*zone=*/101u, uint32_t( Symbol::SlotFree ) ); // Zone 101 NOT clear
    assertFlankSlot( world, 1u, /*slot=*/2u, /*zone=*/102u, uint32_t( Symbol::SlotFree ) ); // Zone 102 clear
    assertZoneClear( world, 102u );

    Plan herdPlan{};
    ByrdTraceBuffer<1024u> deepTrace( true ); // Matches trace_config.json ring_capacity=1024 if needed
    ByrdTrace trace( true );                  // Default 256-slot ring used by generated entry points

    // Initial Tier-1 pack plan (automatically backtracks past Slot 1 / Zone 101 onto Slot 2 / Zone 102)
    if ( planHerdPlan( world, herdPlan, /*squad=*/1u, /*target=*/900u, &trace ) ) {
        char asciiBuf[4096]{}; // Zero heap allocation trace formatting
        trace.format( asciiBuf, sizeof( asciiBuf ) );
        std::printf( "Initial HTN Byrd-Box Trace (Redos=%zu):\n%s\n",
                     trace.countPort( Port::Redo ), asciiBuf );
    }

    // Dynamic world change: Zone 102 is breached/compromised; Zone 104 (Slot 4) opens!
    retractZoneClear( world, 102u );
    assertFlankSlot( world, 1u, /*slot=*/4u, /*zone=*/104u, uint32_t( Symbol::SlotFree ) );
    assertZoneClear( world, 104u );

    bool anyFailed = false;
    trace.clear();
    // Surgical splice: re-plans ONLY the Flanker branch referencing Zone 102 (0 allocs, siblings bit-identical!)
    const uint32_t repaired = repairMatchingBranches(
        world, herdPlan, /*subjectId=*/kAny, /*zoneId=*/102u, anyFailed, &trace );
    (void)repaired;
    (void)deepTrace;
}
```

---

## 10. Diagnostics, Verification & Troubleshooting Playbook

### 10.1 Failure Diagnosis Table

| Symptom | Root Cause | Diagnostic Verification | Concrete Fix |
|---|---|---|---|
| **`PerceptionSystem` agents miss targets behind others when `max_beliefs_per_agent > 4`** | Reading `ps.agent(i).beliefs[k]` directly only inspects the 4 inline slots and ignores `extraBeliefs_`. | Check `ps.activeAgentBeliefCount(i)` vs `ps.agent(i).beliefs`. | Always use `ps.findAgentBelief(i, targetId)` and `ps.primaryAgentBelief(i)`—they transparently traverse both inline `[0..3]` and `extraBeliefs_`. |
| **Sight never escalates even in clear daylight with valid cone** | Time-sliced `los_budget_per_tick` (`64`) starved by too many agents, OR `LosCallback` returns `false`, OR `target.teamId == agent.teamId`. | Inspect `ps.lastTickLosChecks()`, verify `target.teamId != agent.teamId`, toggle `drawVisionCones` + `drawBeliefTrails`. | Increase `los_budget_per_tick` in `perception_config.json`, raise `max_los_cache_per_agent`, or filter targets by relevance. |
| **`PerceptionSystem::setConfig()` didn't expand belief or queue capacities** | `setConfig()` updates `cfg_` thresholds/tunables in place without reallocating `losCachesFlat_`, `extraBeliefs_`, or stimulus queues. | Check `PerceptionSystem` constructor vs `setConfig()` (`Perception.hpp:1138, 1178`). | Construct `PerceptionSystem(cfg)` with the desired capacities up front rather than shrinking/growing capacities via `setConfig()`. |
| **EQS `TacticalQueryResult` appears truncated at 16 results despite `max_top_results = 24`** | Reading `res.top[i]` instead of `res.resultAt(i)`. | `res.top` is fixed `std::array<ScoredCandidate, 16>`; overflow lives in `res.extraTop`. | Access all ranked candidates via `res.resultAt(i)` for `i < res.topCount`. *(Note: `max_top_results > 16` allocates `extraTop` inside `evaluateInto`.)* |
| **Destroyed wall still chosen as valid cover** | `TacticalQuerySystem::registerEvents(bus)` not called, `StructureBreachedEvent` not drained via `consumeDestructionEvents()`, or `cover.structureId` mismatched. | Enable `drawCoverSegments` (intact = cyan/blue, breached = red X) and check `world.lastCoverInvalidations()`. | Ensure `world.registerEvents(bus)` runs before `bus.publish(...)` and `AiWorldTickParams::consumeEventBusWeatherAndDestruction = true`. |
| **Squad members oscillate roles every few frames** | `min_role_hold_sec`, `role_switch_hysteresis_bonus`, or `role_hold_lock_bonus` tuned too low relative to rapidly changing `hasLosToThreat`/`inCover` flags. | Subscribe to `SquadRoleAssignedEvent` and count transitions per second. | Keep `min_role_hold_sec >= 2.0 s`, `role_switch_hysteresis_bonus >= 0.45`, and `role_hold_lock_bonus >= 1.25`. |
| **Attack tokens denied unexpectedly even with free slots** | `TokenRequestResult::DeniedStagger` (`token_global_reissue_delay_sec = 0.45 s` active) or `DeniedCooldown` (`2.0 s` post-release cooldown). | Log the returned `TokenRequestResult` enum (`AlreadyHeld` / `DeniedCooldown` / `DeniedStagger` / `DeniedBudgetFull`). | For boss interruptions, set `isBossOverride = true`; for coordinated volley bursts, lower `token_global_reissue_delay_sec` in `squad_director_config.json`. |
| **`CrowdSteeringSystem` shows `countOverlaps() > 0` in extreme choke points** | `separation_iterations` set too low (`0..1`) or `spatial_cell_size_m` much smaller than `2 * maxAgentRadiusM` causing gather truncation at `max_gather_candidates`. | Check `cs.countOverlaps(1e-3f)` and inspect agent radii vs `spatial_cell_size_m`. | Keep `separation_iterations >= 4`, set `spatial_cell_size_m >= 3.0 * medianRadius`, and lift `max_gather_candidates` if >96 agents pack into one neighborhood. |
| **Parallel `CrowdSteeringSystem` diverges from 1T** | Caller mutates `pos`/`vel` concurrently from another thread during `step()`, or `maxNeighbors > 32` uses dynamic range scheduling with shared external state. | Compare `cs1.stateDigest()` vs `cs18.stateDigest()`. | Never mutate `CrowdSteeringSystem` during `step()`; verified `1T == 18T` exact for `512` agents in `AiRuntimeTest` Suite 5. |
| **HTN `repairMatchingBranches()` leaves a branch untouched** | Task missing `"repairable": true` or method missing `"zone_var": "zone"` in `.htn.json`, or `Plan::branches` hit `max_branches` (`16`). | Inspect `plan.branchCount` and `plan.branches[i].zoneId` / `subjectId`. | Mark repairable tasks with `"repairable": true`, `"subject_param"`, and `"zone_var"`, raise `max_branches` if needed, and re-run `htn_compile.py`. |
| **`ConfigRegistry` rejects edited JSON at startup** | Strict validation caught an unknown/typo key (`UnknownKey`), wrong `schema_version` (`SchemaVersionMismatch`), or non-monotonic thresholds (`RangeViolation`: `curious < investigating < alert < combat`). | Print `res.error().format()` directly—includes exact file path, key name, and rule violated. | Fix the exact JSON key/range against the tables in Sections 2–8; never bypass `finishStrict()`. |

### 10.2 Verified Header-vs-Config Alignment Notes

Engineers maintaining configs or extending core AI headers should be aware of these exact behaviors verified directly against live headers and JSON files on disk:
1. **`Engine/AI/HTN/Trace.hpp` vs. `trace_config.json`:** `trace_config.json` sets `ring_capacity = 1024` and `format_buffer_bytes = 4096`, whereas the convenience alias `using ByrdTrace = ByrdTraceBuffer<256u>` compiles a `256`-entry ring and `formatString()` uses an `8192 B` internal array. Pass an explicit `ByrdTraceBuffer<1024u>` and `format(buf, cfg.formatBufferBytes)` when matching JSON sizing strictly.
2. **`Engine/AI/HTN/WorldState.hpp` vs. `world_state_config.json`:** `WorldStateBase<512u, 64u, 512u>` is compile-time templated and hard-codes `kExactCap / 4u` for tombstone rehashing rather than consuming `WorldStateConfig::tombstoneRehashDivisor` dynamically; neither `WorldStateConfig` nor `TraceConfig` defines a `loadDefaultConfig(ConfigRegistry&)` helper.
3. **`Engine/AI/Perception.hpp` vs. `perception_config.json`:** `default_belief_decay_rate` (`0.12`) and `default_max_extrapolation_sec` (`2.5`) are validated into `PerceptionConfig`, while `PerceptionSystem::tick()` and `syncToHtnWorldState()` read per-archetype `PerceptionProfile::beliefDecayRate` and `PerceptionProfile::maxExtrapolationSec` directly (unlike `searchDurationSec`/`returnDurationSec`, which fall back to `cfg_` when `prof.* <= 0`).
4. **`Engine/AI/ArchetypeBuilder.hpp` vs. `archetype_builder_config.json`:** `fromConfig()` accepts `debug_vision_cone_segments` in `[3, 256]`, while `drawVisionCone()` clamps rendered segments to `[3, 32]` to cap line-buffer vertex pressure.
5. **`Engine/AI/SmartObjects.hpp` vs. `smart_objects_config.json`:** `SmartObjectEnvironment::fromWeatherEvent()` sets `stormActive = (ev.stormActive != 0 || ev.rainIntensity >= 0.45f)`, while `SmartObjectsConfig::stormShelterThreshold` defaults to `0.40f` (both trigger storm scoring in `scoreSlot()`).
6. **`SquadDirector::memoryFootprintBytes()` & `CrowdSteeringSystem::memoryFootprintBytes()`:** Report core per-member / per-agent storage accurately (`32 B/member`, `69 B/agent`); dynamic `std::vector` scratch pools (`tokenPools_`, `hungarian_`, and lifted `CrowdSteeringSystem::workerScratch_`) are allocated once at construction outside the per-instance formula.

---

## Appendix A: Complete Verbatim Struct, Enum, EventBus & Method Reference

### A.1 `Engine/AI/Perception.hpp` (`namespace engine::ai`)

#### Enums
- `AlertState : uint8_t`: `Unaware = 0`, `Curious = 1`, `Investigating = 2`, `Alert = 3`, `Combat = 4`, `Search = 5`, `Return = 6` (`alertStateName(AlertState)`).
- `StimulusChannel : uint8_t`: `None = 0`, `SightFoveal = 1`, `SightPeripheral = 2`, `Hearing = 3`, `Damage = 4`, `Touch = 5`, `Proximity = 6`, `SharedAlert = 7`.
- `SoundCategory : uint8_t`: `Generic = 0`, `Footstep = 1`, `Voice = 2`, `WeaponImpact = 3`, `Explosion = 4`, `GlassBreak = 5`, `Foliage = 6`, `Whistle = 7`.

#### EventBus Payloads (`PerceptionSystem::registerEvents(bus)`)
- **`StimulusPerceivedEvent`** (`kRingCapacity = 256u`, trivially copyable): `{ uint32_t observerId, uint32_t sourceId, float posM[3], float strength01, StimulusChannel channel, SoundCategory soundCategory, AlertState alertState, uint8_t pad }`.
- **`AlertSharedEvent`** (`kRingCapacity = 256u`, trivially copyable): `{ uint32_t senderId, uint32_t targetId, uint16_t squadId, uint16_t teamId, float senderPosM[3], float reportedPosM[3], float reportedVelMps[3], float confidence01, AlertState senderState, uint8_t pad[3] }`.

#### Core Data Structs & Defaults
| Struct | Key Fields & Defaults |
|---|---|
| `PerceptionEnvironment` | `ambientLight01 = 1.0f`, `rainIntensity01 = 0.0f`, `fogDensity01 = 0.0f`, `windIntensity01 = 0.0f`, `ambientNoiseFloorDb = 20.0f` |
| `PerceptionProfile` | `fovealRangeM = 28.0f`, `fovealHalfAngleRad = 0.45f`, `peripheralRangeM = 16.0f`, `peripheralHalfAngleRad = 1.15f`, `verticalHalfAngleRad = 0.65f`, `fovealGainPerSec = 1.80f`, `peripheralGainPerSec = 0.75f`, `lowLightSensitivity = 0.35f`, `hearingRangeM = 30.0f`, `hearingSensitivityDb = 32.0f`, `hearingGainScale = 0.85f`, `proximityRadiusM = 2.2f`, `proximityGainPerSec = 2.50f`, `damageAlertImpulse = 1.0f`, `alertnessDecayPerSec = 0.14f`, `beliefDecayRate = 0.12f`, `searchDurationSec = 6.0f`, `returnDurationSec = 4.0f`, `maxExtrapolationSec = 2.5f`, `teamId = 1u`, `squadId = 0u` |
| `PerceptionTarget` | `targetId = 0u`, `posM{}`, `velMps{}`, `visibilityScale = 1.0f`, `teamId = 0u`, `crouched = false`, `active = true` |
| `AcousticStimulus` | `sourceId = 0u`, `posM{}`, `loudnessDb = 65.0f`, `maxRangeM = 35.0f`, `surfaceAttenuationDb = 0.0f`, `category = SoundCategory::Generic`, `sourceTeamId = 0u` |
| `DamageStimulus` | `victimAgentId = 0u`, `attackerId = 0u`, `sourcePosM{}`, `magnitude01 = 1.0f` |
| `TouchStimulus` | `observerAgentId = 0u`, `sourceId = 0u`, `contactPosM{}`, `strength01 = 0.75f` |
| `PerceptionHtnRelations` | `seesTarget = 10u`, `heardStimulus = 11u`, `lastKnownPos = 12u`, `alertState = 13u` |
| `LosCallback` | Function pointer `bool(*)(void* ctx, V3 fromM, V3 toM, uint32_t observerId, uint32_t targetId) noexcept` + `LosCallback::bind(callable)` |

#### Complete `PerceptionSystem` Public Methods
| Method | Purpose |
|---|---|
| `explicit PerceptionSystem(const PerceptionConfig& cfg = {})` | Reserves SoA arrays, LOS cache strides, overflow belief/candidate strides, and per-tick queues. |
| `void reserve(size_t maxAgents, size_t maxTargets)` | Pre-allocates internal containers for zero steady-state allocations. |
| `uint16_t registerProfile(const PerceptionProfile&)` | Deduplicates profile via `std::memcmp` and returns shared `uint16_t` index. |
| `uint32_t addAgent(uint32_t id, V3 eye, V3 fwd, const PerceptionProfile&)` | Registers/deduplicates profile and spawns agent; returns slot index. |
| `uint32_t addAgentWithProfile(uint32_t id, V3 eye, V3 fwd, uint16_t profIdx, uint16_t team, uint16_t squad)` | Fast spawn using already-registered profile index. |
| `uint32_t addTarget(const PerceptionTarget&)` | Appends target and extends NEON-padded SoA buffers. |
| `void setAgentPose(uint32_t slot, V3 eyePosM, V3 forwardM) noexcept` | Updates observer eye position and normalized forward vector. |
| `void setAgentActive(uint32_t slot, bool active) noexcept` | Toggles agent participation in broadphase, LOS, and belief updates. |
| `void setTargetState(uint32_t slot, V3 pos, V3 vel, bool crouched=false, float vis=1.f, bool active=true) noexcept` | Updates live target kinematics and visibility flags. |
| `bool submitAcousticStimulus / submitDamageStimulus / submitTouchStimulus / submitSharedAlert(...) noexcept` | Appends per-tick stimuli into pre-sized queues (returns `false` if full). |
| `void tick(float dtSec, const PerceptionEnvironment&, LosCallback={}, EventBus*=nullptr, SimTimeNs=0, DomainId=kGlobalDomain, uint32_t maxThreads=0) noexcept` | Runs full 4-phase deterministic NEON + 18C perception step (`0` heap allocs). |
| `void syncToHtnWorldState(htn::WorldState&, const PerceptionHtnRelations& = {}) const noexcept` | Exports `SeesTarget`, `HeardStimulus`, `LastKnownPos`, `AlertState` tuples (`0` allocs). |
| `const TargetBelief* primaryAgentBelief(size_t agentIdx) const noexcept` | Returns highest-confidence active belief across inline + overflow slots. |
| `const TargetBelief* findAgentBelief(size_t agentIdx, uint32_t targetId) const noexcept` | Finds active belief for `targetId` across inline + overflow slots. |
| `uint32_t activeAgentBeliefCount(size_t agentIdx) const noexcept` | Counts active beliefs for `agentIdx`. |
| `static constexpr size_t bytesPerAgentInstance() noexcept` | Returns baseline `296 B` (`188 + 32 + 76`). |
| `size_t memoryFootprintBytes() const noexcept` | Exact runtime bytes including overflow arrays and queues. |
| `agentCount() / profileCount() / targetCount() / agent(slot) / profileOf(slot) / target(slot) / lastTickLosChecks()` | Zero-overhead inspection accessors. |

---

### A.2 `Engine/AI/TacticalQuery.hpp` (`namespace engine::ai`)

#### Enums, Bitmasks & EventBus Payloads
- `CoverHeight : uint8_t`: `Low = 0`, `High = 1`, `Vantage = 2`.
- `LeanSide : uint8_t`: `None = 0`, `Left = 1`, `Right = 2`, `Both = 3`.
- `tactical_gen` bitmasks: `kConcentricRings = 1u<<0`, `kGridSector = 1u<<1`, `kCoverSegments = 1u<<2`, `kFlankingArcs = 1u<<3`, `kAll = 0xFu`.
- `CoverInvalidatedEvent` (`kRingCapacity = 128u`, trivially copyable): `{ uint32_t coverId, uint32_t structureId, uint32_t displacedAgentId, float midpointM[3] }`.

#### Core Structs & Methods
| Type / Method | Details |
|---|---|
| `CoverSegment::make(...)` | Constructs 48-byte quantized cover segment (`startM`, `endM`, `normalM`, `heightM=1.2f`, `quality01=1.f`, `CoverHeight=Low`, `LeanSide=Both`, `structId=0`, `occupiedBy=0`, `sheltered=false`, `intact=true`). |
| `CoverGraph::addSegment(CoverSegment)` | Adds cover segment, auto-assigning monotonic `id` if `0`. |
| `CoverGraph::invalidateCoverInBounds(minM, maxM, bus, simTimeNs, domain)` | Marks segments intersecting AABB (base or top edge) non-intact, clears occupant, emits `CoverInvalidatedEvent`. |
| `CoverGraph::invalidateCoverByStructure(structureId, bus, ...)` | Invalidates all cover linked to `structureId`. |
| `CoverGraph::consumeDestructionEvents(bus, cursor, marginM, ...)` | Drains `StructureBreachedEvent`s and invalidates cover inside breach radius + margin. |
| `CoverGraph::occupy(segIdx, agentId)` / `release(segIdx, agentId)` | Exclusive single-agent cover occupancy claim/release. |
| `TacticalQuerySpec` | `requesterAgentId`, `originM`, `threatPosM`, `threatForwardM`, `generatorMask`, ring params (`2..14 m`, `3×12`), grid params (`10 m`, `2.5 m`), flank params (`4..10 m`, `2×6/side`), `coverSearchRadiusM = 18.0f`, `preferredRangeMinM/MaxM = 3..10 m`, `eyeHeightOffsetM = 1.5f`, `rainIntensity01`, `preferLos`, `preferHighCover`, `requireWalkableNavMesh`, `weights`, `allyPositions`, `hazards`, `los`, `customEval`, `navMesh`. |
| `TacticalQueryResult` | `top[16]`, `extraTop`, `topCount`, `evaluatedCount`, `valid`, `best()`, `resultAt(i)`, `resultAtMut(i)`. |
| `TacticalQuerySystem::evaluate(spec, maxThreads=0)` | Evaluates using internal `defaultScratch_` (not concurrent across caller threads). |
| `TacticalQuerySystem::evaluateInto(spec, scratch, maxThreads=0) const` | Thread-safe `const` evaluation into caller-owned `TacticalQueryScratch`. |
| `TacticalQuerySystem::scratchPoolBytes()` / `memoryFootprintBytes()` | Exact memory telemetry (`CoverGraph::bytesPerSegment() == 48u`). |

---

### A.3 `Engine/AI/SquadDirector.hpp` (`namespace engine::ai`)

#### Enums & EventBus Payloads (`SquadDirector::registerEvents(bus)`)
- `SquadRole : uint8_t`: `Unassigned = 0`, `Lookout = 1`, `Flanker = 2`, `Suppressor = 3`, `Anchor = 4`, `Pursue = 5`, `Support = 6`, `Count = 7` (`squadRoleName()`).
- `SquadManeuver : uint8_t`: `Idle = 0`, `Patrol = 1`, `Investigate = 2`, `Pincer = 3`, `FlushFromCover = 4`, `Regroup = 5`, `AlertCascade = 6` (`squadManeuverName()`).
- `AttackTokenKind : uint8_t`: `Melee = 0`, `Ranged = 1`, `Heavy = 2`, `Count = 3`.
- `AttackTokenEventAction : uint8_t`: `Granted = 0`, `Released = 1`, `Expired = 2`, `Preempted = 3`.
- `TokenRequestResult : uint8_t`: `Granted = 0`, `AlreadyHeld = 1`, `PreemptedAndGranted = 2`, `DeniedCooldown = 3`, `DeniedStagger = 4`, `DeniedBudgetFull = 5`.
- `SquadRoleAssignedEvent` (`kRingCapacity = 256u`): `{ agentId, squadId, previousRole, newRole, assignmentScore }`.
- `SquadManeuverEvent` (`kRingCapacity = 128u`): `{ squadId, previousManeuver, newManeuver, aliveMembers, focalPosM[3] }`.
- `AttackTokenEvent` (`kRingCapacity = 256u`): `{ agentId, preemptedAgentId, kind, action, pad, priorityScore }`.

#### Complete `SquadDirector` Public Methods
| Method | Purpose |
|---|---|
| `uint16_t registerAffinityProfile(const RoleAffinityTable&)` | Deduplicates 7-float affinity resource (`std::memcmp`). |
| `uint32_t addMember(const SquadMemberDesc&)` | Registers member (`32 B` `SquadMemberState`), ensures squad exists, increments `peakMemberCount`. |
| `void setMemberAffinityProfile(uint32_t agentId, const RoleAffinityTable&)` | Dynamically swaps an agent's shared role affinity profile. |
| `SquadMemberState* findMember(uint32_t agentId)` | Locates live member by `agentId` (`nullptr` if absent). |
| `void setSquadThreat(uint16_t squadId, V3 threatPos, bool known, bool behindCover=false, bool anyAlerted=false)` | Updates squad tactical situation; clearing `anyAlerted` resets `alertCascadeComplete`. |
| `void orderManeuver(uint16_t squadId, SquadManeuver)` / `clearForcedManeuver(uint16_t squadId)` | Designer override pinning or releasing a squad's maneuver. |
| `void setDifficultyScale(float scale)` / `difficultyScale()` / `tokenCapacity(kind)` / `activeTokenCount(kind)` | Dynamic token budget inspection and difficulty scaling `[0.25, 4.0]`. |
| `bool hasAttackToken(uint32_t agentId, AttackTokenKind)` | Checks whether `agentId` currently holds an active lease of `kind`. |
| `TokenRequestResult requestAttackToken(uint32_t agentId, AttackTokenKind, float prio, bool boss=false, bool telegraphed=false, float holdSec=0, EventBus*=nullptr, ...)` | Requests/renews/preempts attack token subject to cooldown, stagger, commit lock, and margin rules. |
| `bool commitAttackToken(uint32_t agentId, AttackTokenKind)` | Locks active lease against mid-swing preemption. |
| `bool releaseAttackToken(uint32_t agentId, AttackTokenKind, EventBus*=nullptr, ...)` | Releases lease early and starts `token_post_release_cooldown_sec`. |
| `void tick(float dtSec, EventBus*=nullptr, SimTimeNs=0, DomainId=kGlobalDomain)` | Advances token/cooldown/role timers, computes squad centroids/spread, selects maneuvers, runs Hungarian matching. |
| `void syncToHtnWorldState(htn::WorldState&, const SquadHtnRelations& = {}) const` | Exports `HasRole` (`20`), `HasAttackToken` (`21`), and `SquadState` (`22`). |

---

### A.4 `Engine/AI/CrowdSteering.hpp`, `SmartObjects.hpp` & `ArchetypeBuilder.hpp`

#### `CrowdSteeringSystem` Complete Public Methods
| Method | Purpose |
|---|---|
| `void reserve(size_t maxAgents)` / `void clear() noexcept` | Reserves or clears all 20 SoA vectors & sparse corridor list without releasing capacity. |
| `uint16_t registerKinematics(const CrowdKinematics&)` | Deduplicates `32 B` kinematic archetype profile. |
| `uint32_t addAgent(const CrowdAgentDesc&)` | Appends agent across 20 SoA arrays (`69 B/agent`); returns slot index. |
| `setPreferredVelocity(slot, V2)` / `setPosition(slot, V3)` / `setActive(slot, bool)` | Zero-alloc per-frame kinematic inputs. |
| `setCorridor(slot, const SteeringCorridor&)` / `clearCorridor(slot)` | Attaches/detaches optional lookahead lane containment corridor. |
| `void step(float dtSec, uint32_t maxThreads = 0u) noexcept` | Runs full 3-phase ORCA + Integration + Jacobi PBD step (`1T == 18T` exact, `0` allocs). |
| `uint32_t countOverlaps(float toleranceM = 1e-3f) const noexcept` | Exact pairwise overlap diagnostic check. |
| `uint64_t stateDigest() const noexcept` | Bitwise FNV-1a digest over `(posX, posY, velX, velY, headingX, headingY)`. |
| `bytesPerAgent()` / `memoryFootprintBytes()` / `position(slot)` / `velocity(slot)` / `heading(slot)` / `radius(slot)` / `massKg(slot)` | Inspection & memory telemetry. |

#### `SmartObjectRegistry` Complete Public Methods & Events
- **Enums:** `SmartObjectKind::{Generic, Bench, PatrolPost, Shrine, Doorway, RainShelter, LookoutPerch, Campfire, Workstation}` (`smartObjectKindName()`), `SmartObjectAction::{Claimed, Released, Expired, WeatherEvicted}`.
- **Event:** `SmartObjectEvent` (`kRingCapacity = 256u`): `{ slotId, agentId, kind, action, pad, posM[3] }`.
- **Methods:** `registerEvents(bus)`, `registerTemplate(tpl)`, `addSlot(desc)`, `tryClaim(slotIdx, agentId, simTimeSec, durSec=0, bus=nullptr, ...)`, `renew(slotIdx, agentId, simTimeSec, extraDurSec)`, `release(slotIdx, agentId, bus=nullptr, ...)`, `findBestSlot(query, env) const`, `findAndClaimBestSlot(query, env, simTimeSec, bus=nullptr, ...)`, `findAndClaimBatchParallel(queries, env, simTimeSec, outClaims, maxThreads=0)`, `tickExpirations(simTimeSec, bus=nullptr, ...)`, `tickWeatherInvalidation(env, bus=nullptr, ...)`, `bytesPerSlot()` (`60 B`), `memoryFootprintBytes()`, `ownerOf(idx)`, `isClaimed(idx)`.

#### `ArchetypeBuilder` & `AiRuntimeWorld` Complete Public Methods
- **`ArchetypeBuilder`:** `withId`, `withTeam`, `withPerception`, `withSight`, `withHearing`, `withTacticalWeights`, `withPreferredRange`, `withRoleAffinity`, `withCombatPosture`, `withKinematics`, `withAvoidance`, `withSmartObjectTags`, `withSmartObjectTag`, `withHtnDomain`, `withDebugColor`, `tryBuild()` (`Result<EnemyArchetypeResource, ArchetypeError>`), `build()`.
- **`ArchetypeRegistry`:** `registerArchetype(res)`, `find(archetypeId)`, `findByName(name)`, `memoryFootprintBytes()`, `count()`.
- **`AiRuntimeWorld`:** `registerEvents(bus)`, `registerArchetype(res)`, `spawnAgent(archId, pos, fwd, squadOverride=0, entity={})`, `makeTacticalQueryForAgent(handle, threatPos, threatFwd)`, `tick(dtSec, simTimeSec, params)`, `drawDebug(dd, opts={})`, `memoryReport()`, subsystem accessors `archetypes()`, `perception()`, `tactical()`, `squads()`, `crowd()`, `smartObjects()`, `lastWeatherEvictions()`, `lastCoverInvalidations()`, `agentCount()`.

---

## Appendix B: `.htn.json` Authoring Grammar & Compiler Codegen Optimizations

### B.1 Complete Expression & Step Reference for `htn_compile.py`

| Category | Allowed Operators / Fields | Compiled C++20 Emission |
|---|---|---|
| **Value Atoms** | `uint32` literal `0..2^32-1`; `"$var"` (bound variable); `"SymbolName"` (declared in `symbols`) | `42u`, `v_var`, `uint32_t(Symbol::Name)` |
| **Boolean Ops (`guard`)** | `eq`, `ne`, `lt`, `le`, `gt`, `ge` (2 uint32 args); `and`, `or` (2 bool args); `not` (1 bool arg) | Native C++ comparisons & logical ops; jumps to `retry_N` or `fail_method` on false |
| **Arithmetic Ops (`let`)** | `add`, `sub_sat` (saturating subtract clamping at `0u`), `mul`, `min`, `max` (2 uint32 args) | Assigns stack local `v_<var>` for stateless future-state parameter threading |
| **Query Args** | `"*"` or `"_"` (wildcard), `"?var"` (bind if new, unify if in scope; duplicate `?var` in same tuple emits `extra_eq`), or any Value Atom | Ground → `containsExact<A>`; wildcard-only → `exists`; binding → stack `QueryCursor` + `retry_q:` label |
| **Utility Terms** | `threat_pressure`, `fatigue`, `stamina_ratio` (`1.0f - fatigue`), `spacing_crowding`, `role_affinity` (requires `"symbol"`), `alert_level` | Linear sum + `base` + `hysteresis` (when `previousMethod == idx`) |

### B.2 Compiler Performance Optimizations Built Into `htn_compile.py`

1. **Zero-Overhead `NullTrace` Specialization:** Every `task_*` and `method_*` function is templated on `class Trace = ::engine::ai::htn::NullTrace`. Trace emission is wrapped in `if constexpr (!std::is_same_v<Trace, NullTrace>)` so non-traced planning compiles away every trace call, argument pack, and string pointer completely.
2. **Prefix Keyed-Dispatch Bitmask Jump Table (`_detect_keyed_dispatch`):** When a non-utility-ordered compound task starts with `2..32` methods whose first step is a ground 2-ary query on the same `(Relation, $param)` against distinct compile-time constants (e.g., `ActIndividual` switching on `HasRole($agent, Flanker|Vanguard|Suppressor|Lookout)`), the `NullTrace` path executes a **single** `world.forEachKeyed2(...)` call, sets matching method bits in a `uint32_t dispatchMask`, iterates set bits in declared priority order via `std::countr_zero(dm)`, and instantiates `method_<Task>_<idx><Trace, /*SkipFirstPrecond=*/true>`—skipping the redundant first precondition check entirely!
3. **Branchless Utility Sorting Networks (`2..4` Methods):** For `utility_ordered` tasks with `2`, `3`, or `4` methods, the transpiler emits an exact branchless sorting network (`1`, `3`, or `5` `cmpSwap` steps) using conditional moves that preserve deterministic lower-method-index tie-breaking (`(sa < sb) || (sa == sb && ia > ib)`). Tasks with `5..16` methods use a stack-only insertion sort.
4. **Warning-Free Dead-Label Elimination:** Method bodies are buffered in Python and only labels actually referenced in `used_labels` (`retry_N`, `fail_method`) are emitted, guaranteeing zero `-Wunused-label` warnings under `-Wall -Wextra -Werror`. All locals (`QueryCursor`, `row`, `savedPlan`, `savedBranch`, `v_*`) are declared at the top of the function so no `goto` ever crosses an initialization.
5. **Dual-Tier Multi-Rate Integration Pattern:** Pair a Tier 1 `HerdCoordinator` + Tier 2 `AgentAI` with `engine::tick::SystemScheduler` running `AiHtnPlanning` at a `20 Hz` baseline (`50 ms`) while subscribing to `HtnAlertEvent`, `CombatImpactEvent`, and `MemberDetachedEvent` from `120 Hz` `InputCombat` for immediate sub-frame surgical `repairMatchingBranches()` wakeups (verified in `tests/HtnAndGraphTest.cpp` Suites 7–8, including clean full-replan fallback when `> 8` zones are invalidated in a single tick).

---

## Appendix C: Quantitative Fixed-Point Precision, Geometric Proofs & Determinism Guarantees

### C.1 Fixed-Point Quantization Precision & Range Audit

Every compact core AI instance struct replaces redundant 32-bit floats with bounded fixed-point encodings. The table below documents exact storage formats, step precision, representable domain, and overflow clamp behavior verified directly from the live headers:

| Struct & Field | Storage Type | Encoding Formula | Step Resolution | Representable Domain | Overflow Handling |
|---|---|---|---|---|---|
| `TargetBelief::velCmps[3]` | `int16_t[3]` | `lround(v * 100.0f)` | `0.01 m/s` (`1 cm/s`) | `[-327.67, +327.67] m/s` | Clamped `[-32767, +32767]` |
| `TargetBelief::confQ16` | `uint16_t` | `lround(clamp01(c) * 65535.0f)` | `1.526 × 10⁻⁵` | `[0.0, 1.0]` | Clamped `[0.0, 1.0]` |
| `TargetBelief::lastSeenCs` | `uint16_t` | `min(65535, cur + round(dt*100))` | `0.01 s` (`10 ms`) | `[0.0, 655.35] s` | Saturates at `65535` |
| `PerceptionAgentState::lastSoundStrengthQ16` | `uint16_t` | `lround(clamp01(s) * 65535.0f)` | `1.526 × 10⁻⁵` | `[0.0, 1.0]` | Clamped `[0.0, 1.0]` |
| `PerceptionSystem::LosCandidate::gainQ12` | `uint16_t` | `lround(gain * 4096.0f)` | `2.441 × 10⁻⁴ /s` | `[0.0, 15.9998] /s` | Clamped `[0, 65535]` |
| `PerceptionSystem::LosCandidate::distCm` | `uint16_t` | `lround(dist * 100.0f)` | `0.01 m` (`1 cm`) | `[0.0, 655.35] m` | Clamped `[0, 65535]` |
| `encodeHtnCoordM` / `decodeHtnCoordM` | `uint32_t` (reinterpreted `int32_t`) | `static_cast<uint32_t>(int32_t(lround(m * 100.f)))` | `0.01 m` (`1 cm`) | `±21,474,836.47 m` (`±21,474 km`) | Reversible signed cm |
| `CoverSegment::normalQ15[3]` | `int16_t[3]` | `lround(unitN * 32767.0f)` | `3.052 × 10⁻⁵` (`~0.0017°`) | `[-1.0, +1.0]` unit sphere | Normalized before encode |
| `CoverSegment::heightCm` | `uint16_t` | `lround(heightM * 100.0f)` | `0.01 m` (`1 cm`) | `[0.0, 655.35] m` | Clamped `[0, 65535]` |
| `CoverSegment::qualityQ8` | `uint8_t` | `lround(q * 255.0f)` | `0.00392` | `[0.0, 1.0]` | Clamped `[0, 255]` |
| `SquadMemberState::healthQ16 / fatigueQ16` | `uint16_t` | `lround(clamp01(x) * 65535.0f)` | `1.526 × 10⁻⁵` | `[0.0, 1.0]` | Clamped `[0.0, 1.0]` |
| `SquadMemberState::maxSpeedCmps` | `uint16_t` | `lround(spd * 100.0f)` | `0.01 m/s` | `[0.0, 655.35] m/s` | Clamped `[0, 65535]` |
| `SquadMemberState::roleHoldCs` | `uint16_t` | `min(65535, cur + round(dt*100))` | `0.01 s` | `[0.0, 655.35] s` | Saturates at `65535` |
| `SmartObjectSlotInstance::entryOffCm / exitOffCm` | `int16_t[3]` | `lround((p - actPos) * 100.0f)` | `0.01 m` | `±327.67 m` relative to slot | Clamped `[-32767, +32767]` |
| `SmartObjectSlotInstance::activityYawQ13` | `int16_t` | `lround(yawRad * 8192.0f)` | `1.221 × 10⁻⁴ rad` (`0.007°`) | `±3.9999 rad` (full `[-π, +π]`) | Clamped `[-32767, +32767]` |

### C.2 ORCA Linear Program Geometry & Infeasible Fallback (`CrowdSteering.hpp`)

`CrowdSteeringSystem::solveAgentOrca()` implements Van den Berg's exact 2D half-plane linear program in three zero-allocation static functions:
1. **`linearProgram1(lines, lineNo, radius, optVel, directionOpt, result)`:** Intersects the feasible velocity disk $\|v\| \le r$ with the active line $L_{\text{lineNo}}$ yielding segment $[t_{\text{left}}, t_{\text{right}}]$. Clips that segment against all earlier half-planes $0 \dots \text{lineNo}-1$ using exact 2D determinants $\det(d_{\text{lineNo}}, d_i)$ (`eps = 1e-6`). If `tLeft > tRight`, returns `false` (infeasible intersection). Otherwise projects `optVel` onto $[t_{\text{left}}, t_{\text{right}}]$ (or chooses extreme endpoint when `directionOpt == true` for LP3).
2. **`linearProgram2(lines, numLines, radius, optVel, directionOpt, result)`:** Initializes `result` to `optVel` clamped inside the max-speed disk (or `optVel * radius` in direction-optimization mode). Iterates $i = 0 \dots \text{numLines}-1$; whenever `result` violates half-plane $i$ (`det(lines[i].direction, lines[i].point - result) > 0`), invokes `linearProgram1`. If `linearProgram1` fails at constraint $i$, restores the previous feasible `result` and returns the failing index $i < \text{numLines}$.
3. **`linearProgram3(lines, numLines, beginLine, radius, result, projLines, maxProjLines)`:** Invoked only in jammed crowds where no velocity satisfies all ORCA half-planes simultaneously. Solves the Chebyshev minimum-maximum-violation problem: for each violated line $i \ge \text{beginLine}$, projects all prior constraints $0 \dots i-1$ into `projLines` (handling anti-parallel pairs via midpoint averaging and skipping co-directional pairs) and calls `linearProgram2` with `directionOpt = true` along the inward normal `{-lines[i].direction.y, lines[i].direction.x}`. This guarantees smooth, deadlock-free crowd yielding even when 16+ agents converge into a narrow doorway, after which the 4 Jacobi PBD passes enforce strict zero-overlap separation.

### C.3 Kuhn-Munkres Dual-Potential Invariants (`SquadDirector.hpp`)

`SquadDirector::solveHungarianMaxWeight(hs, n)` transforms the $n \times n$ utility matrix $S$ into a non-negative cost matrix $C_{ij} = \max_{a,b}(S_{ab}) - S_{ij}$ in `double` precision (preventing single-precision cancellation ties during dual potential updates):
- Maintains row potentials $u[1 \dots n]$, column potentials $v[0 \dots n]$, column matching $p[0 \dots n]$, predecessor trail $way[0 \dots n]$, and slack vector $minv[0 \dots n]$ inside pre-sized `HungarianScratch` (`0` heap allocations).
- For each agent $i = 1 \dots n$, runs Dijkstra-style shortest augmenting path search updating $u[p[j]] \mathrel{+}= \delta$, $v[j] \mathrel{-}= \delta$ on visited columns and $minv[j] \mathrel{-}= \delta$ on unvisited columns until reaching an unmatched column $p[j_0] == 0$, then augments backward along `way`.
- Guarantees global maximum total squad utility in deterministic $O(n^3)$ time (`~2 µs` for $n=16$, `< 25 µs` for $n=40$), with strict tie-breaking determined solely by member registration order (`squadMemberIndices`).

### C.4 Checklist for Preserving Bitwise `1T == 18T` Determinism

Whenever extending any core AI subsystem, enforce these five rules verified across `AiRuntimeTest` and `FrontierAiCoreTest`:
1. **No shared mutable writes inside parallel loops:** Parallel workers may write ONLY to disjoint per-agent scratch slots (`PerceptionSystem::PerAgentScratch`, `CrowdSteeringSystem::newVelX_/Y_`, `corrX_/Y_`, `TacticalQueryScratch` quad lanes `baseIdx..baseIdx+3`).
2. **Double-buffer neighbor interactions:** Always read `pos`/`vel` from the prior state and commit into separate buffers before applying corrections in a barrier pass (as in `CrowdSteeringSystem` Phases 1–3).
3. **Deterministic tie-breakers everywhere:** Never leave equal-score ties dependent on thread completion order—always break ties by `agentId`, `slotId`, `targetIdx`, or `methodIndex`.
4. **Serial deterministic EventBus flush:** Stage event flags in per-agent scratch during parallel phases, then iterate `0..N-1` serially to call `bus->tryPublish(..., order++)` so downstream consumers drain events in bit-identical sequence across 1 and 18 threads.
5. **Canonicalize `-0.0f` before hashing digests:** As in `CrowdSteeringSystem::stateDigest()`, map `if (f == 0.0f) f = 0.0f;` before `memcpy` into FNV-1a so IEEE-754 signed zeros never create spurious hash mismatches.

---

## Appendix D: Multi-Rate `SystemScheduler` & Actuation Bridge Pattern

In production encounters (verified end-to-end in `tests/HtnAndGraphTest.cpp` Suites 7–8), core tactical AI integrates with OrraMetal's multi-rate `engine::tick::SystemScheduler` and Decima ECS `Entity::dispatch()` using a **dual-cadence hybrid architecture**:

```mermaid
sequenceDiagram
    participant Sched as SystemScheduler
    participant Combat as InputCombat Domain (120 Hz / 8.33 ms)
    participant Bus as EventBus
    participant AiCtrl as AiEncounterController (20 Hz Baseline + Event Wakeup)
    participant Herd as Tier-1 HerdCoordinator
    participant Agent as Tier-2 AgentAI
    participant ECS as Entity::dispatch() -> NodeGraphs

    Note over Sched,AiCtrl: Normal baseline: AiHtnPlanning ticks every 50 ms (20 Hz)
    Combat->>Bus: t = 16.67 ms: emit HtnAlertEvent (Zone 102 compromised)
    Combat->>Bus: t = 25.00 ms: emit CombatImpactEvent (Vanguard hit, 42 N*s)
    Combat->>Bus: t = 33.33 ms: emit MemberDetachedEvent (Agent 3 armor detached)

    Bus-->>Sched: Immediate event wakeup BEFORE 50 ms periodic boundary!
    Sched->>AiCtrl: Wake AiHtnPlanning (sub-frame latency < 40 ms)
    AiCtrl->>Herd: retractZoneClear(102) -> repairMatchingBranches(zone=102)
    Note over Herd: Surgical splice moves Flanker from Slot 2 (Zone 102) to Slot 4 (Zone 104)
    AiCtrl->>Agent: Agent 1 switches to ParryHoldClose (EnterParryGuard) — Agent 2 updates MoveToCover(14) -> MoveToSlot(4)
    AiCtrl->>ECS: executePlanOnEntity() -> CombatCover / EvasionLoad / ReplyBell graphs
    Note over Sched,AiCtrl: Overflow safety: >8 distinct zones invalidated in 1 tick -> clean full replan fallback
```

### Key Production Rules for the Multi-Rate Bridge
- **Keep HTN Planning at `20 Hz` (`50 ms`) Baseline:** Continuous steering (`CrowdSteeringSystem`) and animation run at `60–120 Hz`, while strategic/tactical HTN decomposition runs at `20 Hz` unless woken early by critical combat events (`HtnAlertEvent`, `CombatImpactEvent`, `MemberDetachedEvent`, `CoverInvalidatedEvent`).
- **Drain All Pending Invalidations Per Wakeup:** Coalesce multiple events arriving within the same tick (e.g., a zone compromise + hit impact + part detachment all on tick 1) so no alert is dropped by a sibling event; cap per-tick surgical zone repairs at `8` distinct zones and fall back deterministically to a full replan if `> 8` zones break simultaneously (e.g., massive structural collapse).
- **Decouple Primitives via `actionGraph()` & `actionMessage()`:** Compiled HTN `PlanStep`s carry pure integer `Action` enums and `uint32_t args[4]`. The encounter bridge maps each `Action` to its ECS actuation message (`MoveCommandMsg`, `TelegraphAttackMsg`, `ApplyImpulseMsg`, `TriggerAudioMsg`) and evaluates its paired compiled NodeGraph (`CombatCover::evaluate()`, `EvasionLoad::evaluate()`, `ReplyBell::evaluate()`) via `Entity::dispatch()`, preserving `0` heap allocations from sensory input all the way through physical actuation.

---

## Appendix E: Complete Annotated `.htn.json` Dual-Tier Authoring Blueprint

The blueprint below demonstrates every validated schema v1 feature supported by `OrraMetal/Engine/AI/HTN/htn_compile.py` (modeled directly on `OrraMetal/Game/AI/Domains/OrraEncounter.htn.json`): Tier 1 pack coordination, Tier 2 individual tactical decomposition, `repairable` + `subject_param` + `zone_var` subtree repair, `let` stateless future-state stamina propagation, `utility_ordered` dynamic method ranking with hysteresis, and NodeGraph / ECS message primitive binding.

```json
{
  "version": 1,
  "name": "HarbourRaid",
  "about": "Dual-tier Decima HTN blueprint exercising keyed dispatch, utility sorting networks, stateless let arithmetic, and surgical BranchSpan repair.",
  "max_plan_steps": 64,
  "max_depth": 16,
  "max_branches": 16,
  "symbols": {
    "Vanguard": 1,
    "Flanker": 2,
    "Suppressor": 3,
    "SlotFree": 0,
    "CoverOpen": 50,
    "AlertCombat": 22,
    "WeaponDrawn": 31
  },
  "relations": [
    { "name": "SquadMember", "fields": ["squad", "agent"] },
    { "name": "HasRole", "fields": ["agent", "role"] },
    { "name": "FlankSlot", "fields": ["squad", "slotId", "zone", "occupant"] },
    { "name": "CoverNode", "fields": ["coverNode", "zone", "state"] },
    { "name": "ThreatNear", "fields": ["agent", "target", "distBand"] },
    { "name": "AlertLevel", "fields": ["squad", "level"] },
    { "name": "WeaponReady", "fields": ["agent", "weaponState"] },
    { "name": "ZoneClear", "fields": ["zone"] }
  ],
  "primitives": [
    { "name": "AssignRole", "params": ["squad", "agent", "role"], "graph": "", "message": "RoleAssign" },
    { "name": "ReserveFlankSlot", "params": ["squad", "slotId", "agent"], "graph": "", "message": "SlotReserve" },
    { "name": "MoveToCover", "params": ["agent", "coverNode", "speedMode"], "graph": "CombatCover", "message": "MoveCommandMsg" },
    { "name": "TelegraphStrike", "params": ["agent", "target", "intensity"], "graph": "CombatCover", "message": "TelegraphAttackMsg" },
    { "name": "ExecuteStrike", "params": ["agent", "target", "staminaAfter"], "graph": "CombatCover", "message": "ApplyImpulseMsg" },
    { "name": "EnterParryGuard", "params": ["agent", "target", "brace"], "graph": "CombatCover", "message": "TelegraphAttackMsg" }
  ],
  "entry_points": [
    { "name": "HerdPlan", "task": "CoordinatePack", "tier": 1 },
    { "name": "AgentPlan", "task": "ActCombatant", "tier": 2 }
  ],
  "tasks": [
    {
      "name": "CoordinatePack",
      "params": ["squad", "target"],
      "methods": [
        {
          "name": "EnvelopWithClearFlank",
          "preconditions": [
            { "op": "query", "relation": "AlertLevel", "args": ["$squad", "AlertCombat"] },
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?vanguard"] },
            { "op": "query", "relation": "WeaponReady", "args": ["$vanguard", "WeaponDrawn"] },
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?flanker"] },
            { "op": "guard", "expr": { "op": "ne", "args": ["$flanker", "$vanguard"] } }
          ],
          "subtasks": [
            { "op": "task", "task": "AssignVanguard", "args": ["$squad", "$vanguard"] },
            { "op": "task", "task": "AssignFlanker", "args": ["$squad", "$flanker"] }
          ]
        }
      ]
    },
    {
      "name": "AssignVanguard",
      "params": ["squad", "vanguard"],
      "repairable": true,
      "subject_param": "vanguard",
      "methods": [
        {
          "name": "CommitVanguard",
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$vanguard", "Vanguard"] }
          ]
        }
      ]
    },
    {
      "name": "AssignFlanker",
      "params": ["squad", "flanker"],
      "repairable": true,
      "subject_param": "flanker",
      "methods": [
        {
          "name": "TakeClearFlankSlot",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "FlankSlot", "args": ["$squad", "?slot", "?zone", "SlotFree"] },
            { "op": "query", "relation": "ZoneClear", "args": ["$zone"] }
          ],
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$flanker", "Flanker"] },
            { "op": "task", "task": "ReserveFlankSlot", "args": ["$squad", "$slot", "$flanker"] }
          ]
        },
        {
          "name": "FallbackSuppressor",
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$flanker", "Suppressor"] }
          ]
        }
      ]
    },
    {
      "name": "ActCombatant",
      "params": ["agent", "squad", "stamina"],
      "methods": [
        {
          "name": "DispatchVanguard",
          "preconditions": [
            { "op": "query", "relation": "HasRole", "args": ["$agent", "Vanguard"] }
          ],
          "subtasks": [
            { "op": "task", "task": "VanguardDuel", "args": ["$agent", "$stamina"] }
          ]
        },
        {
          "name": "DispatchFlanker",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "HasRole", "args": ["$agent", "Flanker"] },
            { "op": "query", "relation": "CoverNode", "args": ["?cover", "?zone", "CoverOpen"] },
            { "op": "query", "relation": "ZoneClear", "args": ["$zone"] }
          ],
          "subtasks": [
            { "op": "task", "task": "MoveToCover", "args": ["$agent", "$cover", 2] }
          ]
        }
      ]
    },
    {
      "name": "VanguardDuel",
      "params": ["agent", "stamina"],
      "utility_ordered": true,
      "repairable": true,
      "subject_param": "agent",
      "methods": [
        {
          "name": "PressStrike",
          "utility": {
            "base": 0.40,
            "hysteresis": 0.15,
            "terms": [
              { "weight": 0.60, "feature": "stamina_ratio" },
              { "weight": -0.35, "feature": "threat_pressure" }
            ]
          },
          "preconditions": [
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "*"] },
            { "op": "guard", "expr": { "op": "ge", "args": ["$stamina", 30] } }
          ],
          "let": {
            "staminaAfter": { "op": "sub_sat", "args": ["$stamina", 30] }
          },
          "subtasks": [
            { "op": "task", "task": "TelegraphStrike", "args": ["$agent", "$target", 80] },
            { "op": "task", "task": "ExecuteStrike", "args": ["$agent", "$target", "$staminaAfter"] }
          ]
        },
        {
          "name": "HoldParryGuard",
          "utility": {
            "base": 0.35,
            "hysteresis": 0.12,
            "terms": [
              { "weight": 0.70, "feature": "threat_pressure" },
              { "weight": 0.45, "feature": "fatigue" }
            ]
          },
          "preconditions": [
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "*"] }
          ],
          "subtasks": [
            { "op": "task", "task": "EnterParryGuard", "args": ["$agent", "$target", 1] }
          ]
        }
      ]
    }
  ]
}
```

### What `htn_compile.py` Emits for the Blueprint Above
- **`ActCombatant`:** Both leading methods start with ground 2-ary `HasRole($agent, Vanguard | Flanker)`. Under `NullTrace`, `htn_compile.py` automatically compiles a single `world.forEachKeyed2(Relation::HasRole, v_agent, ...)` bitmask jump table with `SkipFirstPrecond = true`—never re-checking `HasRole` inside `method_ActCombatant_0` or `method_ActCombatant_1`.
- **`VanguardDuel`:** Marked `"utility_ordered": true` with `2` methods, so `htn_compile.py` emits a 1-comparator branchless sorting network (`cmpSwap(0u, 1u)`) incorporating `stamina_ratio = 1.0f - utility->fatigue`, `threatPressure`, and `previousMethod` hysteresis, while preserving deterministic method-index tie-breaking.
- **`PressStrike`:** Computes `v_staminaAfter = (v_stamina > 30u ? uint32_t(v_stamina - 30u) : 0u)` cleanly on the stack without mutating or cloning `WorldState`.
- **`AssignFlanker`:** Marked `"repairable": true` with `"subject_param": "flanker"` and `"zone_var": "zone"`, recording `BranchSpan{ TaskId::AssignFlanker, methodIdx, startStep, stepCount, v_flanker, plan.lastBoundZone, ... }` so `repairMatchingBranches(world, plan, kAny, compromisedZoneId, anyFailed)` splices only the flanker's steps in place.

---

## Appendix F: Core AI Verification, Negative-Control & Roofline Matrix

Every behavioral invariant, negative control, zero-allocation guarantee, and M5 Max roofline target in this manual is continuously enforced by `OrraMetal/tests/AiRuntimeTest.cpp` and `OrraMetal/tests/HtnAndGraphTest.cpp`:

| Test Suite | Systems Exercised | Positive Verification | Mandatory Negative Controls | Hard Roofline / Alloc Gate |
|---|---|---|---|---|
| `AiRuntimeTest` #1 | All 6 core `*Config` JSONs | `AiRuntimeBundleConfig::loadAllFromRegistry` loads all 6 files cleanly | Unknown key (`UnknownKey`), schema mismatch (`SchemaVersionMismatch`), non-monotonic perception thresholds (`RangeViolation`) | Zero silent fallbacks |
| `AiRuntimeTest` #2 | `PerceptionSystem` | Dual-cone gain order, fog/rain/darkness/crouch attenuation, round-robin LOS budget, storm acoustic masking, 7-state FSM unwind, belief extrapolation, HTN sync, `1T == 18T` | Target behind observer unseen; occluded wall gives `0` awareness; shared `AlertSharedEvent` never leaks hidden true position | `0` allocs on 256-agent `tick()` & `syncToHtnWorldState()` |
| `AiRuntimeTest` #3 | `TacticalQuerySystem` & `CoverGraph` | Rear flank outranks front, sheltered cover wins in rain, `StructureBreachedEvent` invalidates breached cover & emits `CoverInvalidatedEvent`, `1T == 18T` | Surviving distant cover remains intact; wrong-facing cover loses to intact threat-facing cover | `< 50 µs` (`4.25 µs` measured), `0` allocs, `48 B/cover` |
| `AiRuntimeTest` #4 | `SquadDirector` | Exact Hungarian specialist matching, attack token stagger/budget/cooldown/boss preemption/difficulty scaling (`0.5×`, `2×`), HTN sync | Small affinity perturbation inside `minRoleHoldSec` does NOT thrash roles; committed holder protected from boss preemption; released holder hits cooldown | `0` allocs on `tick()` + `syncToHtnWorldState()`, `32 B/member` |
| `AiRuntimeTest` #5 | `CrowdSteeringSystem` | `500 kg` juggernaut parts `65 kg` scout (`>2.5×` lateral deflection), accel & turn-rate clamps, corridor inward pull, 512-agent 18C convergence | `0` physical overlaps (`countOverlaps(1e-3f) == 0`), exact bitwise `1T == 18T` `stateDigest()` | `< 1.0 ms` (`0.366 ms` measured), `0` allocs, `69 B/agent` |
| `AiRuntimeTest` #6 | `SmartObjectRegistry` | Hierarchical `GameplayTagBitset`, overnight ToD wrap (`20:00..06:00`), atomic CAS 18C claiming, storm eviction (`24/24`) → shelter re-claim (`24/24`), expiration | `blockedUserTags` rejects hostile agent from bench; overnight shrine rejected at `13:00`; `0` double-claimed slots under 18C contention | `0` allocs on parallel claim/re-claim, `60 B/slot` |
| `AiRuntimeTest` #7 | `ArchetypeBuilder` & `AiRuntimeWorld` | Fluent `tryBuild()`, unified `tick()` chaining Destruction + Weather + Perception + Squad + Crowd + HTN, `drawDebug()` overlays | Empty name (`EmptyName`), negative radius (`InvalidKinematics`), inverted range (`InvalidTacticalRange`) rejected cleanly | `0` allocs on `world.tick()` & `world.drawDebug()`, `0` dropped debug lines |
| `AiRuntimeTest` #8 | Full 512-Agent Memory Audit | Deduplication proof (`4` profiles, `4` affinities, `4` kinematics, `2` smart templates across 512 agents & 512 slots) | Strict ceilings: `<= 512 B/agent`, `== 48 B/cover`, `== 60 B/slot`, `<= 20 KiB` EQS scratch, `< 512 KiB` total | **`421 B/agent`**, `>25×` < UE 5.9 |
| `HtnAndGraphTest` #4–#9 | `WorldState`, `Trace`, `OrraEncounterHtn` | 3-tier indexing + compaction, Prolog `goto` backtracking, utility hysteresis, surgical same-size & shrinking `BranchSpan` splice, 20 Hz + 120 Hz event wakeups | Bare entity returns `Delivery::Unhandled`; `>8` zones invalidated in 1 tick triggers full-replan fallback cleanly | `0` allocs across 1,000 plan/repair cycles (`NullTrace` & `ByrdTrace`) |
