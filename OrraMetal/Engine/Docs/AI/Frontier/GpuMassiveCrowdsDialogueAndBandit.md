# OrraMetal Frontier AI: 100K+ Metal GPU Crowds, Emergent Systemic Dialogue & Thompson-Sampling Campaign Director

> **Module Mirror:** `OrraMetal/Engine/AI/Frontier/{GpuMassiveCrowdSim.h,GpuMassiveCrowdSim.hpp,GpuMassiveCrowdSim.metal,EmergentDialogueAndCampaignAdaptation.hpp}`  
> **Mirrored Configs:** `OrraMetal/Engine/Config/AI/Frontier/{gpu_massive_crowd_sim_config.json,emergent_dialogue_and_campaign_adaptation_config.json}`  
> **Verification Suite:** `OrraMetal/tests/FrontierAiNextGenTest.mm`  
> **Related Manuals:** [HTN Planner & Core Tactics](../HtnPlannerAndCoreTactics.md) · [Frontier Influence, Utility, MCTS & Tiny Neural AI](../FrontierInfluenceUtilityMctsAndNeural.md) · [Living-World A-Life, Pacing, Affordances & Arena](../LivingWorldALifeAndArena.md) · [Composable 5-Sense AI & Sensory Cortex](../Senses/ComposableFiveSensesAndCortex.md) · [Character Psychology, Drives, Beliefs & Nemesis](../Character/CharacterPsychologyDrivesBeliefsAndNemesis.md) · [Universal Triggers, Paths & Encounter Blocking](../Choreography/UniversalTriggersPathsAndBlocking.md) · [Hardware RT Acoustics, Convolution & Vocal Synth](../../Audio/Frontier/HardwareRtAcousticsConvolutionAndVocalSynth.md)

OrraMetal's Next-Gen Frontier AI layer (`namespace engine::ai::frontier`) delivers three macro-scale simulation engines engineered specifically for Apple Silicon Unified Memory Architecture (UMA) and 40-core Metal GPU + 18-core CPU execution:

1. **`GpuMassiveCrowdSim`** — A **4-pass, single-encoder Metal compute crowd solver** simulating **100,000+ agents** (and upward-overridden `131,072` to `250,000+` agents with zero hard ceilings) inside **`32 B/agent`** core state (`3.05 MiB` for `100,000` agents; **`80.0×` leaner** than UE 5.9 MassEntity's `2,560 B/agent` reference and **`28.4×` leaner all-in** including double-buffered scratch, Morton hash grid, bilinear `half2` flow field, and Hero Bridge). Includes 2D Z-order Morton spatial hashing, hardware `simd_prefix_exclusive_sum` multi-level scan, Helbing-Molnar social forces + predictive Time-to-Collision (TTC) Velocity Obstacles, spontaneous bidirectional lane formation, radial explosion panic/stampede contagion waves, and a zero-pop **GPU ↔ CPU `CrowdHeroBridge`** into `engine::ai::CrowdSteeringSystem`.
2. **`EmergentDialogueSystem`** — A **Valve / Left 4 Dead / Horizon-grade fact-driven Concept & Rule Matcher** (`64 B` `CompiledRule`, `24 B` `FactCriterion`, `8 B` tagged `FactValue`) grounded in live world, faction, trust, weather, combat, and exertion facts. Delivers **O(1) concept-bucket dispatch**, specificity + novelty scoring, fixed-capacity per-speaker & global cooldown anti-repetition, priority preemption with checkpointed post-alert resume, and multi-speaker turn-taking exchanges at **`< 5.0 µs/query`** with **0 steady-state heap allocations**.
3. **`CampaignAdaptationDirector`** — A **long-horizon Contextual Multi-Armed Bandit** combining conjugate **Beta-Bernoulli + Normal-Normal Thompson Sampling**, discounted recency decay (`recency_decay_gamma`) for non-stationary player playstyle switches, continuous multi-context posterior blending (`selectTacticWeighted()`), three explicit **anti-frustration & fun guardrails** (O(1) sliding-window counter-dominance cap, exploration floor, and player loss-streak mercy relief), and deterministic **`1,540 B`** CRC32-verified `"OCBD"` binary serialization integrated with `engine::persistence::frontier::AtomicSaveJournal`.

---

## Table of Contents

1. [Executive Overview, Strict Opt-In Composition (`0 B` Unattached) & UE 5.9 Memory Scorecard](#1-executive-overview-strict-opt-in-composition-0-b-unattached--ue-59-memory-scorecard)
2. [`GpuMassiveCrowdSim`: 40-Core Metal 100K+ Spatial-Hash Crowd Architecture](#2-gpumassivecrowdsim-40-core-metal-100k-spatial-hash-crowd-architecture)
3. [Exact Byte-Offset ASCII Layouts, Wire Formats & GPU VRAM Ledger](#3-exact-byte-offset-ascii-layouts-wire-formats--gpu-vram-ledger)
4. [`EmergentDialogueSystem`: Fact-Driven Systemic Dialogue, Turn-Taking & Preemption](#4-emergentdialoguesystem-fact-driven-systemic-dialogue-turn-taking--preemption)
5. [`CampaignAdaptationDirector`: Discounted Hybrid Thompson Sampling & Fun Guardrails](#5-campaignadaptationdirector-discounted-hybrid-thompson-sampling--fun-guardrails)
6. [Complete Annotated Configuration Reference & Shipped Studio Presets](#6-complete-annotated-configuration-reference--shipped-studio-presets)
7. [Compilable End-to-End C++20 & Metal Integration Recipes](#7-compilable-end-to-end-c20--metal-integration-recipes)
8. [Apple M5 Max Roofline Budgets, Determinism, Zero-Alloc Guarantees & Troubleshooting Runbook](#8-apple-m5-max-roofline-budgets-determinism-zero-alloc-guarantees--troubleshooting-runbook)
9. [Complete Symbol-by-Symbol API Reference Catalog](#9-complete-symbol-by-symbol-api-reference-catalog)
10. [Deep Algorithmic Internals: Multi-Level SIMD Scan, Dialogue Storage & Marsaglia-Tsang Sampling](#10-deep-algorithmic-internals-multi-level-simd-scan-dialogue-storage--marsaglia-tsang-sampling)
11. [Production Single-Encoder Metal Harness & Ready-to-Paste JSON Override Recipes](#11-production-single-encoder-metal-harness--ready-to-paste-json-override-recipes)

---

## 1. Executive Overview, Strict Opt-In Composition (`0 B` Unattached) & UE 5.9 Memory Scorecard

### 1.1 Zero-Cost Decima ECS Opt-In Composition

Every subsystem in `Engine/AI/Frontier/` enforces OrraMetal's strict pay-for-what-you-use ECS contract. Entities that do not attach the corresponding trait component incur **0 bytes** in ECS component pools and **0 CPU/GPU cycles**:

| Opt-In ECS Component | Header | Exact Size | ECS Trait Tag (`TraitsList<...>`) | Payload Summary | Cost When Unattached |
|---|---|---:|---|---|---|
| `GpuCrowdAgentComponent` | `GpuMassiveCrowdSim.hpp` | **8 B** | `GpuCrowdMemberTag` | `crowdAgentId` (`uint32_t`), `faction` (`uint8_t`), `promotedToHero` (`uint8_t`), `flags` (`uint16_t`) | **0 B / 0 cycles** |
| `EmergentDialogueSpeakerComponent` | `EmergentDialogueAndCampaignAdaptation.hpp` | **12 B** | `EmergentDialogueSpeakerTag` | `speakerId` (`uint32_t`), `activeConversationSlot` (`uint32_t`), `factionId` (`uint8_t`), `roleMask` (`uint8_t`), `flags` (`uint16_t`) | **0 B / 0 cycles** |
| `CampaignDirectorListenerComponent` | `EmergentDialogueAndCampaignAdaptation.hpp` | **8 B** | `CampaignDirectorListenerTag` | `activeContextId` (`uint32_t`), `assignedTacticId` (`uint32_t`) | **0 B / 0 cycles** |

All three subsystems are completely decoupled at header level:
- `GpuMassiveCrowdSim.h` compiles identically under **C++20** (`simd/simd.h`) and **Metal Shading Language 3.1** (`#ifdef __METAL_VERSION__`) with compile-time `static_assert` ABI locks across CPU and GPU.
- `GpuMassiveCrowdSim.hpp` bridges optionally to `engine::ai::CrowdSteeringSystem` via `CrowdHeroBridge` without pulling in `SensoryCortex`, `EncounterChoreographer`, or `EmergentDialogueSystem`.
- `EmergentDialogueSystem` and `CampaignAdaptationDirector` depend only on `Engine/Core/{Config,CoreFile,Effect,Entity}.hpp` and can be used standalone or wired to `AtomicSaveJournal`, `CharacterPsychology`, `SensoryCortex`, and `EncounterChoreographer`.

### 1.2 Exact Memory Efficiency Scorecard vs. Unreal Engine 5.9

Every byte figure below is computed directly from compile-time `sizeof(...)` assertions and `computeGpuCrowdMemoryFootprint()` / `memoryFootprint()` / `serializedByteSize()`:

| Subsystem & Scope | OrraMetal Exact Size | UE 5.9 Reference Baseline | Reduction Factor vs. UE 5.9 | Notes & Verification Formula |
|---|---:|---:|---:|---|
| **GPU Crowd Core State (`100K` agents)** | **3.05 MiB** (`32.0 B/ag`) | `244.14 MiB` (`2,560 B/ag` MassEntity) | **80.0× smaller** | `100,000 × sizeof(FrontierCrowdAgent)` (`32 B`) |
| **GPU Crowd All-In Logical VRAM (`100K` agents)** | **8.60 MiB** (`90.17 B/ag`) | `244.14 MiB` (`2,560 B/ag` MassEntity) | **28.4× smaller** | Core + Sorted Scratch + 5 ID/Sort arrays + 65,536-bucket Morton Hash/Scan + `128×128` Flow + Bridge |
| **GPU Crowd All-In vs. Conservative Mass (`2,048 B/ag`)** | **8.60 MiB** (`90.17 B/ag`) | `195.31 MiB` (`2,048 B/ag` MassEntity) | **22.7× smaller** | Strictly `>= 20×` even after Metal 16 KiB `allocatedSize` page rounding |
| **Emergent Dialogue Per-Rule Core (`CompiledRule`)** | **64 B/rule** | `2,048 B/rule` (UE DataTable + UObject) | **32.0× smaller** | Exact half Apple Silicon cache line (`64 B`) |
| **Emergent Dialogue All-In Pool (`512` rules default)** | **220.75 KiB** (`441.5 B/rule`) | `1,024.0 KiB` (`2,048 B/rule`) | **4.64× smaller** | Includes 2,048 criteria, 128 concepts, 256 world facts, 256 speakers × 16 facts, 2,048 cooldowns, 32 convs |
| **Emergent Dialogue All-In Pool (`2,048` rules preset)** | **552.75 KiB** (`276.4 B/rule`) | `4,096.0 KiB` (`2,048 B/rule`) | **7.41× smaller** | Fixed speaker/cooldown/conversation tables amortize at scale |
| **Campaign Bandit Per-Arm Posterior** | **32 B/arm** | `1,024 B/arm` (UE UObject/Blackboard) | **32.0× smaller** | `BanditArmPosterior`: Beta + Gaussian + EMA + pull stats in 32 B |
| **Campaign Bandit Full Director (`4×6`, win `40`)** | **~1.80 KiB** RAM / **1,540 B** wire | `24.0 KiB` (`24 × 1,024 B`) | **13.4× RAM / 16.0× wire** | Includes `Xoshiro256**` RNG state, 40-slot ring history, O(1) counts, CRC32 |

```mermaid
xychart-beta
    title "Frontier AI Memory Reduction Factor vs UE 5.9 (Higher is Better)"
    x-axis ["Crowd Core (32B)", "Dialogue Rule (64B)", "Bandit Arm (32B)", "Crowd All-In (2560B)", "Crowd All-In (2048B)", "Bandit Wire (1540B)", "Bandit Full RAM"]
    y-axis "Smaller Than UE 5.9 (X)" 0 --> 85
    bar [80.0, 32.0, 32.0, 28.4, 22.7, 16.0, 13.4]
```

### 1.3 Opt-In Capability & Subsystem Selection Decision Tree

```mermaid
flowchart TD
    Start["Choose Frontier AI Subsystems for Feature"] --> QScale{"Simultaneous ambient / battlefield agents > 500?"}
    QScale -- "Yes (1K - 250K+)" --> UseGpu["Enable GpuMassiveCrowdSim (32 B/agent core, 4-pass Metal)"]
    QScale -- "No (<= 500 tactical actors)" --> UseCpu["Use CPU CrowdSteeringSystem ORCA directly (0 B GPU crowd VRAM)"]

    UseGpu --> QHero{"Need close-up combat, choreography, or 5-sense AI near camera?"}
    QHero -- "Yes" --> AddBridge["Attach CrowdHeroBridge (Pass 4 promotion <= heroRadiusCm, demotion > heroRadiusCm + heroHysteresisCm)"]
    QHero -- "No (pure background)" --> QDlg

    UseCpu --> QDlg
    AddBridge --> QDlg{"Need reactive multi-speaker banter, alerts, or fact-grounded barks?"}
    QDlg -- "Yes" --> AddDlg["Enable EmergentDialogueSystem (64 B CompiledRule, < 5 us query, preemption + resume)"]
    QDlg -- "No" --> QBandit

    AddDlg --> QBandit{"Need multi-encounter faction doctrine adaptation across campaign?"}
    QBandit -- "Yes" --> AddBandit["Enable CampaignAdaptationDirector (32 B/arm hybrid Thompson + guardrails + AtomicSaveJournal)"]
    QBandit -- "No" --> Done["Final Opt-In Footprint Locked (0 B / 0 cycles for omitted systems)"]
    AddBandit --> Done
```

### 1.4 Cross-Subsystem Composition Pipeline (Senses → Triggers → Choreography → Character AI → Crowd / Dialogue / Bandit / Audio)

```mermaid
flowchart LR
    subgraph SensingAndEvents["Senses & Universal Triggers"]
        SENSE["SensoryCortex / 5 Senses (64 B Observations)"]
        TRIG["UniversalTriggerSystem (Schmitt Hysteresis & Latch)"]
        WORLD["World State (Weather, Time, Threats, Exertion)"]
    end

    subgraph ChoreographyAndPsych["Choreography & Character Psychology"]
        CHOREO["EncounterChoreographer & NpcPathAndBlocking"]
        PSYCH["Character Psychology (PAD Emotion, Trust, Grudge, Nemesis)"]
    end

    subgraph FrontierMacro["Frontier Macro-AI Layer (engine::ai::frontier)"]
        CROWD["GpuMassiveCrowdSim (40-Core Metal 100K+ Agents, 32 B/ag)"]
        BRIDGE["CrowdHeroBridge (Zero-Pop GPU <-> CPU ORCA)"]
        DLG["EmergentDialogueSystem (Fact Rules, Turn-Taking, Preemption)"]
        BANDIT["CampaignAdaptationDirector (Hybrid Thompson Bandit + Guardrails)"]
    end

    subgraph DownstreamConsumers["Execution, Persistence & Audio"]
        CPUORCA["CrowdSteeringSystem (18C ORCA) & SquadDirector"]
        SAVE["AtomicSaveJournal (HMAC-SHA256 + CRC32)"]
        AUDIO["HardwareRtAcoustics & PartitionedConvolution / VocalSynth"]
    end

    SENSE -->|"Alert / Threat Facts"| DLG
    SENSE -->|"Explosion / Hazard Pos"| CROWD
    TRIG -->|"Beat / Encounter Start"| CHOREO
    WORLD -->|"Weather / Rain / Time Facts"| DLG
    WORLD -->|"EncounterContext Weights"| BANDIT
    PSYCH -->|"Trust / Faction / Morale / Exertion"| DLG

    BANDIT -->|"Assigned TacticalDoctrine"| CHOREO
    CHOREO -->|"Encounter Outcome & Defeat Flag"| BANDIT
    CHOREO -->|"Active Hero Steering Goals"| CPUORCA

    CROWD -->|"Pass 4 Promotion <= heroRadiusCm"| BRIDGE
    BRIDGE -->|"CrowdAgentDesc (m, XY)"| CPUORCA
    CPUORCA -->|"Demotion > heroRadius + hyst"| BRIDGE
    BRIDGE -->|"Pass 0b O(1) Re-Insertion"| CROWD

    DLG -->|"DialogueEvent (LineStarted / Interrupted / Resumed)"| AUDIO
    BANDIT -->|"1,540 B OCBD Binary"| SAVE
```

---

## 2. `GpuMassiveCrowdSim`: 40-Core Metal 100K+ Spatial-Hash Crowd Architecture

**Shared ABI Header:** `OrraMetal/Engine/AI/Frontier/GpuMassiveCrowdSim.h`  
**Host C++20 Controller:** `OrraMetal/Engine/AI/Frontier/GpuMassiveCrowdSim.hpp`  
**Metal Compute Shaders:** `OrraMetal/Engine/AI/Frontier/GpuMassiveCrowdSim.metal`  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Frontier/gpu_massive_crowd_sim_config.json` (Registry key: `"AI/Frontier/GpuMassiveCrowdSim"`)

### 2.1 Single-Encoder 4-Pass Metal Compute Pipeline (8 Kernels)

To minimize command submission overhead on Apple M5 Max's 40-core GPU, **all 4 simulation stages (8 distinct Metal kernels) execute sequentially inside a single `MTLComputeCommandEncoder`**. Metal's implicit compute pass memory barriers guarantee coherence between consecutive dispatches without CPU round-trips until the final `[cmd waitUntilCompleted]` (or async completion handler in production):

| Pass | Metal Kernel Name | Grid Threads | Threadgroup Size | Purpose & Algorithmic Highlights |
|---|---|---:|---:|---|
| **Pass 0** | `gpuCrowdClear` | `max(hashTableSize, 12)` | `min(threadgroupSize, 256)` | Zeroes `cellCounts[0..hashTableSize-1]` and all `12` words of `GpuCrowdCounters` in one coalesced sweep. |
| **Pass 0b** | `gpuCrowdApplyDemotions` | `demoteCount` (skipped if `0`) | `min(tg, 64)` | O(1) pop-free CPU → GPU hero re-insertion via `agentIdToSlot[rec.agentId]`. Clears `kCrowdFlagPromotedHero`, sets `kCrowdFlagActive`, converts `CrowdStatePromotedHero` → `CrowdStateWalk`. Increments `counters[2]` (`demotedCount`) or `counters[3]` (`demotionMissCount`). |
| **Pass 1** | `gpuCrowdHashCount` | `agentCount` | `tg` (default `256`) | Converts `posXZ` to integer 2D cell via `worldPosToCell2D`, computes 2D Z-order Morton bucket `h = mortonSpatialHash2D(...)`, stores `agentCell[gid] = h`, and captures `agentRank[gid] = atomic_fetch_add_explicit(&cellCounts[h], 1, relaxed)`. |
| **Pass 2a** | `gpuCrowdPrefixSum512` | `blocks * 256` (`512` elems/TG) | **Fixed `256`** | Hardware SIMD-group exclusive prefix sum (`simd_prefix_exclusive_sum` + `simd_sum`), 2 elements per thread (`512` elements per 256-thread TG). Multi-level scan (`L0` → `L1` → `L2`) scales up to `512³ = 134,217,728` buckets with zero arbitrary ceilings. |
| **Pass 2b** | `gpuCrowdPrefixSumAddBlocks` | `ceil(scanElemCount / 2)` | `tg` (default `256`) | Adds scanned parent block sums back into child prefix array (`2` elements per thread) for `L1` (if `blocksL2 > 1`) and `L0` (if `blocksL1 > 1`). |
| **Pass 2c** | `gpuCrowdScatter` | `agentCount` | `tg` (default `256`) | Zero-atomic Morton-coherent scatter into `agentsSorted[slot]` and `agentIdsSorted[slot]` where `slot = cellOffsets[h] + agentRank[gid]`. Simultaneously refreshes O(1) bijection `agentIdToSlot[id] = slot`. |
| **Pass 3** | `gpuCrowdStepAvoidAndPanic` | `agentCount` | `tg` (default `256`) | Reads Morton-sorted `agentsSorted` (`bufAgentsB`) and writes integrated `agentsOut` (`bufAgentsA`). Evaluates bilinear `half2` flow field, radial threats, coalesced 3×3 neighborhood (`kSpiralOffsets3x3[9]`), social forces, hard contact, predictive TTC VO, bidirectional lanes, panic contagion, wall bounds, turn-rate clamp, and SIMD-coalesced atomic telemetry (`counters[4..6]`). |
| **Pass 4** | `gpuCrowdLodAndPromote` | `agentCount` | `tg` (default `256`) | Classifies every active agent against `heroRadiusCm`, `lodNearRadiusCm`, `lodMidRadiusCm`, packs 2-bit LOD tier into `flags[9:8]`, atomically promotes unpromoted `CrowdLodHero` agents into `outPromotions` (`counters[0]` / overflow `counters[1]`), performs **dirty-only 32 B writeback**, and emits SIMD-coalesced LOD counts (`counters[8..11]`). |

> **Ping-Pong Swap Invariant:** Pass 2c scatters `bufAgentsA → bufAgentsB` and `bufAgentIdsA → bufAgentIdsB`. Pass 3 reads `bufAgentsB` and writes updated state directly back into `bufAgentsA` (preserving the exact Morton-sorted slot order created in Pass 2c). Pass 4 reads `bufAgentsA` and `bufAgentIdsB`. Therefore, after commit, the host performs **`std::swap(bufAgentIdsA, bufAgentIdsB)`** (while `bufAgentsA` already holds the latest sorted agents), keeping `bufAgentsA[s]`, `bufAgentIdsA[s]`, and `bufAgentIdToSlot[id]` 100% synchronized for the next tick's Pass 0b demotions!

### 2.2 Complete Metal Kernel Buffer Binding Reference

| Kernel | `[[buffer(0)]]` | `[[buffer(1)]]` | `[[buffer(2)]]` | `[[buffer(3)]]` | `[[buffer(4)]]` | `[[buffer(5)]]` | `[[buffer(6)]]` | `[[buffer(7)]]` | `[[buffer(8)]]` |
|---|---|---|---|---|---|---|---|---|---|
| `gpuCrowdClear` | `cellCounts` (`RW`) | `counters` (`RW`) | `params` (`const`) | — | — | — | — | — | — |
| `gpuCrowdApplyDemotions` | `demotions` (`R`) | `agentsA` (`RW`) | `agentIdsA` (`R`) | `agentIdToSlot` (`R`) | `counters` (`atomic`) | `params` (`const`) | — | — | — |
| `gpuCrowdHashCount` | `agentsA` (`R`) | `cellCounts` (`atomic`) | `agentCell` (`W`) | `agentRank` (`W`) | `params` (`const`) | — | — | — | — |
| `gpuCrowdPrefixSum512` | `inCounts` (`R`) | `outOffsets` (`W`) | `blockSums` (`W`) | `params` (`const`) | — | — | — | — | — |
| `gpuCrowdPrefixSumAddBlocks` | `offsets` (`RW`) | `scannedBlockSums` (`R`) | `params` (`const`) | — | — | — | — | — | — |
| `gpuCrowdScatter` | `agentsA` (`R`) | `agentIdsA` (`R`) | `agentCell` (`R`) | `agentRank` (`R`) | `cellOffsets` (`R`) | `agentsB` (`W`) | `agentIdsB` (`W`) | `agentIdToSlot` (`W`) | `params` (`const`) |
| `gpuCrowdStepAvoidAndPanic` | `agentsB` (`R`) | `cellCounts` (`R`) | `cellOffsets` (`R`) | `flowField` (`half2 R`) | `threats` (`R`) | `agentsA` (`W`) | `counters` (`atomic`) | `params` (`const`) | — |
| `gpuCrowdLodAndPromote` | `agentsA` (`RW`) | `agentIdsB` (`R`) | `outPromotions` (`W`) | `counters` (`atomic`) | `params` (`const`) | — | — | — | — |

### 2.3 Single-Encoder Frame Sequence & GPU ↔ CPU Hero Bridge

```mermaid
sequenceDiagram
    participant CPU as "Host CPU & CrowdHeroBridge"
    participant ORCA as "CPU CrowdSteeringSystem (18C ORCA)"
    participant GPU as "Apple Silicon Metal GPU (1 Encoder)"

    CPU->>ORCA: "step(dt, 18C) active promoted heroes"
    CPU->>CPU: "collectDemotions(cameraPosXZ, cpuCrowd)"
    Note over CPU: "Heroes beyond heroRadiusCm + heroHysteresisCm packed to FrontierHeroDemotionRecord"
    CPU->>GPU: "uploadDemotions() + uploadThreats() + setBytes(GpuCrowdSimParams)"

    activate GPU
    GPU->>GPU: "Pass 0: gpuCrowdClear (cellCounts + 12 counters)"
    GPU->>GPU: "Pass 0b: gpuCrowdApplyDemotions (O(1) via agentIdToSlot)"
    GPU->>GPU: "Pass 1: gpuCrowdHashCount (Morton 2D hash + atomic rank)"
    GPU->>GPU: "Pass 2a/2b: Multi-Level gpuCrowdPrefixSum512 + AddBlocks"
    GPU->>GPU: "Pass 2c: gpuCrowdScatter (A->B Morton-sorted + update agentIdToSlot)"
    GPU->>GPU: "Pass 3: gpuCrowdStepAvoidAndPanic (B->A 3x3 Social/VO/Lane/Panic)"
    GPU->>GPU: "Pass 4: gpuCrowdLodAndPromote (Dirty writeback + atomic outPromotions)"
    deactivate GPU

    GPU-->>CPU: "UMA Shared Memory Visible (bufCounters, bufHeroPromotions)"
    CPU->>CPU: "std::swap(bufAgentIdsA, bufAgentIdsB)"
    CPU->>ORCA: "ingestPromotions(heroPromotions(), cpuCrowd)"
    Note over CPU,ORCA: "Zero-pop cm/XZ -> m/XY transfer, duplicate-guarded by agentId"
```

### 2.4 Crowd Agent State & Hero Promotion/Demotion Hysteresis Statechart

```mermaid
stateDiagram-v2
    [*] --> CrowdStateIdle : "makeCrowdAgent (speed <= 5 cm/s, panic < threshold)"
    [*] --> CrowdStateWalk : "makeCrowdAgent (speed > 5 cm/s, panic < threshold)"
    [*] --> CrowdStateFlee : "makeCrowdAgent (panic >= panicFleeThreshold)"

    CrowdStateIdle --> CrowdStateWalk : "velSq > 25 cm^2/s^2"
    CrowdStateWalk --> CrowdStateIdle : "velSq <= 25 cm^2/s^2 (near goal)"
    CrowdStateWalk --> CrowdStateRun : "velSq > 1.3 * desiredSpeed^2"
    CrowdStateRun --> CrowdStateWalk : "velSq <= 1.3 * desiredSpeed^2"

    CrowdStateIdle --> CrowdStateFlee : "panicA >= panicFleeThreshold (blast or contagion)"
    CrowdStateWalk --> CrowdStateFlee : "panicA >= panicFleeThreshold"
    CrowdStateRun --> CrowdStateFlee : "panicA >= panicFleeThreshold"
    CrowdStateFlee --> CrowdStateWalk : "panicA < panicFleeThreshold (natural panicDecayRate)"

    CrowdStateIdle --> CrowdStatePromotedHero : "Pass 4: dist <= heroRadiusCm and slot < maxHeroPromotions"
    CrowdStateWalk --> CrowdStatePromotedHero : "Pass 4: dist <= heroRadiusCm and slot < maxHeroPromotions"
    CrowdStateRun --> CrowdStatePromotedHero : "Pass 4: dist <= heroRadiusCm and slot < maxHeroPromotions"
    CrowdStateFlee --> CrowdStatePromotedHero : "Pass 4: dist <= heroRadiusCm and slot < maxHeroPromotions"

    note right of CrowdStatePromotedHero
        kCrowdFlagPromotedHero bit set.
        Pass 3 skips GPU integration (preserves slot).
        Pass 4 skips double-promotion.
        CPU CrowdSteeringSystem owns full ORCA + AI.
    end note

    CrowdStatePromotedHero --> CrowdStateWalk : "Pass 0b Demotion: dist > heroRadiusCm + heroHysteresisCm and panic < thresh"
    CrowdStatePromotedHero --> CrowdStateFlee : "Pass 0b Demotion: dist > heroRadiusCm + heroHysteresisCm and panic >= thresh"

    CrowdStateIdle --> CrowdStateDisabled : "kCrowdFlagActive cleared"
    CrowdStateWalk --> CrowdStateDisabled : "kCrowdFlagActive cleared"
    CrowdStateDisabled --> CrowdStateIdle : "kCrowdFlagActive restored"
```

### 2.5 Mathematical Specification of Pass 1–4 Physics & Spatial Hashing

#### 1. Locality-Preserving 2D Z-Order Morton Spatial Hash (`GpuMassiveCrowdSim.h:292-310`)
Agents are mapped to 2D grid cells `(cx, cz) = floor(posXZ * invCellSizeCm)`. Coordinates are biased by `+0x8000` so negative world coordinates near the origin remain contiguous on the low 16-bit Z-order curve, interleaved via `mortonPart1By1`, and folded cleanly into any power-of-two `hashTableSize` (`hashMask = hashTableSize - 1`, `hashBits = countr_zero(hashTableSize)`):

$$\text{low} = \text{part1By1}(u_x \mathbin{\&} \text{0xFFFF}) \mathbin{|} \bigl(\text{part1By1}(u_z \mathbin{\&} \text{0xFFFF}) \ll 1\bigr)$$
$$\text{hiMix} = \bigl((u_x \gg 16) \cdot 73856093\bigr) \oplus \bigl((u_z \gg 16) \cdot 19349663\bigr)$$
$$h = \bigl(\text{low} \oplus (\text{low} \gg \text{hashBits}) \oplus \text{hiMix}\bigr) \mathbin{\&} \text{hashMask}$$

Because Pass 2c scatters agents into contiguous Morton-hash order, Pass 3 threads within the same 32-wide Apple Silicon SIMD-group read spatially adjacent neighbors out of shared L1/L2 cache lines when iterating `kSpiralOffsets3x3[9]` (`(0,0), (+1,0), (-1,0), (0,+1), (0,-1), (+1,+1), (-1,+1), (+1,-1), (-1,-1)`). Notice center-first ordering ensures that if density saturates `maxNeighborsPerAgent` (default `32`), immediate overlapping and cardinal neighbors are **always** evaluated before diagonal cells.

#### 2. Bilinear `half2` Flow-Field Steering (`GpuMassiveCrowdSim.metal:33-59, 251-270`)
Flow vectors are packed into `4 B/cell` (`half2`, built host-side via `packFlowHalf2(dirX, dirZ)` using native ARM64 `__fp16` instructions). At `128 × 128` cells (`400 cm` = `4 m` per cell covering `512 m × 512 m`), the entire flow grid consumes just **`64 KiB`**.
- When `kCrowdFlagUseFlowField` is set, `sampleFlowFieldBilinear()` evaluates cell-center-aligned bilinear coordinates `gx = (posX - flowOriginXCm) * flowInvCellSizeCm - 0.5`.
- When `kCrowdFlagBlendGoalWithFlow` is also set (and `goalDist > 1e-3 cm`), preferred direction blends `70%` normalized flow direction with `30%` direct-to-goal vector.
- Without flow-field override, agents within `arrivalRadiusCm` (default `60 cm`) scale desired speed linearly by `goalDist / arrivalRadiusCm`.

#### 3. Helbing-Molnar Social Force + Hard Contact + Predictive TTC Velocity Obstacles (`GpuMassiveCrowdSim.metal:382-412`)
For each active neighbor `b != s` within `neighborRadiusCm` (with a fast-reject guard skipping `sqrt`/`exp`/trig completely for calm distant neighbors outside avoidance range):
- **Exponential Social Repulsion:** Let $\text{minSep} = 2 r_{\text{agent}}$ (`70 cm` default) and $\text{gap} = \text{minSep} - d$:
  $$\mathbf{F}_{\text{soc}} \mathrel{+}= \hat{\mathbf{n}}_{AB} \cdot A_{\text{soc}} \cdot \exp\Bigl(\operatorname{clamp}\bigl(\tfrac{\text{gap}}{B_{\text{soc}}},\,-12,\,4\bigr)\Bigr)$$
- **Hard Body Overlap Response (`gap > 0`):** Adds linear elastic contact force $k_{\text{contact}} (\text{gap} / \text{minSep})\hat{\mathbf{n}}_{AB}$, positional projection $\Delta\mathbf{p} \mathrel{+}= \text{gap} \cdot g_{\text{pos}}\,\hat{\mathbf{n}}_{AB}$ (final total projection clamped to `0.65 * agentRadiusCm` per substep for unconditional stability), and inelastic normal velocity cancellation (`-0.55 * vRelN` whenever `vRelN < 0`).
- **Predictive TTC Velocity Obstacle (VO):** For approaching pairs ($\mathbf{r}_{rel} \cdot \mathbf{v}_{rel} > 0$, where $\mathbf{r}_{rel} = \mathbf{p}_B - \mathbf{p}_A$, $\mathbf{v}_{rel} = \mathbf{v}_A - \mathbf{v}_B$), compute closest approach time $t^* = \operatorname{clamp}((\mathbf{r}_{rel}\cdot\mathbf{v}_{rel})/\max(\|\mathbf{v}_{rel}\|^2, 1),\, 0,\, \tau_{\text{horizon}})$ and predicted separation $\mathbf{d}_{\text{pred}} = (\mathbf{p}_A - \mathbf{p}_B) + \mathbf{v}_{rel} t^*$. Whenever $\|\mathbf{d}_{\text{pred}}\| < R_{\text{avoid}}$ ($R_{\text{avoid}} = \text{minSep} \cdot \text{safetyMarginScale}$):
  $$\text{urgency} = \min\!\left(\frac{R_{\text{avoid}} - \|\mathbf{d}_{\text{pred}}\|}{\max(R_{\text{avoid}},1)\cdot\max(t^*, 0.12)},\; 1.5\right), \quad \mathbf{F}_{\text{vo}} \mathrel{+}= \hat{\mathbf{d}}_{\text{pred}} \cdot A_{\text{soc}} \cdot \text{urgency}$$

#### 4. Spontaneous Bidirectional Lane Formation (`GpuMassiveCrowdSim.metal:414-439`)
- Let $\hat{\mathbf{d}}_A$ be agent A's intended forward unit direction and $\hat{\mathbf{r}}_A = (\hat{d}_{A,z},\, -\hat{d}_{A,x})$ be the **clockwise 90° right-hand lateral normal** in the XZ plane (so Eastbound `(+1,0)` yields right-normal `(0,-1)` = lower Z, and Westbound `(-1,0)` yields `(0,+1)` = higher Z).
- **Opposing Stream (`panicA < panicFleeThreshold && dot(dirA, dirB) < -0.25`)**: If neighbor B is ahead in A's travel cone (`dot(relPos, dirA) > -agentRadiusCm`), inject lateral sidestep force:
  $$\mathbf{F}_{\text{lane}} \mathrel{+}= \hat{\mathbf{r}}_A \cdot k_{\text{right}} \cdot \Bigl(1 - \frac{d}{R_{\text{nb}}}\Bigr) \cdot \operatorname{clamp}(-\hat{\mathbf{d}}_A \cdot \hat{\mathbf{d}}_B,\, 0,\, 1)$$
- **Co-Directional Drafting (`dot(dirA, dirB) > 0.55 && d < laneAlignmentRadiusCm`)**: Smooth lateral velocity alignment $(\mathbf{v}_B - \mathbf{v}_A) \cdot k_{\text{align}} \cdot (1 - d / R_{\text{align}}) \cdot 0.02$.
- Verified quantitatively via `evaluateCorridorMetrics()` (`GpuMassiveCrowdSim.hpp:562-636`), which measures pairwise penetration `overlapFraction`, signed `laneSeparationCm = westMeanZCm - eastMeanZCm`, forward throughput `meanForwardProgressCmS`, and the **Helbing longitudinal lane order parameter** $\Phi \in [-1, +1]$ (`(sameBand - oppBand) / (sameBand + oppBand)` over `|dz| <= 90 cm`, `|dx| <= 600 cm`).

#### 5. Explosion Threat Impulses & Epidemic Panic Contagion Wave (`GpuMassiveCrowdSim.metal:272-288, 359-377, 442-482`)
- **Direct Threats:** Each `CrowdThreatImpulse` within `radiusCm` computes `norm = clamp(1 - dist / radiusCm, 0, 1)` and `falloff = pow(norm, max(falloffPower, 0.25))`, injecting `threatPanicAdd = max(threatPanicAdd, intensity * falloff)` and radial repulsion `away * threatFleeStrength * fleeWeight * falloff`.
- **Neighbor Panic Contagion:** Any neighbor `B` within `panicContagionRadiusCm` (`450 cm` default) whose quantized panic exceeds `panicARaw + 655` (`+0.01` hysteresis to suppress jitter) contributes excess panic weighted by $w_{\text{base}} = 1 - d / R_{\text{panic}}$. Crucially, the spatial panic gradient $\nabla p$ only adds $\hat{\mathbf{n}}_{AB} \cdot \text{excess} \cdot w_{\text{base}}$ when `dot(nAB, nb.velXZ) >= -10.0`—**a wake-rejection filter preventing decaying high-panic wakes behind an expanding wavefront from pulling fleeing agents backward into the blast!**
- **Panic Integration & Flee Synthesis:**
  $$p_A' = \operatorname{clamp}\bigl(p_A + k_{\text{contagion}} \Delta t \cdot \overline{\text{excess}},\; 0,\; 1\bigr)$$
  If `threatPanicAdd > 0`, `panicA = clamp(panicA + threatPanicAdd, 0, 1)`; otherwise `panicA = max(0, panicA - panicDecayRate * dt)`.
  Once `panicA >= panicFleeThreshold` (`0.25` default), speed scales by `(1 + panicSpeedBoostScale * panicA)`, voluntary max acceleration scales by `(1 + 0.5 * panicA)`, and `desiredVel` switches to a normalized composite of `threatFleeForce`, `panicGrad` (`1.0×`), aligned fleeing neighbors' mean velocity (`0.65×`), and body-heading momentum `fwdA` (`0.55×`, making panicked runners immune to single-frame head-on contact reversals).

#### 6. Integration, Corridor Wall Bounds & Heading Quantization (`GpuMassiveCrowdSim.metal:484-569`)
- Voluntary steering `steerAccel = goalAccel + socialForce + voForce + laneForce + threatFleeForce` is magnitude-clamped to `maxAccelNow`, while physical `contactForce` and `wallForce` remain un-clamped so agents never tunnel through walls or neighboring bodies.
- When `boundsEnabled != 0`, soft wall repulsion activates within `wallRepulsionDistCm` (`90 cm`), followed by exact clamping to `[boundsMin + agentRadiusCm, boundsMax - agentRadiusCm]` with inward normal velocity zeroed.
- Heading tracks `atan2(velNew.y, velNew.x)` when `newSpeedSq > 16.0` (`4 cm/s`), clamped by `maxTurnRateRadS * dt` (`5.5 rad/s`), and quantized into `int16_t headingSnorm` (`[-32767, +32767]` ≈ `0.0055°` resolution).

### 2.6 `CrowdHeroBridge` Unit & Plane Mapping (`GpuMassiveCrowdSim.hpp:384-546`)

`GpuMassiveCrowdSim` simulates in **centimeters on the XZ horizontal plane** (`posXZ = {xCm, zCm}`), whereas CPU `engine::ai::CrowdSteeringSystem` simulates in **meters on the XY horizontal plane** (`posM = {xM, yM, 0}`). `CrowdHeroBridge` guarantees exact zero-pop (`< 0.25 cm` including `1e-4 s` integration test tolerance, `0.000 cm` at handoff instant) bi-directional conversion:

| Direction | Conversion Performed by `CrowdHeroBridge` | Hysteresis & Anti-Duplicate Guard |
|---|---|---|
| **GPU → CPU (`ingestPromotions`)** | `posM = {posXZ.x * 0.01, posXZ.y * 0.01, 0}`, `velMps = velXZ * 0.01`, `heading = {cos(yaw), sin(yaw)}`, `radiusM = agentRadiusCm * 0.01`, `maxSpeedMps` & `prefVelMps` scaled by `(1 + panicSpeedBoostScale * panic01)` | Scans `activeHeroes_` by `agentId` to prevent duplicate CPU registration; GPU Pass 4 sets `kCrowdFlagPromotedHero` so the hero is never emitted twice. |
| **CPU → GPU (`collectDemotions`)** | `posXZ = {posM.x * 100, posM.y * 100}`, `velXZ = velM * 100`, `headingSnorm = packHeadingSnorm(atan2(head.y, head.x))`, restores preserved `goalXZ`, `faction`, `panic01`, and `preservedFlags` | Triggers ONLY when `dist(posXZ, cameraPosXZ) > heroRadiusCm + heroHysteresisCm` (`1800 + 250 = 2050 cm` default), eliminating camera-boundary thrashing! Deactivates CPU slot via `cpuCrowd.setActive(slot, false)`. |
| **Manual Override (`queueExplicitDemotion`)** | Accepts caller-provided `FrontierCrowdAgent` directly, strips `kCrowdFlagPromotedHero`, ensures `kCrowdFlagActive`, removes from `activeHeroes_` | Used for scripted teleports, cinematics, or forced despawn handoffs. |

---

## 3. Exact Byte-Offset ASCII Layouts, Wire Formats & GPU VRAM Ledger

Every transport struct across `GpuMassiveCrowdSim.h` and `EmergentDialogueAndCampaignAdaptation.hpp` is compile-time size-locked with `static_assert`.

### 3.1 `FrontierCrowdAgent` (`32 B` — Zero Padding, 4 Agents per 128 B M5 Max Cache Line)

```text
FrontierCrowdAgent (sizeof == 32 B, 8-byte aligned, CPU C++20 <-> Metal MSL identical ABI)
+------+------+------------------+---------------------------------------------------------------+
| Off  | Size | Type             | Field & Encoding                                              |
+------+------+------------------+---------------------------------------------------------------+
| 0x00 |  8 B | CrowdFloat2      | posXZ        : World horizontal position (cm, {x, z})         |
| 0x08 |  8 B | CrowdFloat2      | velXZ        : Horizontal velocity (cm/s, {vx, vz})           |
| 0x10 |  8 B | CrowdFloat2      | goalXZ       : Target destination (cm) or flow blend anchor   |
| 0x18 |  2 B | int16_t          | headingSnorm : Yaw [-pi, +pi] -> [-32767, +32767] (~0.0055°)  |
| 0x1A |  2 B | uint16_t         | panicUnorm   : Panic [0.0, 1.0] -> [0, 65535]                 |
| 0x1C |  1 B | uint8_t          | faction      : Faction / stream group ID (0..255)             |
| 0x1D |  1 B | uint8_t          | state        : CrowdAgentState (0=Idle..5=Disabled)           |
| 0x1E |  2 B | uint16_t         | flags        : Bitmask + 2-bit LOD tier (see below)           |
+------+------+------------------+---------------------------------------------------------------+

flags (uint16_t @ 0x1E) Bit Layout:
  Bit 15..10 : Reserved (0)
  Bit  9..8  : LOD Tier (kCrowdFlagLodMask = 0x0300, shift = 8): 0=Hero, 1=Near, 2=Mid, 3=Far
  Bit  7..5  : Reserved (0)
  Bit  4     : kCrowdFlagNoAvoidance      (0x0010) - Skip social/VO/lane forces (control/rail mode)
  Bit  3     : kCrowdFlagPromotedHero     (0x0008) - CPU CrowdSteering owns agent; Pass 3/4 skip
  Bit  2     : kCrowdFlagBlendGoalWithFlow(0x0004) - Blend 70% flow + 30% goal direction
  Bit  1     : kCrowdFlagUseFlowField     (0x0002) - Steer via bilinear half2 flowField
  Bit  0     : kCrowdFlagActive           (0x0001) - Agent active in simulation
```

### 3.2 GPU Bridge, Threat, Counter & Uniform Parameter Structs

```text
CrowdThreatImpulse (sizeof == 32 B)
+------+------+-------------+----------------------------------------------------------+
| 0x00 |  8 B | CrowdFloat2 | posXZ        : Threat epicenter (cm)                     |
| 0x08 |  4 B | float       | radiusCm     : Influence cutoff radius (cm)              |
| 0x0C |  4 B | float       | intensity    : Direct panic injection magnitude [0..1+]  |
| 0x10 |  4 B | float       | falloffPower : Radial decay exponent (>= 0.25)           |
| 0x14 |  4 B | float       | fleeWeight   : Multiplier on threatFleeStrength          |
| 0x18 |  4 B | uint32_t    | flags        : Threat flags (default 1u)                 |
| 0x1C |  4 B | uint32_t    | reserved     : Zero-initialized padding                  |
+------+------+-------------+----------------------------------------------------------+

FrontierHeroPromotionRecord (sizeof == 48 B)        FrontierHeroDemotionRecord (sizeof == 48 B)
+------+------+--------------------+                +------+------+--------------------+
| 0x00 |  4 B | uint32_t agentId   |                | 0x00 |  4 B | uint32_t agentId   |
| 0x04 |  4 B | uint32_t gpuSlot   |                | 0x04 |  4 B | uint32_t flags     |
| 0x08 |  4 B | float distToCamCm  |                | 0x08 |  4 B | uint32_t reserved0 |
| 0x0C |  4 B | uint32_t lodTier   |                | 0x0C |  4 B | uint32_t reserved1 |
| 0x10 | 32 B | FrontierCrowdAgent |                | 0x10 | 32 B | FrontierCrowdAgent |
+------+------+--------------------+                +------+------+--------------------+

GpuCrowdCounters (sizeof == 48 B = 12 x uint32_t atomic words)
+------+------+------------------------------------------------------------------------+
| Word | Off  | Field & Writer Kernel                                                  |
+------+------+------------------------------------------------------------------------+
| [0]  | 0x00 | promotedCount          (Pass 4 atomic slot counter)                    |
| [1]  | 0x04 | promotionOverflowCount (Pass 4 overflow when slot >= maxHeroPromotions)|
| [2]  | 0x08 | demotedCount           (Pass 0b successful CPU->GPU re-insertions)     |
| [3]  | 0x0C | demotionMissCount      (Pass 0b invalid agentId or broken slot map)    |
| [4]  | 0x10 | activeAgentsProcessed  (Pass 3 SIMD-coalesced active agent count)      |
| [5]  | 0x14 | panickedAgentCount     (Pass 3 SIMD-coalesced panic >= threshold count)|
| [6]  | 0x18 | overlapPairSamples     (Pass 3 SIMD-coalesced b > s overlap pairs)     |
| [7]  | 0x1C | reserved0              (0)                                             |
| [8]  | 0x20 | lodCounts[0]           (Pass 4 SIMD-coalesced CrowdLodHero count)      |
| [9]  | 0x24 | lodCounts[1]           (Pass 4 SIMD-coalesced CrowdLodNear count)      |
| [10] | 0x28 | lodCounts[2]           (Pass 4 SIMD-coalesced CrowdLodMid count)       |
| [11] | 0x2C | lodCounts[3]           (Pass 4 SIMD-coalesced CrowdLodFar count)       |
+------+------+------------------------------------------------------------------------+
```

```text
GpuCrowdSimParams (sizeof == 224 B = 56 x 4B, 16-byte aligned constant buffer)
+------+------------------+------+------------------+------+------------------+------+------------------+
| 0x00 | agentCount (u32) | 0x04 | maxAgents (u32)  | 0x08 | hashTableSize    | 0x0C | hashTableMask    |
| 0x10 | hashTableBits    | 0x14 | scanElementCount | 0x18 | maxNeighbors/Ag  | 0x1C | maxHeroPromos    |
| 0x20 | demoteCount      | 0x24 | threatCount      | 0x28 | flowGridWidth    | 0x2C | flowGridHeight   |
| 0x30 | dt (f32)         | 0x34 | cellSizeCm       | 0x38 | invCellSizeCm    | 0x3C | agentRadiusCm    |
| 0x40 | neighborRadiusCm | 0x44 | desiredSpeedCmS  | 0x48 | maxSpeedCmS      | 0x4C | maxAccelCmS2     |
| 0x50 | maxTurnRateRadS  | 0x54 | relaxationTimeS  | 0x58 | timeHorizonSec   | 0x5C | safetyMarginScl  |
| 0x60 | socialForceStr   | 0x64 | socialForceRngCm | 0x68 | contactStiffness | 0x6C | posCorrGain      |
| 0x70 | laneRightBiasStr | 0x74 | laneAlignStr     | 0x78 | laneAlignRadCm   | 0x7C | arrivalRadiusCm  |
| 0x80 | panicContRadCm   | 0x84 | panicContRate    | 0x88 | panicDecayRate   | 0x8C | panicFleeThresh  |
| 0x90 | panicSpdBoostScl | 0x94 | panicGradFleeStr | 0x98 | threatFleeStr    | 0x9C | flowOriginXCm    |
| 0xA0 | flowOriginZCm    | 0xA4 | flowInvCellSzCm  | 0xA8 | cameraPosXCm     | 0xAC | cameraPosZCm     |
| 0xB0 | heroRadiusCm     | 0xB4 | lodNearRadiusCm  | 0xB8 | lodMidRadiusCm   | 0xBC | boundsEnabled    |
| 0xC0 | boundsMinXCm     | 0xC4 | boundsMinZCm     | 0xC8 | boundsMaxXCm     | 0xCC | boundsMaxZCm     |
| 0xD0 | wallRepulDistCm  | 0xD4 | wallRepulStr     | 0xD8 | pad0 (0)         | 0xDC | pad1 (0)         |
+------+------------------+------+------------------+------+------------------+------+------------------+
```

### 3.3 Exact 17-Buffer GPU VRAM Ledger (`computeGpuCrowdMemoryFootprint`)

| Buffer Group | Metal Buffers | Formula (Bytes) | Default `100,000` Agents (`65K` hash) | Upward `131,072` Agents (`131K` hash) | Stress `250,000` Agents (`131K` hash) |
|---|---|---|---:|---:|---:|
| **Core Agent State** | `bufAgentsA` | `N × 32` | **3,200,000 B** (`3.05 MiB`) | **4,194,304 B** (`4.00 MiB`) | **8,000,000 B** (`7.63 MiB`) |
| **Sorted Scratch** | `bufAgentsB` | `N × 32` | **3,200,000 B** (`3.05 MiB`) | **4,194,304 B** (`4.00 MiB`) | **8,000,000 B** (`7.63 MiB`) |
| **Sort & ID Bijection** | `bufAgentIdsA/B`, `bufAgentIdToSlot`, `bufAgentCell`, `bufAgentRank` | `N × 5 × 4` | **2,000,000 B** (`1.91 MiB`) | **2,621,440 B** (`2.50 MiB`) | **5,000,000 B** (`4.77 MiB`) |
| **Spatial Hash & Scan** | `bufCellCounts`, `bufCellOffsets`, `bufBlockSumsL1/L2`, `bufDummySum` | `(2B + bL1 + bL2 + 4) × 4` | **524,820 B** (`512.5 KiB`) | **1,049,624 B** (`1.00 MiB`) | **1,049,624 B** (`1.00 MiB`) |
| **Flow Field & Bridge** | `bufFlowField`, `bufThreats`, `bufHeroPromotions`, `bufHeroDemotions`, `bufCounters` | `W×H×4 + T×32 + (P+D)×48 + 48` | **92,208 B** (`90.0 KiB`) | **104,496 B** (`102.0 KiB`) | **116,784 B** (`114.0 KiB`) |
| **Total GPU Logical** | **All 17 buffers combined** | Sum | **9,017,028 B (`8.60 MiB`)** | **12,164,168 B (`11.60 MiB`)** | **22,166,408 B (`21.14 MiB`)** |
| **All-In Bytes / Agent** | Logical (`allocatedSize` adds ≤16 KiB/buf) | `Total / N` | **90.17 B/agent** | **92.80 B/agent** | **88.67 B/agent** |
| **UE 5.9 MassEntity (`2,560 B/ag`)** | Comparable actor/fragment footprint | `N × 2,560` | `244.14 MiB` (**28.4× larger**) | `320.00 MiB` (**27.6× larger**) | `610.35 MiB` (**28.9× larger**) |

### 3.4 Dialogue & Campaign Bandit Structs and `"OCBD"` Binary Wire Format

```text
FactValue (8 B)                    FactEntry (12 B)               FactCriterion (24 B)
+------+------+---------------+    +------+------+-----------+    +------+------+----------------------+
| 0x00 |  1 B | FactValueKind |    | 0x00 |  4 B | FactKey   |    | 0x00 |  4 B | FactKey key          |
| 0x01 |  3 B | pad[3]        |    | 0x04 |  8 B | FactValue |    | 0x04 |  1 B | FactPredicateOp op   |
| 0x04 |  4 B | union{f,i,e}  |    +------+------+-----------+    | 0x05 |  1 B | uint8_t weight       |
+------+------+---------------+                                   | 0x06 |  1 B | uint8_t required     |
                                                                  | 0x07 |  1 B | uint8_t reserved     |
DialogueEvent (40 B)                                              | 0x08 |  8 B | FactValue minVal     |
+------+------+-----------------------+                           | 0x10 |  8 B | FactValue maxVal     |
| 0x00 |  1 B | DialogueEventKind     |                           +------+------+----------------------+
| 0x01 |  1 B | uint8_t priority      |
| 0x02 |  2 B | uint16_t turnIndex    |   CompiledRule (64 B — exact half 128 B cache line!)
| 0x04 |  4 B | uint32_t convId       |   +------+------+-------------------------------------------+
| 0x08 |  4 B | uint32_t speakerId    |   | 0x00 | 12 B | ruleId, conceptId, responseLineId (3xu32) |
| 0x0C |  4 B | uint32_t ruleId       |   | 0x0C |  8 B | criteriaOffset(4), criteriaCount(2), flg(2)|
| 0x10 |  4 B | uint32_t respLineId   |   | 0x14 |  4 B | priority(1), roleMask(1), pad(2)          |
| 0x14 |  4 B | ConceptId conceptId   |   | 0x18 | 16 B | speakerCd, globalCd, lineDur, specBias    |
| 0x18 |  4 B | uint32_t intRuleId    |   | 0x28 | 12 B | followupConcept, followupDelay, resumeCid |
| 0x1C |  4 B | uint32_t intLineId    |   | 0x34 | 12 B | memoryWriteKey(4), memoryWriteVal(8)      |
| 0x20 |  4 B | float timestampSec    |   +------+------+-------------------------------------------+
| 0x24 |  4 B | float specificityScr  |
+------+------+-----------------------+

BanditArmPosterior (sizeof == 32 B, 4 arms per 128 B cache line)
+------+------+------------------------------------------------------------------+
| 0x00 |  4 B | float    alpha             (Beta-Bernoulli pseudo-successes)     |
| 0x04 |  4 B | float    beta              (Beta-Bernoulli pseudo-failures)      |
| 0x08 |  4 B | float    gaussMean         (Normal-Normal posterior mean)        |
| 0x0C |  4 B | float    gaussPrecision    (Normal-Normal posterior precision)   |
| 0x10 |  4 B | float    effectivePulls    (Recency-discounted pull weight)      |
| 0x14 |  4 B | uint32_t totalPulls        (Lifetime cumulative pulls)           |
| 0x18 |  4 B | float    recentRewardEma   (Exponential moving average reward)   |
| 0x1C |  4 B | uint32_t lastEncounterIdx  (Last encounter index arm was pulled) |
+------+------+------------------------------------------------------------------+
```

#### `"OCBD"` Deterministic Little-Endian Binary Wire Layout (`CampaignAdaptationDirector::serializeToBuffer`)

```text
Total Bytes = 64 + (numContexts * 16) + (numContexts * windowSize * 4) + (numContexts * numTactics * 32) + 4
Default (4 contexts, 6 tactics, window 40): 64 + 64 + 640 + 768 + 4 = 1,540 Bytes exact!

+------------------+--------+----------------------------------------------------------------------+
| Byte Offset      | Size   | Wire Content (Little-Endian)                                         |
+------------------+--------+----------------------------------------------------------------------+
| 0x0000           |  4 B   | magic              = 0x4442434Fu ("OCBD")                            |
| 0x0004           |  4 B   | wireVersion        = 1u (kCampaignBanditWireVersion)                 |
| 0x0008           |  4 B   | numContexts        (>= 1)                                            |
| 0x000C           |  4 B   | numTactics         (>= 2)                                            |
| 0x0010           |  4 B   | windowSize         (>= 2)                                            |
| 0x0014           |  4 B   | playerLossStreak   (uint32_t)                                        |
| 0x0018           |  8 B   | totalEncounters    (uint64_t)                                        |
| 0x0020           | 32 B   | rngState[0..3]     (4 x uint64_t exact Xoshiro256** state)           |
+------------------+--------+----------------------------------------------------------------------+
| 0x0040           | 16*C B | ContextWindowMeta[C]: {writeCursor, filled, encountersInCtx, rsv}    |
| 0x0040 + 16*C    | 4*C*W  | windowHistory[C * W]: circular tacticId ring per context             |
| + 4*C*W          | 32*C*T | BanditArmPosterior[C * T]: exact IEEE-754 f32 & u32 fields           |
| EOF - 4          |  4 B   | CRC32 footer via engine::core::fastCrc32(bytes[0 .. EOF-4])          |
+------------------+--------+----------------------------------------------------------------------+
```

---

## 4. `EmergentDialogueSystem`: Fact-Driven Systemic Dialogue, Turn-Taking & Preemption

**Header:** `OrraMetal/Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp` (Part 1, lines 203–1498)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json` (`"dialogue"` block)

### 4.1 Concept Indexing, Tagged Facts & Layered Lookup Resolution

Rather than authoring brittle scripted dialogue trees, designers attach flat `DialogueRuleDesc` rules tagged with a 32-bit FNV-1a hashed `ConceptId` (`hashConcept("AmbientGossip")`, `hashConcept("CombatAlert")`; note `hashAiTag32` guarantees non-zero output by remapping `0u -> 1u`) and arbitrary `FactCriterion` predicates over `FactKey` (`hashFactKey("...")`).

#### Built-In Canonical `dialogue_facts::*` Keys (`EmergentDialogueAndCampaignAdaptation.hpp:232-244`)

| Constant | Canonical String Tag | Typical `FactValueKind` | Producer Subsystem |
|---|---|---|---|
| `dialogue_facts::kWeatherKind` | `"world.weather_kind"` | `Enum` | Weather / Biome Controller |
| `dialogue_facts::kRainIntensity` | `"world.rain_intensity"` | `Float` (`[0, 1]`) | Weather / Precipitation System |
| `dialogue_facts::kTimeOfDayHour` | `"world.time_of_day_hour"` | `Float` (`[0, 24)`) | World Clock / Sky Atmosphere |
| `dialogue_facts::kCombatAlertLevel` | `"combat.alert_level"` | `Float` (`[0, 1]`) | `SensoryCortex` / `SquadDirector` |
| `dialogue_facts::kThreatDistanceM` | `"combat.threat_distance_m"` | `Float` (meters) | Perception / Transient Query Fact |
| `dialogue_facts::kFactionId` | `"speaker.faction_id"` | `Enum` | Character / Faction Table |
| `dialogue_facts::kTrustScore` | `"speaker.trust"` | `Float` (`[-1, 1]` or `[0, 1]`) | `RelationshipsAndNemesis` |
| `dialogue_facts::kExertionLevel` | `"speaker.exertion"` | `Float` (`[0, 1]`) | Biomechanics / Vocal Effort |
| `dialogue_facts::kMoraleState` | `"speaker.morale_state"` | `Enum` | `SocialMemory` / `PersonalityAndEmotion` |
| `dialogue_facts::kTurnIndex` | `"dialogue.turn_index"` | `Int` (`0, 1, 2, ...`) | Injected automatically as `extraFact` during turn-taking |
| `dialogue_facts::kWasInterrupted` | `"dialogue.was_interrupted"` | `Bool` | Injected automatically as `extraFact` during `tryResumeInterrupted()` |

#### Four-Tier Layered Fact Resolution (`lookupLayeredFact`, lines 735–753)
When evaluating a criterion key, `EmergentDialogueSystem` checks layers from highest specificity (most transient) to broadest scope, returning the first match with **zero heap allocations**:
1. **`extraFact`** (1-slot internal override used by `startConversation` / `stepConversations` for `kTurnIndex`, and `tryResumeInterrupted` for `kWasInterrupted`).
2. **`localFacts`** (`std::span<const FactEntry>` passed per query—e.g. `kThreatDistanceM` or hit zone for an instantaneous combat bark).
3. **Per-Speaker Fact Slice** (`speakerFactPool_[base .. base + factCount]`, pre-allocated `defaultMaxSpeakers × defaultMaxFactsPerSpeaker`, linear scan over ≤16 entries stays inside a single cache line).
4. **Global World Fact Table** (`worldFacts_`, power-of-two `FixedFactTable` open-addressed linear-probing hash table using Murmur3 finalizer `mix32`).

#### All 10 `FactPredicateOp` Evaluators (`FactCriterion::evaluate`, lines 369–399)
- `Equal` / `NotEqual`: uses `|actual.asNumeric() - minVal.asNumeric()| <= 1e-4` when either operand is `FactValueKind::Float`, else exact bit equality `asBits()`.
- `Less`, `LessEqual`, `Greater`, `GreaterEqual`: compares `double` promoted `asNumeric()` against `minVal`.
- `InRange`: inclusive interval `actual.asNumeric() in [minVal.asNumeric(), maxVal.asNumeric()]`.
- `BitMaskAny` / `BitMaskAll`: bitwise `(actual.asBits() & mask) != 0` or `== mask`.
- `Exists`: returns `true` whenever `lookupLayeredFact(...) != nullptr`.

### 4.2 O(1) Concept Dispatch, Specificity Scoring & Anti-Repetition Cooldowns

Calling `compileRuleIndex()` once after registering rules sorts `conceptSortedRuleIndices_` deterministically by `(conceptId ASC, criteriaCount DESC, priority DESC, ruleId ASC)` and builds an open-addressed `conceptBuckets_` table (`2×` `defaultMaxConcepts` rounded to power of two).

During `queryBestRule(conceptId, speakerId, nowSec, localFacts, extraFact)`:
1. Looks up `ConceptBucket` in O(1). Rejects immediately if `indexDirty_` is true (caller forgot `compileRuleIndex()`).
2. Iterates only the rules belonging to `conceptId`, skipping any rule failing:
   - Role mask gate: `(r.roleMask & spRole) == 0u`
   - Once-only gate: `(r.flags & kDialogueRuleFlagOnceOnly) != 0u && ruleSpokenCount_[ruleIdx] > 0u`
   - Global cooldown gate: `nowSec < ruleGlobalExpiresSec_[ruleIdx]`
   - Per-speaker cooldown gate: `isSpeakerCooldownActive(speakerId, ruleIdx, nowSec)` (probes up to `32` slots in `speakerCooldowns_` keyed by `(uint64_t(speakerId) << 32) | ruleIdx` with SplitMix64 `mix64`).
3. Evaluates criteria contiguously from `criteriaPool_[r.criteriaOffset .. +r.criteriaCount]`. Any failed `required != 0` criterion immediately short-circuits the rule.
4. Computes specificity + novelty score:
   $$\text{Score}(r) = \left(\sum_{\text{req ok}} w_i\right) W_{\text{spec}} + \left(\sum_{\text{opt ok}} w_j\right) W_{\text{opt}} + r.\text{specificityBias} + \frac{W_{\text{novelty}}}{1 + \text{spokenCount}(r)}$$
   Default weights: $W_{\text{spec}} = 10.0$, $W_{\text{opt}} = 2.5$, $W_{\text{novelty}} = 1.5$.
5. Breaks ties within `1e-5f` deterministically by: **higher `priority` → lower `spokenCount` → earlier index in compiled bucket order**.
6. On commit (`commitRuleSpoken()`): sets global cooldown, increments `ruleSpokenCount_`, records per-speaker cooldown (evicting the oldest-expiring entry inside the 32-slot probe window if saturated—guaranteeing **O(1) bounded time and 0 heap allocations** forever!), and if `kDialogueRuleFlagWriteMemory` is set, writes `memoryWriteKey = memoryWriteVal` into `worldFacts_` so future rules remember what was said.

### 4.3 Multi-Speaker Turn-Taking, Priority Preemption & Checkpointed Resume Statechart

```mermaid
stateDiagram-v2
    [*] --> Idle : "Slot pre-allocated in init()"

    Idle --> Speaking : "startConversation(participants, initConcept, maxTurns) -> LineStarted (turn 0)"

    Speaking --> WaitingForTurn : "stepConversations: now >= lineEndSec AND turn+1 < maxTurns AND followupConcept valid -> LineFinished"
    Speaking --> Completed : "stepConversations: now >= lineEndSec AND (turn+1 >= maxTurns OR no followup) -> LineFinished + ConversationCompleted"

    WaitingForTurn --> Speaking : "stepConversations: now >= nextTurnDueSec AND nextSpeaker matches followupConcept -> LineStarted (turn+1)"
    WaitingForTurn --> Completed : "stepConversations: now >= nextTurnDueSec AND no rule matched -> ConversationCompleted"

    Speaking --> Interrupted : "submitUtteranceWithPreemption: incoming.priority >= conv.priority + margin -> LineInterrupted + LineStarted"
    WaitingForTurn --> Interrupted : "submitUtteranceWithPreemption: incoming.priority >= conv.priority + margin -> LineInterrupted + LineStarted"

    note right of Interrupted
        Checkpoint saved: interruptedResumeConcept
        (prevRule.resumeConceptId || pendingFollowup || currentConcept),
        interruptedRuleId, interruptedLineId, interruptedSpeakerId,
        interruptedTurnIndex, interruptedAtSec, resumeWindowSec.
    end note

    Interrupted --> Speaking : "tryResumeInterrupted: within resumeWindowSec AND all participants free AND rule matches (kWasInterrupted=true) -> ConversationResumed"
    Interrupted --> Completed : "tryResumeInterrupted: (now - interruptedAtSec) > resumeWindowSec"

    Completed --> Idle : "Slot immediately reusable by next startConversation()"
```

**Preemption Guard Details (`submitUtteranceWithPreemption`, lines 1157–1253):**
- A speaker busy with an active standalone alert (`nowSec < sp.busyUntilSec`) rejects any incoming utterance unless `incoming.priority >= sp.currentPriority + preemptionPriorityMargin` (default margin `20`).
- Likewise, an active conversation in `Speaking` or `WaitingForTurn` is preempted only when `incoming.priority >= conv.currentPriority + preemptionPriorityMargin`. A `CombatAlert` (`priority = 220`) cleanly interrupts `AmbientGossip` (`priority = 20`), whereas a subsequent `AmbientGossip` (`20`) is silently rejected while the combat alert is still playing.
- When `tryResumeInterrupted()` is called after danger clears, it checks: (1) `nowSec - interruptedAtSec <= resumeWindowSec` (default `20.0 s`), (2) **every participant** in the conversation has finished their alert (`nowSec >= sp.busyUntilSec`), and (3) a rule matches `interruptedResumeConcept` with `dialogue_facts::kWasInterrupted = true` injected.

### 4.4 Frontier AI Data Model (`classDiagram`)

```mermaid
classDiagram
    class GpuCrowdAgentComponent {
        +uint32_t crowdAgentId
        +uint8_t faction
        +uint8_t promotedToHero
        +uint16_t flags
    }
    class FrontierCrowdAgent {
        +CrowdFloat2 posXZ
        +CrowdFloat2 velXZ
        +CrowdFloat2 goalXZ
        +int16_t headingSnorm
        +uint16_t panicUnorm
        +uint8_t faction
        +uint8_t state
        +uint16_t flags
    }
    class CrowdHeroBridge {
        -GpuMassiveCrowdSimConfig cfg_
        -vector~ActiveHeroEntry~ activeHeroes_
        -vector~FrontierHeroDemotionRecord~ pendingDemotions_
        +ingestPromotions(records, cpuCrowd) uint32_t
        +collectDemotions(camXZ, cpuCrowd) uint32_t
        +queueExplicitDemotion(agentId, liveState) bool
    }
    class EmergentDialogueSystem {
        -vector~CompiledRule~ rules_
        -vector~FactCriterion~ criteriaPool_
        -FixedFactTable worldFacts_
        -vector~SpeakerRecord~ speakers_
        -vector~ActiveConversation~ conversations_
        +addRule(desc) bool
        +compileRuleIndex() void
        +queryBestRule(conceptId, speakerId, nowSec) DialogueQueryResult
        +startConversation(participants, conceptId, nowSec, maxTurns) uint32_t
        +submitUtteranceWithPreemption(speakerId, conceptId, nowSec) uint32_t
        +tryResumeInterrupted(convId, nowSec) bool
        +stepConversations(nowSec) uint32_t
    }
    class CampaignAdaptationDirector {
        -Xoshiro256 rng_
        -vector~BanditArmPosterior~ arms_
        -vector~ContextWindowMeta~ windowMeta_
        -vector~uint32_t~ windowHistory_
        -vector~uint32_t~ windowCounts_
        +selectTactic(contextId) TacticSelectionDecision
        +selectTacticWeighted(contextWeights) TacticSelectionDecision
        +recordOutcome(ctx, tactic, eff01, playerDefeated) void
        +serializeToBuffer(dst) Result
        +deserializeFromBuffer(src) Result
        +stateDigest() uint64_t
    }

    GpuCrowdAgentComponent ..> FrontierCrowdAgent : "maps crowdAgentId -> GPU slot"
    CrowdHeroBridge --> FrontierCrowdAgent : "promotes & demotes 48 B records"
    EmergentDialogueSystem *-- FixedFactTable : "worldFacts_"
    CampaignAdaptationDirector *-- BanditArmPosterior : "C x T 32 B posteriors"
```

---

## 5. `CampaignAdaptationDirector`: Discounted Hybrid Thompson Sampling & Fun Guardrails

**Header:** `OrraMetal/Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp` (Part 2, lines 1500–2288)  
**Mirrored Config:** `OrraMetal/Engine/Config/AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json` (`"campaign_director"` block)

### 5.1 Canonical Contexts, Tactical Doctrines & Arbitrary Upward Scaling

Built-in enums provide zero-overhead IDs for standard action-stealth campaigns while every internal buffer dynamically sizes to `(defaultNumContexts, defaultNumTactics)`—verified up to `16 × 24` in `FrontierAiNextGenTest.mm` Suite 0:

| `EncounterContext` (Default `4`) | ID | `TacticalDoctrine` (Default `6`) | ID | Typical Counter Role |
|---|---:|---|---:|---|
| `EncounterContext::Stealth` | `0` | `TacticalDoctrine::Flank` | `0` | Pincer flanking against anchored cover |
| `EncounterContext::OpenField` | `1` | `TacticalDoctrine::Ambush` | `1` | Concealed kill-zone traps along travel lanes |
| `EncounterContext::Indoors` | `2` | `TacticalDoctrine::RangedSuppression` | `2` | Area denial against open-ground advances |
| `EncounterContext::NightRain` | `3` | `TacticalDoctrine::ShieldWall` | `3` | Heavy front defense countering aggressive melee rush |
| *(Custom Context `4..N-1`)* | `4+` | `TacticalDoctrine::FireFlush` | `4` | Incendiary/smoke flush countering stealth players |
| | | `TacticalDoctrine::RetreatRegroup` | `5` | Tactical fall-back and reinforcement rally |

### 5.2 Hybrid Beta-Bernoulli + Normal-Normal Posterior & Discounted Recency Decay

Each `(contextId, tacticId)` pair maintains a 32-byte `BanditArmPosterior` combining two conjugate Bayesian distributions:
1. **Beta-Bernoulli Posterior `Beta(α, β)`** (exact bounded `[0, 1]` uncertainty, sampled via Marsaglia & Tsang (2000) `nextGamma(α) / (nextGamma(α) + nextGamma(β))`): captures binary/fractional success probability cleanly with asymmetric skewness near `0` and `1`.
2. **Normal-Normal Posterior `N(μ, 1/τ)`** (precision $\tau = \text{gaussPrecision}$, sampled via Box-Muller Normal clamped to `[0, 1]`): captures continuous effectiveness variance tightly once several encounters accumulate.

**Hybrid Thompson Draw (`selectTactic`, lines 1813–1827):**
$$S_a = w_\beta \cdot \tilde{\theta}_{\text{Beta}}(\alpha_a, \beta_a) + (1 - w_\beta) \cdot \operatorname{clamp}\!\left(\mu_a + \frac{Z}{\sqrt{\max(\tau_a, 10^{-4})}},\; 0,\; 1\right)$$
where $w_\beta = \text{thompson\_beta\_weight}$ (default `0.65`) and $Z \sim \mathcal{N}(0, 1)$.

**Continuous Multi-Context Blending (`selectTacticWeighted`, lines 1920–1997):**
When an encounter spans multiple environments (e.g., `0.70 * Stealth + 0.30 * NightRain`), `selectTacticWeighted()` computes normalized convex combinations of `(alpha, beta, gaussMean, gaussPrecision)` across all positive-weight contexts before drawing Thompson samples, enforcing the dominance cap against `dominantCtx`.

**Non-Stationary Playstyle Adaptation (`recordOutcome`, lines 2004–2046):**
Before applying the new encounter reward $r = \operatorname{clamp}(\text{tacticalEffectiveness01}, 0, 1)$, **every arm in `contextId`** decays exponentially toward its neutral prior by $\gamma = \text{recency\_decay\_gamma}$ (default `0.96`):
$$\alpha_a \leftarrow \alpha_0 + \gamma(\alpha_a - \alpha_0), \qquad \beta_a \leftarrow \beta_0 + \gamma(\beta_a - \beta_0)$$
$$\tau_{\text{ex}}' = \gamma \max(0, \tau_a - \tau_0), \qquad \tau_a' = \tau_0 + \tau_{\text{ex}}', \qquad \mu_a' = \frac{\tau_0 \mu_0 + \tau_{\text{ex}}' \mu_a}{\tau_a'}$$
Then the chosen arm absorbs the new conjugate observation ($\tau_{\text{obs}} = 1 / \sigma_{\text{obs}}^2$, default $1 / 0.08 = 12.5$):
$$\alpha_c \leftarrow \alpha_c + r, \qquad \beta_c \leftarrow \beta_c + (1 - r), \qquad \mu_c \leftarrow \frac{\tau_c \mu_c + \tau_{\text{obs}} r}{\tau_c + \tau_{\text{obs}}}, \qquad \tau_c \leftarrow \tau_c + \tau_{\text{obs}}$$
Because old evidence decays with half-life $\ln(0.5)/\ln(0.96) \approx 17$ encounters, if a player switches from Stealth to Aggressive Rush after 200 encounters, the director smoothly unlearns `FireFlush` (`< 15%`) and converges onto `ShieldWall` (`> 70%`) within ~50 encounters!

### 5.3 Three Hard Anti-Frustration & Fun Guardrails Decision Flowchart

```mermaid
flowchart TD
    In["selectTactic(contextId)"] --> Draw["Draw Hybrid Beta+Gaussian Thompson Scores S_a for all arms 0..T-1; find topPosteriorArm"]
    Draw --> QWin{"filled >= minWindowForDominanceClamp?"}
    QWin -- "Yes" --> Clamp["For each arm a: if projectedWindowShare(ctx, a) > maxCounterDominance + 1e-6 -> mask[a] = 0"]
    QWin -- "No" --> QMercy
    Clamp --> QEmpty{"All arms masked by rounding?"}
    QEmpty -- "Yes" --> Unlock["Safety Fallback: unmask single least-used arm in windowCounts_"]
    QEmpty -- "No" --> QMercy
    Unlock --> QMercy{"playerLossStreak >= antiFrustrationLossStreak AND eligibleCount > 1 AND topPosteriorArm eligible?"}
    QMercy -- "Yes" --> RollM{"U(0,1) < antiFrustrationMercyExploreProb?"}
    RollM -- "Yes" --> DropTop["Suppress topPosteriorArm (mask[top] = 0, wasAntiFrustrationMercy = true)"]
    RollM -- "No" --> QEps
    QMercy -- "No" --> QEps
    DropTop --> QEps{"U(0,1) < minExplorationEpsilon AND eligibleCount > 1?"}
    QEps -- "Yes" --> PickRand["Uniform random draw among eligible arms (wasExploration = true)"]
    QEps -- "No" --> PickMax["Pick argmax S_a among eligible arms; set wasDominanceClamped if unconstrainedBest != chosen"]
    PickRand --> Push["pushWindowSelection(ctx, chosen): O(1) circular eviction & windowCounts_ update"]
    PickMax --> Push
    Push --> Ret["Return TacticSelectionDecision (0 heap allocs)"]
```

> **Why `projectedWindowShare` Is Exact:** Before selecting an arm, `projectedWindowShare(ctx, a)` inspects `windowHistory_[writeCursor]`—the exact tactic that *would* be evicted if the circular buffer is full (`wm.filled == windowSize_`)—and evaluates `(curCnt + 1 - (willEvict == a ? 1 : 0)) / windowSize_`. Thus, the real sliding-window share **never** exceeds `max_counter_dominance` even by a single encounter!

### 5.4 Crash-Safe `AtomicSaveJournal` Persistence & Error Contract

`CampaignAdaptationDirector::serializeToBuffer(std::span<uint8_t>)` performs **0 heap allocations** and writes the deterministic `"OCBD"` payload (including exact `Xoshiro256**` PRNG state `s[0..3]` and circular `windowHistory_`). `deserializeFromBuffer()` validates every invariant **before mutating a single member variable** (transactional strong exception/failure safety) and recomputes `windowCounts_` directly from `windowHistory_` so corrupted count caches cannot desync:

| `CampaignSerializationError` | Trigger Condition | State Mutated? |
|---|---|---|
| `Ok` | Full validation passed; atomic state swap committed | Yes (atomic) |
| `BufferTooSmall` | `serializeToBuffer` destination `< serializedByteSize()` | No |
| `Truncated` | Input `< 68 B` or `< expectedSize` computed from header `(C, T, W)` | No |
| `TrailingBytes` | Input `> expectedSize` (rejects unframed garbage) | No |
| `InvalidMagic` | First 4 bytes `!= 0x4442434Fu` (`"OCBD"`) | No |
| `UnsupportedVersion` | Wire version `!= 1u` | No |
| `DimensionMismatch` | `nCtx == 0`, `nTac < 2`, `wSz < 2`, `writeCursor >= wSz`, `filled > wSz`, or any `tid >= nTac` | No |
| `NonFiniteValue` | Any arm float is `NaN`/`Inf`, or `alpha <= 0`, `beta <= 0`, or `gaussPrecision <= 0` | No |
| `ChecksumMismatch` | `fastCrc32(bytes[0..expectedSize-4]) != storedCrc` | No |

---

## 6. Complete Annotated Configuration Reference & Shipped Studio Presets

Both JSON files enforce strict schema parsing (`ConfigReader::finishStrict()`): unknown keys, missing keys, wrong types, or range/cross-field violations fail loudly with exact file path and key diagnostics.

### 6.1 `Engine/Config/AI/Frontier/gpu_massive_crowd_sim_config.json` (Registry Key: `"AI/Frontier/GpuMassiveCrowdSim"`)

| JSON Key | C++ Field (`GpuMassiveCrowdSimConfig`) | Default | Valid Range / Constraint | Behavioral Effect & Tuning Guidance |
|---|---|---:|---|---|
| `schema_version` | *(checked)* | `1` | Must be `1` | Strict schema guard (`SchemaVersionMismatch` otherwise) |
| `default_max_agents` | `defaultMaxAgents` | `100000` | `>= 1` | Default GPU crowd buffer capacity; zero upper cap (`131072`, `250000` verified) |
| `hash_table_buckets` | `hashTableBuckets` | `65536` | Power of 2, `>= 64` | 2D Morton spatial hash bucket count; raise to `131072` above `120K` agents |
| `cell_size_cm` | `cellSizeCm` | `200.0` | `>= 1.0` | Spatial hash grid cell edge (cm); ideally `~neighbor_radius_cm` so 3×3 covers full radius |
| `max_neighbors_per_agent` | `maxNeighborsPerAgent` | `32` | `>= 1` | Per-agent neighbor cap in Pass 3 spiral traversal (`24` for 250K stress, `40–48` dense ORCA) |
| `max_hero_promotions` | `maxHeroPromotions` | `256` | `>= 1` | GPU → CPU promotion buffer capacity per tick (`counters[1]` tracks overflow) |
| `max_hero_demotions` | `maxHeroDemotions` | `256` | `>= 1` | CPU → GPU demotion record capacity per tick |
| `max_threat_impulses` | `maxThreatImpulses` | `64` | `>= 1` | Simultaneous active explosions / radial threats per tick |
| `flow_grid_width` | `flowGridWidth` | `128` | `>= 1` | Bilinear `half2` flow field X cells (`128 × 400 cm = 512 m`) |
| `flow_grid_height` | `flowGridHeight` | `128` | `>= 1` | Bilinear `half2` flow field Z cells |
| `flow_cell_size_cm` | `flowCellSizeCm` | `400.0` | `>= 1.0` | World size per flow-field cell (cm) |
| `threadgroup_size` | `threadgroupSize` | `256` | Power of 2, `[32, 1024]` | Compute threadgroup size for passes 0, 1, 2b, 2c, 3, 4 (clamped `<= 256` in runner) |
| `agent_radius_cm` | `agentRadiusCm` | `35.0` | `>= 1.0` | Physical body radius (`minSep = 2 * agent_radius_cm = 70 cm`) |
| `neighbor_radius_cm` | `neighborRadiusCm` | `220.0` | `>= 1.0` | Avoidance & lane-formation interaction radius (cm) |
| `desired_speed_cm_s` | `desiredSpeedCmS` | `155.0` | `>= 0.0` | Baseline calm walking speed (`1.55 m/s`) |
| `max_speed_cm_s` | `maxSpeedCmS` | `280.0` | `>= 1.0`, **`>= desired_speed_cm_s`** | Hard calm speed cap (`2.80 m/s`); boosted further during panic |
| `max_accel_cm_s2` | `maxAccelCmS2` | `900.0` | `>= 1.0` | Voluntary steering acceleration limit (`9.0 m/s²`) |
| `max_turn_rate_rad_s` | `maxTurnRateRadS` | `5.5` | `>= 0.01` | Angular yaw slew rate cap (`~315°/s`) |
| `relaxation_time_sec` | `relaxationTimeSec` | `0.35` | `>= 0.02` | Goal-velocity relaxation constant $\tau$ in `(desiredVel - vel) / τ` |
| `time_horizon_sec` | `timeHorizonSec` | `1.6` | `>= 0.05` | Predictive TTC Velocity-Obstacle lookahead horizon (s) |
| `safety_margin_scale` | `safetyMarginScale` | `1.2` | `>= 1.0` | Multiplier on `2 * agent_radius_cm` for VO clearance envelope |
| `social_force_strength` | `socialForceStrength` | `820.0` | `>= 0.0` | Helbing-Molnar exponential repulsion & VO force amplitude (`cm/s²`) |
| `social_force_range_cm` | `socialForceRangeCm` | `50.0` | `>= 0.5` | Exponential social-force decay length $B_{\text{soc}}$ (cm) |
| `contact_stiffness` | `contactStiffness` | `2400.0` | `>= 0.0` | Linear body-overlap restoring acceleration (`cm/s²` at `gap == minSep`) |
| `position_correction_gain` | `positionCorrectionGain` | `0.6` | `[0.0, 1.0]` | Direct overlap depenetration gain (clamped to `0.65 * agentRadiusCm` total) |
| `lane_right_bias_strength` | `laneRightBiasStrength` | `420.0` | `>= 0.0` | Right-hand sidestep force against opposing streams (drives bidirectional lanes) |
| `lane_alignment_strength` | `laneAlignmentStrength` | `115.0` | `>= 0.0` | Co-directional drafting / lateral velocity alignment gain |
| `lane_alignment_radius_cm` | `laneAlignmentRadiusCm` | `185.0` | `>= 1.0` | Radius for same-stream lane alignment (cm) |
| `arrival_radius_cm` | `arrivalRadiusCm` | `60.0` | `>= 1.0` | Slowdown ramp radius when approaching `goalXZ` without flow field |
| `panic_contagion_radius_cm` | `panicContagionRadiusCm` | `450.0` | `>= 1.0` | Epidemic neighbor-to-neighbor panic transmission radius (cm) |
| `panic_contagion_rate` | `panicContagionRate` | `4.8` | `>= 0.0` | Diffusion rate of excess panic per second (`1/s`) |
| `panic_decay_rate` | `panicDecayRate` | `0.14` | `>= 0.0` | Natural calming rate when outside direct threats (`1/s`) |
| `panic_flee_threshold` | `panicFleeThreshold` | `0.25` | `[0.01, 0.99]` | Panic level triggering `CrowdStateFlee` and stampede steering |
| `panic_speed_boost_scale` | `panicSpeedBoostScale` | `0.85` | `>= 0.0` | Fractional speed multiplier at `panic == 1.0` (`+85%` sprint boost) |
| `panic_gradient_flee_strength` | `panicGradientFleeStrength` | `750.0` | `>= 0.0` | Steering weight along outward panic gradient & fleeing flock velocity |
| `threat_flee_strength` | `threatFleeStrength` | `1250.0` | `>= 0.0` | Direct radial escape acceleration away from `CrowdThreatImpulse` |
| `hero_radius_cm` | `heroRadiusCm` | `1800.0` | `>= 1.0` | Camera distance threshold (`18 m`) for GPU → CPU Hero Promotion (`CrowdLodHero`) |
| `hero_hysteresis_cm` | `heroHysteresisCm` | `250.0` | `>= 0.0` | Extra exit distance (`+2.5 m`) before CPU → GPU demotion (`20.5 m` total) |
| `lod_near_radius_cm` | `lodNearRadiusCm` | `4500.0` | `>= 1.0`, **`>= hero_radius_cm`** | Outer radius of `CrowdLodNear` (`45 m`) |
| `lod_mid_radius_cm` | `lodMidRadiusCm` | `12000.0` | `>= 1.0`, **`>= lod_near_radius_cm`** | Outer radius of `CrowdLodMid` (`120 m`); beyond this is `CrowdLodFar` |
| `wall_repulsion_dist_cm` | `wallRepulsionDistCm` | `90.0` | `>= 1.0` | Distance from corridor/arena bounds where soft wall repulsion starts |
| `wall_repulsion_strength` | `wallRepulsionStrength` | `1400.0` | `>= 0.0` | Soft boundary repulsion acceleration (`cm/s²`) |
| `ue_mass_entity_reference_bytes_per_agent` | `ueMassEntityRefBytesPerAgent` | `2560` | `>= 64` | Baseline UE 5.9 MassEntity byte cost used by `computeGpuCrowdMemoryFootprint()` |

### 6.2 `Engine/Config/AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json` (Registry Key: `"AI/Frontier/EmergentDialogueAndCampaignAdaptation"`)

#### `dialogue` Object (19 Keys)

| JSON Key (`dialogue.*`) | C++ Field (`EmergentDialogueConfig`) | Default | Valid Range | Behavioral Effect |
|---|---|---:|---|---|
| `default_max_rules` | `defaultMaxRules` | `512` | `>= 1` | Pre-reserved rule bank capacity (`64 B` per `CompiledRule`) |
| `default_max_criteria` | `defaultMaxCriteria` | `2048` | `>= 1` | Flat `criteriaPool_` capacity (`24 B` per `FactCriterion`) |
| `default_max_concepts` | `defaultMaxConcepts` | `128` | `>= 1` | Distinct concept capacity (allocates `bit_ceil(2 * max)` buckets) |
| `default_max_world_facts` | `defaultMaxWorldFacts` | `256` | `>= 1` | Global `FixedFactTable` capacity (50% max load factor) |
| `default_max_speakers` | `defaultMaxSpeakers` | `256` | `>= 1` | Pre-allocated `SpeakerRecord` pool capacity |
| `default_max_facts_per_speaker` | `defaultMaxFactsPerSpeaker` | `16` | `>= 1` | Fixed per-speaker fact slice in `speakerFactPool_` |
| `default_max_active_conversations` | `defaultMaxActiveConversations` | `32` | `>= 1` | Simultaneous multi-speaker conversations (`88 B` each) |
| `default_max_participants_per_conversation` | `defaultMaxParticipantsPerConversation` | `8` | `>= 2` | Max speakers in one turn-taking exchange |
| `default_max_cooldown_entries` | `defaultMaxCooldownEntries` | `2048` | `>= 8` | Per-speaker×rule cooldown hash table size (evicts oldest in 32-probe window) |
| `default_max_events_per_step` | `defaultMaxEventsPerStep` | `128` | `>= 1` | Recommended caller event buffer size for `stepConversations()` |
| `default_speaker_cooldown_sec` | `defaultSpeakerCooldownSec` | `8.0` | `>= 0.0` | Fallback per-speaker cooldown when `DialogueRuleDesc::speakerCooldownSec < 0` |
| `default_global_cooldown_sec` | `defaultGlobalCooldownSec` | `3.0` | `>= 0.0` | Fallback global rule cooldown when `globalCooldownSec < 0` |
| `default_followup_delay_sec` | `defaultFollowupDelaySec` | `0.45` | `>= 0.0` | Natural pause between turns when `followupDelaySec < 0` |
| `default_resume_window_sec` | `defaultResumeWindowSec` | `20.0` | `>= 0.0` | Max elapsed time after interruption before `tryResumeInterrupted` expires |
| `specificity_criterion_weight` | `specificityCriterionWeight` | `10.0` | `>= 0.01` | Score multiplier per weighted required criterion match |
| `optional_criterion_weight` | `optionalCriterionWeight` | `2.5` | `>= 0.0` | Score multiplier per weighted optional (`required == 0`) criterion match |
| `novelty_bonus_weight` | `noveltyBonusWeight` | `1.5` | `>= 0.0` | Decaying bonus `novelty / (1 + spokenCount)` favoring fresh lines |
| `preemption_priority_margin` | `preemptionPriorityMargin` | `20` | `[1, 255]` | Minimum priority delta required for an utterance to interrupt active speech |
| `ue_reference_bytes_per_rule` | `ueReferenceBytesPerRule` | `2048` | `>= 64` | Baseline UE 5.9 dialogue rule cost for `memoryFootprint()` reporting |

#### `campaign_director` Object (17 Keys + 2 Cross-Field Invariants)

| JSON Key (`campaign_director.*`) | C++ Field (`CampaignAdaptationConfig`) | Default | Valid Range / Constraint | Behavioral Effect |
|---|---|---:|---|---|
| `default_num_contexts` | `defaultNumContexts` | `4` | `>= 1` | Number of encounter contexts (`Stealth`, `OpenField`, `Indoors`, `NightRain`, ...) |
| `default_num_tactics` | `defaultNumTactics` | `6` | `>= 2` | Number of tactical doctrine arms per context |
| `dominance_window_encounters` | `dominanceWindowEncounters` | `40` | `>= 2` | Sliding circular history length per context for counter-dominance tracking |
| `min_window_for_dominance_clamp` | `minWindowForDominanceClamp` | `6` | `>= 1`, **`<= dominance_window_encounters`** | Minimum fills in context before dominance ceiling engages |
| `prior_alpha` | `priorAlpha` | `1.5` | `>= 0.05` | Initial & decay-target Beta prior $\alpha_0$ (weakly informative symmetric prior) |
| `prior_beta` | `priorBeta` | `1.5` | `>= 0.05` | Initial & decay-target Beta prior $\beta_0$ |
| `prior_gauss_mean` | `priorGaussMean` | `0.5` | `[0.0, 1.0]` | Initial & decay-target Normal posterior mean $\mu_0$ |
| `prior_gauss_precision` | `priorGaussPrecision` | `12.0` | `>= 0.01` | Initial & decay-target Normal posterior precision $\tau_0$ |
| `observation_noise_variance` | `observationNoiseVariance` | `0.08` | `>= 1e-4` | Observation noise variance $\sigma_{\text{obs}}^2$ ($\tau_{\text{obs}} = 12.5$) |
| `recency_decay_gamma` | `recencyDecayGamma` | `0.96` | `[0.01, 1.0]` | Per-encounter exponential discount factor (`1.0` = infinite memory; `< 0.96` = faster pivot) |
| `reward_ema_alpha` | `rewardEmaAlpha` | `0.2` | `[0.001, 1.0]` | Telemetry smoothing factor for `BanditArmPosterior::recentRewardEma` |
| `thompson_beta_weight` | `thompsonBetaWeight` | `0.65` | `[0.0, 1.0]` | Blend weight between Beta sample (`0.65`) and Gaussian sample (`0.35`) |
| `min_exploration_epsilon` | `minExplorationEpsilon` | `0.1` | `[0.0, 0.95]` | Guaranteed uniform exploration probability across eligible arms |
| `max_counter_dominance` | `maxCounterDominance` | `0.85` | `[0.10, 1.0]`, **`>= 1 / default_num_tactics`** | Hard sliding-window ceiling preventing repetitive single-counter spam |
| `anti_frustration_loss_streak` | `antiFrustrationLossStreak` | `3` | `>= 1` | Consecutive player defeats before mercy relief activates |
| `anti_frustration_mercy_explore_prob` | `antiFrustrationMercyExploreProb` | `0.65` | `[0.0, 1.0]` | Probability of suppressing `topPosteriorArm` while player is on a loss streak |
| `ue_reference_bytes_per_arm` | `ueReferenceBytesPerArm` | `1024` | `>= 64` | Baseline UE 5.9 per-arm reference cost |

### 6.3 Shipped Engine Presets Overriding `AI/Frontier/*.json`

All 8 shipped presets verified directly on disk under `OrraMetal/Engine/Presets/`:

| Preset Path (`Engine/Presets/...`) | Target Config | Key Overrides | Target Scenario |
|---|---|---|---|
| `Genre/LargeBattle_CrowdsAndDestruction` | `gpu_massive_crowd_sim_config.json` | `default_max_agents=150000`, `hash_table_buckets=131072`, `max_hero_promotions/demotions=384`, `max_threat_impulses=128`, `panic_contagion_radius_cm=650`, `panic_contagion_rate=5.5`, `hero=2200`, `near=5500`, `mid=15000` | Large-scale siege / battlefield crowds with wider hero bubble & intense blast panic |
| `Performance/MassiveScale_StressBench` | `gpu_massive_crowd_sim_config.json` | `default_max_agents=250000`, `hash_table_buckets=131072`, `max_neighbors_per_agent=24`, `max_hero_promotions/demotions=512`, `threadgroup_size=256` | Quarter-million agent throughput stress test (~21.1 MiB logical VRAM) |
| `Subsystems/AI/HighDensity_ORCA_Crowd` | `gpu_massive_crowd_sim_config.json` | `hash_table_buckets=131072`, `cell_size_cm=180`, `max_neighbors_per_agent=40`, `max_hero_promotions/demotions=512`, `flow_grid=256×256`, `lane_right_bias=360`, `lane_alignment=165`, `panic_contagion_rate=6.2`, `hero=2200`, `near=5500`, `mid=15000` | High-density urban pedestrian plazas with higher-res flow fields & tighter neighbor fidelity |
| `Packs/GameplayAudioAndTech/AiAndTactics/CowardlyScavengers_FastFlee` | `gpu_massive_crowd_sim_config.json` | `panic_contagion_radius_cm=750`, `panic_contagion_rate=8.5`, `panic_decay_rate=0.06`, `panic_flee_threshold=0.12`, `panic_speed_boost_scale=1.25`, `panic_gradient_flee_strength=1350`, `threat_flee_strength=2200` | Hair-trigger chain-reaction stampedes for cowardly mobs |
| `Packs/GameplayAudioAndTech/AiAndTactics/GossipVillage_HighSocialMemory` | `emergent_dialogue_and_campaign_adaptation_config.json` | `dialogue`: `max_rules=2048`, `max_criteria=8192`, `max_world_facts=1024`, `max_speakers=512`, `max_facts_per_speaker=32`, `max_active_conversations=64`, `speaker_cd=5.0`, `global_cd=1.5`, `novelty_bonus=2.5` | Deep reactive settlement banter with rich per-speaker memory & strong novelty rotation |
| `Subsystems/AI/LivingCity_10K_ALife` | `emergent_dialogue_and_campaign_adaptation_config.json` | `dialogue`: `max_rules=1024`, `max_criteria=4096`, `max_speakers=512`, `max_active_conversations=64`, `speaker_cd=6.0`, `global_cd=2.0` | Open-world 10K A-Life city district chatter |
| `Packs/GameplayAudioAndTech/AiAndTactics/BossDuelist_AdaptiveHabit` | `emergent_dialogue_and_campaign_adaptation_config.json` | `campaign_director`: `reward_ema_alpha=0.35`, `recency_decay_gamma=0.92`, `min_exploration_epsilon=0.08`, `max_counter_dominance=0.88` | Aggressive boss/faction counter-adaptation with faster pivot (`γ = 0.92`) |
| `Subsystems/AI/TacticalSquad_MctsAndNeural` | `emergent_dialogue_and_campaign_adaptation_config.json` | `campaign_director`: `dominance_window_encounters=32`, `thompson_beta_weight=0.75`, `min_exploration_epsilon=0.08` | Tighter 32-encounter tactical adaptation window favoring Beta posterior |

---

## 7. Compilable End-to-End C++20 & Metal Integration Recipes

### 7.1 Recipe 1: Strict Config Loading, Upward Override & Opt-In ECS Setup

```cpp
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"

void setupFrontierAiConfigsAndEntities() {
    using namespace engine::core;
    using namespace engine::ai::frontier;

    ConfigRegistry reg( "OrraMetal" );

    // Optional upward partial override: zero arbitrary hard ceilings!
    reg.setEngineOverrideJson( "AI/Frontier/GpuMassiveCrowdSim", R"({
        "default_max_agents": 131072,
        "hash_table_buckets": 131072,
        "max_hero_promotions": 512,
        "max_neighbors_per_agent": 48
    })" );

    auto crowdCfgRes = GpuMassiveCrowdSimConfig::loadDefaultConfig( reg );
    auto socialCfgRes = EmergentDialogueAndCampaignAdaptationConfig::loadDefaultConfig( reg );
    if ( !crowdCfgRes || !socialCfgRes ) {
        // Fail loudly with exact file path, key, and range diagnostic
        return;
    }

    const GpuMassiveCrowdSimConfig& crowdCfg = *crowdCfgRes.value();
    const GpuCrowdMemoryFootprint vram = computeGpuCrowdMemoryFootprint( crowdCfg );
    // vram.coreBytesPerAgent == 32.0, vram.totalGpuLogicalBytes ~= 12.16 MiB for 131,072 agents!
    (void)vram;

    // Opt-in ECS components: static furniture/props pay 0 B / 0 cycles!
    GpuCrowdAgentComponent crowdMember{};
    crowdMember.crowdAgentId = 42u;
    crowdMember.faction = 1u;
    crowdMember.flags = uint16_t( kCrowdFlagActive | kCrowdFlagUseFlowField );

    EmergentDialogueSpeakerComponent guardSpeaker{};
    guardSpeaker.speakerId = 101u;
    guardSpeaker.factionId = 2u;
    guardSpeaker.roleMask = 0x01u; // Guard role bit

    CampaignDirectorListenerComponent squadListener{};
    squadListener.activeContextId = uint32_t( EncounterContext::Stealth );
    (void)crowdMember;
    (void)guardSpeaker;
    (void)squadListener;
}
```

### 7.2 Recipe 2: GPU Crowd Initialization, Flow Field, Threats & Zero-Pop `CrowdHeroBridge`

```cpp
#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include <array>
#include <cmath>
#include <vector>

void tickCrowdBridgeFrame( const engine::ai::frontier::GpuMassiveCrowdSimConfig& cfg,
                           engine::ai::frontier::CrowdHeroBridge& bridge,
                           engine::ai::CrowdSteeringSystem& cpuCrowd,
                           std::span<const engine::ai::frontier::FrontierHeroPromotionRecord> gpuPromos,
                           engine::ai::frontier::CrowdFloat2 cameraPosXZ,
                           float dtSec ) {
    using namespace engine::ai::frontier;

    // 1. Ingest newly promoted close-up GPU agents (<= heroRadiusCm) into CPU 18C ORCA
    const uint32_t added = bridge.ingestPromotions( gpuPromos, cpuCrowd, /*heroMassKg=*/75.0f );
    (void)added;

    // 2. Advance full CPU ORCA, combat AI, and choreography on promoted heroes
    cpuCrowd.step( dtSec, /*workerThreads=*/18u );

    // 3. Demote heroes that exited (heroRadiusCm + heroHysteresisCm) back to GPU queue
    const uint32_t demoteCount = bridge.collectDemotions( cameraPosXZ, cpuCrowd );

    // 4. Optional blast threat impulse for Pass 3 radial panic contagion wave
    const std::array<CrowdThreatImpulse, 1> threats = {
        makeThreatImpulse( CrowdFloat2{ 0.0f, 0.0f }, /*radiusCm=*/700.0f,
                           /*intensity=*/1.0f, /*falloffPower=*/1.0f, /*fleeWeight=*/1.4f ),
    };

    // 5. Build 224-byte GpuCrowdSimParams for next single-encoder 4-pass Metal dispatch
    const CrowdCorridorBounds corridor{ true, -7000.0f, -500.0f, 7000.0f, 500.0f };
    const GpuCrowdSimParams params = makeGpuCrowdSimParams(
        cfg, /*activeAgentCount=*/100000u, dtSec, cameraPosXZ,
        uint32_t( threats.size() ), demoteCount, corridor,
        CrowdFloat2{ -25600.0f, -25600.0f } );

    // Upload bridge.pendingDemotions() -> bufHeroDemotions, threats -> bufThreats,
    // encode Pass 0 -> 0b -> 1 -> 2a/2b/2c -> 3 -> 4 in one MTLComputeCommandEncoder,
    // then std::swap(bufAgentIdsA, bufAgentIdsB) after GPU completion!
    (void)params;
}
```

### 7.3 Recipe 3: Emergent 3-Turn Dialogue, Combat Preemption & Checkpointed Resume (0 Hot Allocs)

```cpp
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"
#include <array>

void runEmergentDialogueAndPreemption( const engine::ai::frontier::EmergentDialogueConfig& cfg ) {
    using namespace engine::ai::frontier;

    EmergentDialogueSystem dlg( cfg );
    const ConceptId kGossip     = hashConcept( "AmbientGossip" );
    const ConceptId kGossipT2   = hashConcept( "GossipTurn2" );
    const ConceptId kAlert      = hashConcept( "CombatAlert" );
    const ConceptId kResume     = hashConcept( "ResumeAfterAlert" );

    // High-specificity rule (rain + faction + trust) beats generic 1-criterion fallback
    const std::array<FactCriterion, 3> cRainGossip = {
        FactCriterion::ge( dialogue_facts::kRainIntensity, FactValue::fromFloat( 0.6f ) ),
        FactCriterion::eq( dialogue_facts::kFactionId,     FactValue::fromEnum( 2u ) ),
        FactCriterion::ge( dialogue_facts::kTrustScore,    FactValue::fromFloat( 0.7f ) ),
    };
    DialogueRuleDesc rTurn1{};
    rTurn1.ruleId            = 1002u;
    rTurn1.conceptId         = kGossip;
    rTurn1.responseLineId    = 5002u;
    rTurn1.priority          = 20u;
    rTurn1.lineDurationSec   = 1.6f;
    rTurn1.followupConceptId = kGossipT2;
    rTurn1.resumeConceptId   = kResume;
    rTurn1.criteria          = cRainGossip;
    (void)dlg.addRule( rTurn1 );

    const std::array<FactCriterion, 1> cAlert = {
        FactCriterion::ge( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.8f ), 2u, true ),
    };
    DialogueRuleDesc rAlert{};
    rAlert.ruleId          = 2001u;
    rAlert.conceptId       = kAlert;
    rAlert.responseLineId  = 9001u;
    rAlert.priority        = 220u; // Exceeds 20 + preemptionPriorityMargin(20)
    rAlert.lineDurationSec = 1.5f;
    rAlert.criteria        = cAlert;
    (void)dlg.addRule( rAlert );

    const std::array<FactCriterion, 2> cResume = {
        FactCriterion::eq( dialogue_facts::kWasInterrupted,   FactValue::fromBool( true ) ),
        FactCriterion::le( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.2f ) ),
    };
    DialogueRuleDesc rResume{};
    rResume.ruleId          = 3001u;
    rResume.conceptId       = kResume;
    rResume.responseLineId  = 7001u;
    rResume.priority        = 30u;
    rResume.lineDurationSec = 1.2f;
    rResume.criteria        = cResume;
    (void)dlg.addRule( rResume );

    // Build contiguous O(1) concept index once after setup!
    dlg.compileRuleIndex();

    // Update live world & speaker facts (0 allocs)
    (void)dlg.setWorldFact( dialogue_facts::kRainIntensity, FactValue::fromFloat( 0.85f ) );
    (void)dlg.setWorldFact( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.0f ) );
    const std::array<uint32_t, 2> patrol = { 101u, 102u };
    for ( uint32_t id : patrol ) {
        (void)dlg.setSpeakerFact( id, dialogue_facts::kFactionId, FactValue::fromEnum( 2u ) );
        (void)dlg.setSpeakerFact( id, dialogue_facts::kTrustScore, FactValue::fromFloat( 0.82f ) );
    }

    DialogueEvent startEv{};
    const uint32_t convId = dlg.startConversation( patrol, kGossip, /*nowSec=*/10.0f, /*maxTurns=*/2u, {}, &startEv );

    // Mid-line combat alert at t = 10.5s preempts gossip and saves checkpoint
    (void)dlg.setWorldFact( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.95f ) );
    std::array<DialogueEvent, 8> evBuf{};
    const uint32_t nPreempt = dlg.submitUtteranceWithPreemption( 101u, kAlert, 10.5f, {}, evBuf );
    // evBuf[0] == LineInterrupted (rule 1002), evBuf[1] == LineStarted (rule 2001)
    (void)nPreempt;

    // Alert finishes at t = 12.0s; danger clears at t = 13.0s -> clean resume!
    (void)dlg.setWorldFact( dialogue_facts::kCombatAlertLevel, FactValue::fromFloat( 0.05f ) );
    DialogueEvent resumeEv{};
    const bool resumed = dlg.tryResumeInterrupted( convId, 13.0f, {}, &resumeEv );
    (void)resumed;
}
```

### 7.4 Recipe 4: Thompson Bandit Multi-Context Selection & `AtomicSaveJournal` Persistence

```cpp
#include "Engine/AI/Frontier/EmergentDialogueAndCampaignAdaptation.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include <array>
#include <filesystem>
#include <vector>

void runCampaignBanditWithSaveJournal( const engine::ai::frontier::CampaignAdaptationConfig& cfg,
                                       const std::filesystem::path& saveDir,
                                       const engine::persistence::frontier::HmacKey& authKey ) {
    using namespace engine::ai::frontier;
    using namespace engine::persistence::frontier;

    CampaignAdaptationDirector director( cfg, /*seedVal=*/0x2030BA4Dull );

    // Blended nocturnal rainy stealth encounter (70% Stealth, 30% NightRain)
    const std::array<float, 4> ctxWeights = { 0.70f, 0.0f, 0.0f, 0.30f };
    const TacticSelectionDecision pick = director.selectTacticWeighted( ctxWeights );

    // Feed outcome after encounter resolves (tacticalEffectiveness01 in [0, 1])
    director.recordOutcome( pick.contextId, pick.tacticId, /*tacticalEffectiveness01=*/0.88f,
                            /*playerDefeated=*/false );

    // Zero-allocation deterministic binary serialization (1,540 B default, CRC32 footer)
    std::vector<uint8_t> payload( director.serializedByteSize(), 0u );
    const auto ser = director.serializeToBuffer( payload );
    if ( !ser )
        return;

    AtomicSaveJournalConfig jCfg{};
    jCfg.requireHmacVerification = true;
    AtomicSaveJournal journal( saveDir, jCfg, authKey );

    CommitMetadata meta{};
    meta.schemaVersion = 1u;
    meta.worldSeed = 0x2030CAFEull;
    (void)journal.commitSlot( "campaign_bandit", payload, meta );

    // Exact bit-for-bit restoration (identical stateDigest() and future Xoshiro256** trajectory!)
    if ( auto loaded = journal.loadWithRecovery( "campaign_bandit" ); loaded ) {
        CampaignAdaptationDirector restored( cfg, 0x0ull );
        if ( restored.deserializeFromBuffer( loaded.value().payload ) ) {
            const bool exactParity = ( restored.stateDigest() == director.stateDigest() );
            (void)exactParity;
        }
    }
}
```

---

## 8. Apple M5 Max Roofline Budgets, Determinism, Zero-Alloc Guarantees & Troubleshooting Runbook

### 8.1 Verified Performance Targets & Roofline Envelope (`FrontierAiNextGenTest.mm`)

| Subsystem & Benchmark Scenario | Verified Gate / Roofline Target | Hot-Path Heap Allocs | Memory Target |
|---|---:|---:|---|
| **100,000-Agent 4-Pass Metal GPU Crowd** (`128×128` flow, 400m plaza) | **`p50 < 0.600 ms`** & **`p99 < 0.600 ms`** (`< 3.6%` of 60 Hz / `< 7.2%` of 120 Hz) | **0** (steady-state) | `3.05 MiB` core (`80.0×` < UE) / `8.60 MiB` all-in (`>= 20×` < UE) |
| **131,072-Agent Upward-Override GPU Crowd** (`131K` Morton buckets) | Sub-millisecond 4-pass execution; zero hard caps | **0** (steady-state) | `4.00 MiB` core / `11.60 MiB` all-in |
| **Bidirectional Corridor Lane Formation** (`512` agents, `10 m` corridor) | `overlapFrac < 0.08` (`>= 4×` lower than unsteered control), `laneSep > 120 cm`, `Helbing laneOrder > 0.35`, `fwdProg > 60 cm/s` | **0** | `~16 KiB` core |
| **Radial Explosion Panic Contagion Wave** (`2,048` plaza agents) | `inner > 0.60` → `peakMid > 0.30` → `peakOuter > 0.15`, `meanRadialFlee > +220 cm` | **0** | `~64 KiB` core |
| **Hero Promotion / Demotion Bridge** (`10,000` GPU ↔ `24` CPU ORCA) | Exact `24/24` promoted & demoted, `0` double-promotions, `maxPop < 0.25 cm` (`0.000 cm` handoff) | **0** (pre-reserved) | `48 B/record` |
| **Emergent Dialogue Matcher** (`20,000` queries over 126-rule bank) | **`p50 < 5.0 µs`** & **`p99 < 5.0 µs`** per query | **0** (verified via global `operator new` hook) | `64 B/rule` core (`32.0×` < UE) / `220.75 KiB` all-in (`512` rules) |
| **Campaign Adaptation Bandit** (`200` Stealth → `150` Rush switch) | `> 70%` convergence & `<= max_counter_dominance` (`85%`), stale tactic `< 15%`, mercy verified | **0** (both `selectTactic`, `recordOutcome`, `serializeToBuffer`) | `32 B/arm` (`32.0×` < UE) / `1,540 B` wire exact |

```mermaid
xychart-beta
    title "GPU Massive Crowd Logical VRAM Scaling vs UE 5.9 MassEntity (MiB, Lower is Better)"
    x-axis ["100K Orra Core", "100K Orra All-In", "131K Orra All-In", "250K Orra All-In", "100K UE 5.9 Mass"]
    y-axis "Memory Footprint (MiB)" 0 --> 260
    bar [3.05, 8.60, 11.60, 21.14, 244.14]
```

### 8.2 Determinism & Zero-Allocation Contracts

1. **Bitwise Determinism (`EmergentDialogueSystem` & `CampaignAdaptationDirector`):**
   - `EmergentDialogueSystem::compileRuleIndex()` enforces a total strict weak ordering `(conceptId, criteriaCount DESC, priority DESC, ruleId ASC)` and `queryBestRule()` breaks score ties deterministically without floating-point hash-order drift.
   - `CampaignAdaptationDirector` embeds its own endian-independent **`Xoshiro256**`** PRNG (zero reliance on `std::mt19937` or platform `std::gamma_distribution` libstdc++/libc++ implementation differences!). Saving via `serializeToBuffer()` and restoring into a fresh instance produces an identical 64-bit `stateDigest()` and **100% bit-exact selection trajectories across 50+ subsequent encounters**.
2. **GPU Spatial-Hash Concurrency Contract (`GpuMassiveCrowdSim`):**
   - Pass 1 `atomic_fetch_add_explicit(&cellCounts[h], 1, relaxed)` assigns per-bucket scatter ranks in GPU scheduling order. Consequently, two agents in the same hash bucket may swap intra-bucket slot indices between runs, though **exact per-bucket membership, `agentIdToSlot[id]` bijection, and physical corridor/panic convergence invariants hold deterministically**. If strict bit-identical replay of individual hero agents is required, promote them via `CrowdHeroBridge` to CPU `CrowdSteeringSystem`, which executes with bitwise `1T == 18T` determinism.
3. **Global `operator new` Zero-Alloc Verification:**
   - `FrontierAiNextGenTest.mm` overrides global `operator new` / `operator new[]` (aligned and unaligned) with an atomic allocation counter (`gTrackAllocs` / `gAllocCount`) and asserts **`0` heap allocations** across `20,000` `EmergentDialogueSystem::queryBestRule()` calls, `200` `CampaignAdaptationDirector::selectTactic()` + `recordOutcome()` cycles, and `serializeToBuffer()`.

### 8.3 Troubleshooting Runbook

| Symptom / Failure Mode | Root Cause | Diagnostic Check | Exact Fix |
|---|---|---|---|
| `queryBestRule()` always returns `matched == false` despite registered rules | Forgot to call `compileRuleIndex()` after `addRule()`, or `indexDirty_` became true after late rule insertion | Check `ruleCount() > 0` and verify `compileRuleIndex()` ran after the last `addRule()` | Call `dlg.compileRuleIndex()` once after all setup `addRule()` calls |
| `gpuCrowdLodAndPromote` reports `counters().promotionOverflowCount > 0` | More than `max_hero_promotions` agents entered `hero_radius_cm` in one tick | Inspect `counters().promotedCount` vs `cfg.maxHeroPromotions` | Raise `max_hero_promotions` (and `max_hero_demotions`) in JSON override, or tighten `hero_radius_cm` |
| `gpuCrowdApplyDemotions` increments `counters().demotionMissCount > 0` | Host forgot `std::swap(bufAgentIdsA, bufAgentIdsB)` after `stepGpu()`, breaking `agentIdToSlot` / `agentIdsA` bijection | Compare `agentIdsPtr()[agentIdToSlotPtr()[id]] == id` | Always swap `bufAgentIdsA` and `bufAgentIdsB` right after each GPU tick completes |
| Promoted heroes thrash rapidly between GPU and CPU near camera edge | `hero_hysteresis_cm` set to `0.0` | Inspect `cfg.heroHysteresisCm` | Keep `hero_hysteresis_cm >= 200.0` (`250.0` default) so exit radius strictly exceeds entry radius |
| High overlap in dense bidirectional corridors | `kCrowdFlagNoAvoidance` bit left set, `max_neighbors_per_agent` too low, or `cell_size_cm < neighbor_radius_cm` | Run `evaluateCorridorMetrics()` and inspect `flags & kCrowdFlagNoAvoidance` | Clear `kCrowdFlagNoAvoidance`, ensure `cell_size_cm >= 0.85 * neighbor_radius_cm`, raise `max_neighbors_per_agent` to `32–48` |
| `tryResumeInterrupted()` returns `false` right after alert ends | One participant still has `nowSec < busyUntilSec`, `nowSec - interruptedAtSec > resumeWindowSec`, or no rule matches `kWasInterrupted == true` | Check `conversationState(convId)` and verify alert duration `lineDurationSec` elapsed for all participants | Ensure all speakers finished alert lines, `resumeConceptId` has a rule matching current facts + `kWasInterrupted == true`, and `nowSec` is within `default_resume_window_sec` |
| `ConfigRegistry` fails at startup with `RangeViolation` | Non-power-of-two `hash_table_buckets`, inverted LOD radii (`lod_near < hero` or `lod_mid < lod_near`), `max_speed < desired_speed`, or `max_counter_dominance < 1/default_num_tactics` | Print `res.error().format()` | Satisfy all power-of-two and cross-field inequalities documented in Section 6 |
| `deserializeFromBuffer()` fails with `ChecksumMismatch` or `NonFiniteValue` | Truncated/corrupted save file or unframed trailing bytes | Inspect returned `CampaignSerializationError` | Always wrap binary payloads inside `AtomicSaveJournal` (`backupRingCount >= 1`, `requireHmacVerification = true`) for automatic fallback recovery |

### 8.4 Automated Verification Matrix (`OrraMetal/tests/FrontierAiNextGenTest.mm`)

| Suite | Verified Assertions |
|---|---|
| **Suite 0** | Strict default JSON load (`100K` agents, `65K` buckets, `512` rules, `4×6` bandit), upward partial overrides (`131,072` agents, `2,048` rules, `16×24` bandit), and **6 fail-loudly negative controls** (`schema_version=2`, typo key, non-Po2 buckets, inverted LOD radii, dominance `< 1/T`, `minWindow > dominanceWindow`). |
| **Suite 1** | Live 40-core M5 Max `100,000`-agent 4-pass GPU benchmark (`p50/p99 < 0.600 ms`), `MTLResource::allocatedSize` audit (`>= 40×` core, `>= 20×` all-in vs `2048 B/ag`), finite-state check over all `100K` agents, plus live `131,072`-agent upward-override GPU run. |
| **Suite 2** | `512`-agent bidirectional `10 m` corridor vs `kCrowdFlagNoAvoidance` negative control: `>= 4×` lower overlap (`< 0.08`), `> 120 cm` right-hand lane separation, `> 0.35` Helbing lane order parameter, `> 60 cm/s` forward progress. |
| **Suite 3** | `2,048`-agent plaza localized `700 cm` explosion (8 ticks only): inner spike `> 0.60`, calm outer start `< 0.05`, radial contagion propagation into mid (`> 0.30`) and outer (`> 0.15`) rings, mean outward flee `> +220 cm`. |
| **Suite 4** | `10,000`-agent LOD classification (`24` Hero / `200` Near / `800` Mid / `8,976` Far), exact `24/24` `CrowdHeroBridge` promotion (`0.000 cm` pop), Tick 2 zero double-promotion, 15-frame CPU ORCA step, camera move past hysteresis, exact `24/24` GPU Pass 0b demotion (`< 0.25 cm` max pop). |
| **Suite 5** | Specificity-scored 3-turn weather+faction+trust conversation, per-speaker cooldown fallback & recovery, `CombatAlert` (`prio 220`) preemption of `AmbientGossip` (`prio 20`) + low-priority rejection + `ResumeAfterAlert` recovery, and `20,000`-query benchmark (`< 5.0 µs`, `0` heap allocs). |
| **Suite 6** | `200`-encounter Stealth convergence (`FireFlush > 70%`, strictly `<= 85%` cap, clamps & exploration engaged), 3-loss anti-frustration mercy relief, `150`-encounter Rush pivot (`ShieldWall > 70%`, stale `FireFlush < 15%`), 1-bit tamper `ChecksumMismatch` control, `AtomicSaveJournal` HMAC-SHA256 commit/recovery, and 50-encounter bit-exact post-restore parity. |

---

## 9. Complete Symbol-by-Symbol API Reference Catalog

### 9.1 `GpuMassiveCrowdSim.h` & `GpuMassiveCrowdSim.hpp` (`namespace engine::ai::frontier`)

#### Enums, Constants & Shared Packing Helpers (`crowd_detail::*`)

| Symbol | Type / Signature | Exact Values & Contract |
|---|---|---|
| `CrowdAgentState` | `enum : uint8_t` | `CrowdStateIdle=0`, `CrowdStateWalk=1`, `CrowdStateRun=2`, `CrowdStateFlee=3`, `CrowdStatePromotedHero=4`, `CrowdStateDisabled=5` |
| `CrowdLodTier` | `enum : uint32_t` | `CrowdLodHero=0`, `CrowdLodNear=1`, `CrowdLodMid=2`, `CrowdLodFar=3` |
| Flag constants | `uint16_t` | `kCrowdFlagActive=1<<0`, `kCrowdFlagUseFlowField=1<<1`, `kCrowdFlagBlendGoalWithFlow=1<<2`, `kCrowdFlagPromotedHero=1<<3`, `kCrowdFlagNoAvoidance=1<<4`, `kCrowdFlagLodShift=8`, `kCrowdFlagLodMask=0x0300` |
| Pipeline constants | `uint32_t` | `kCrowdScanBlockElements=512`, `kInvalidCrowdSlot=0xFFFFFFFF`, `kCrowdCounterCount=12` |
| `crowd_detail::wrapAnglePi(float a)` | `inline float` | Wraps radians into `[-pi, +pi]` |
| `crowd_detail::packHeadingSnorm(float rad)` | `inline int16_t` | Quantizes `[-pi, +pi]` to `[-32767, +32767]` (`~0.0055°/step`) via `rint`/`nearbyint` |
| `crowd_detail::unpackHeadingSnorm(int16_t s)` | `inline float` | Reconstructs yaw radians `(s / 32767.0f) * pi` |
| `crowd_detail::packPanicUnorm(float p01)` | `inline uint16_t` | Clamps `[0, 1]` and quantizes to `[0, 65535]` |
| `crowd_detail::unpackPanicUnorm(uint16_t u)` | `inline float` | Reconstructs `u / 65535.0f` |
| `crowd_detail::unpackAgentLod(uint16_t flags)` | `inline uint32_t` | Extracts 2-bit `CrowdLodTier` from bits `[9:8]` |
| `crowd_detail::setAgentLod(uint16_t flags, uint32_t lodTier)` | `inline uint16_t` | Writes `(lodTier & 3u) << 8` while preserving low/high flag bits |
| `crowd_detail::worldPosToCell2D(CrowdFloat2 posXZ, float invCellSizeCm)` | `inline CrowdInt2` | Exact floor cell coordinates `{floor(x * inv), floor(z * inv)}` |
| `crowd_detail::mortonPart1By1(uint32_t v)` | `inline uint32_t` | Dilates 16-bit integer `v & 0xFFFF` into even bit positions |
| `crowd_detail::mortonSpatialHash2D(int32_t cx, int32_t cz, uint32_t hashMask, uint32_t hashBits)` | `inline uint32_t` | 2D Z-order Morton curve with `+0x8000` origin bias and prime high-bit folding |

#### Host Builders, VRAM Accounting, Bridge & Corridor Analytics (`GpuMassiveCrowdSim.hpp`)

| Function / Method | Signature | Behavior & Guarantees |
|---|---|---|
| `crowdPrefixScanBlockCount` | `uint32_t(uint32_t elemCount) noexcept` | Computes `ceil(elemCount / 512)` threadgroups for `gpuCrowdPrefixSum512` |
| `computeGpuCrowdMemoryFootprint` | `GpuCrowdMemoryFootprint(const GpuMassiveCrowdSimConfig&, uint32_t agentCapOverride = 0) noexcept` | Returns exact byte breakdown across all 17 GPU buffers and UE 5.9 reduction ratios |
| `crowdFloatToHalfBits` | `uint16_t(float x) noexcept` | Native ARM64 `__fp16` bitcast (with IEEE-754 fallback on non-FP16 hosts) |
| `packFlowHalf2` | `uint32_t(float dirX, float dirZ) noexcept` | Packs `{dirX, dirZ}` into `uint32_t` binary-compatible with Metal `half2` |
| `makeCrowdAgent` | `FrontierCrowdAgent(posXZ, velXZ, goalXZ, faction=0, panic01=0, flags=kCrowdFlagActive) noexcept` | Builds 32 B agent with auto-computed heading yaw & initial `CrowdAgentState` |
| `makeThreatImpulse` | `CrowdThreatImpulse(posXZ, radiusCm, intensity=1, falloffPower=1.25, fleeWeight=1) noexcept` | Builds 32 B radial explosion / hazard impulse |
| `makeGpuCrowdSimParams` | `GpuCrowdSimParams(cfg, activeCount, dtSec, camXZ, threatCount, demoteCount, bounds, flowOriginXZ, maxAgentsOverride) noexcept` | Populates 224 B Metal constant buffer; derives power-of-two `hashTableMask` & `hashTableBits` |
| `CrowdHeroBridge::reset` | `void(const GpuMassiveCrowdSimConfig& cfg)` | Re-initializes capacity reservations (`maxHeroPromotions` / `maxHeroDemotions`) |
| `CrowdHeroBridge::toCpuCrowdAgentDesc` | `static CrowdAgentDesc(const FrontierHeroPromotionRecord&, const GpuMassiveCrowdSimConfig&, float massKg = 75.0f) noexcept` | Exact `cm/XZ -> m/XY` conversion with panic-boosted speed scaling |
| `CrowdHeroBridge::ingestPromotions` | `uint32_t(std::span<const FrontierHeroPromotionRecord>, CrowdSteeringSystem&, float heroMassKg = 75.0f)` | Deduplicates by `agentId`, registers into CPU ORCA, returns count added |
| `CrowdHeroBridge::collectDemotions` | `uint32_t(CrowdFloat2 cameraPosXZ, CrowdSteeringSystem& cpuCrowd)` | Demotes CPU heroes beyond `heroRadiusCm + heroHysteresisCm`, deactivates CPU slots, packs `pendingDemotions()` |
| `CrowdHeroBridge::queueExplicitDemotion` | `bool(uint32_t agentId, const FrontierCrowdAgent& liveState)` | Manually queues a hero return to GPU and removes from `activeHeroes()` |
| `evaluateCorridorMetrics` | `CrowdCorridorMetrics(std::span<const FrontierCrowdAgent>, float agentRadiusCm, float bandHalfWidthCm = 90.0f) noexcept` | Exact overlap pair count, `laneSeparationCm`, `meanForwardProgressCmS`, and Helbing `meanLaneOrderParam` |

### 9.2 `EmergentDialogueAndCampaignAdaptation.hpp` (`namespace engine::ai::frontier`)

#### Emergent Dialogue Primitives & System API

| Symbol / Method | Signature / Contract | Zero-Alloc Hot Path? |
|---|---|---|
| `hashAiTag32` / `hashFactKey` / `hashConcept` | `constexpr uint32_t(std::string_view) noexcept` (FNV-1a 32-bit, remaps `0u -> 1u`) | Compile-time / `constexpr` |
| `FactValue::fromFloat` / `fromInt` / `fromEnum` / `fromBool` | `static constexpr FactValue(...) noexcept` | Yes |
| `FactValue::asNumeric()` / `asBits()` | `double() const noexcept` / `uint32_t() const noexcept` | Yes |
| `FactCriterion::eq` / `neq` / `range` / `ge` / `le` / `exists` | `static constexpr FactCriterion(...) noexcept` | Yes |
| `FactCriterion::evaluate(const FactValue& actual)` | `bool(...) const noexcept` (all 10 `FactPredicateOp` modes) | Yes |
| `FixedFactTable::init` / `clear` / `set` / `find` / `size` / `capacity` / `memoryBytes` | Fixed open-addressed hash table (`cap = bit_ceil(max(8, 2 * maxFacts))`) | `set` / `find` / `clear`: **0 allocs** |
| `EmergentDialogueSystem::init(cfg)` | Pre-allocates all pools (`rules_`, `criteriaPool_`, `conceptBuckets_`, `speakerCooldowns_`, `worldFacts_`, `speakers_`, `speakerFactPool_`, `conversations_`, `conversationParticipants_`) | Setup only |
| `EmergentDialogueSystem::addRule(desc)` | Appends `CompiledRule` + contiguous `FactCriterion` slice; sets `indexDirty_ = true` | Setup only |
| `EmergentDialogueSystem::compileRuleIndex()` | Sorts `conceptSortedRuleIndices_` and populates `conceptBuckets_`; clears `indexDirty_` | Setup only |
| `EmergentDialogueSystem::setWorldFact(key, val)` | O(1) update into `worldFacts_` | **0 allocs** |
| `EmergentDialogueSystem::registerSpeaker(speakerId, roleMask)` | Reserves `SpeakerRecord` slot and assigns `roleMask` | **0 allocs** |
| `EmergentDialogueSystem::setSpeakerFact(speakerId, key, val)` | Updates or appends into pre-allocated speaker slice (`defaultMaxFactsPerSpeaker`) | **0 allocs** |
| `EmergentDialogueSystem::queryBestRule(conceptId, speakerId, nowSec, localFacts, extraFact)` | O(1) bucket dispatch + specificity/novelty scoring + cooldown/role/once filtering | **0 allocs (`< 5 µs`)** |
| `EmergentDialogueSystem::startConversation(participants, initConcept, nowSec, maxTurns, localFacts, outEv)` | Acquires free conversation slot, queries turn 0 (`kTurnIndex=0`), commits speaker/global cooldowns | **0 allocs** |
| `EmergentDialogueSystem::submitUtteranceWithPreemption(speakerId, conceptId, nowSec, localFacts, outEvents)` | Checks busy lock + conversation priority margin; saves resume checkpoint on preemption; emits `LineInterrupted` + `LineStarted` | **0 allocs** |
| `EmergentDialogueSystem::tryResumeInterrupted(convId, nowSec, localFacts, outEv)` | Validates `resumeWindowSec` & all participants free; queries `interruptedResumeConcept` with `kWasInterrupted=true` | **0 allocs** |
| `EmergentDialogueSystem::stepConversations(nowSec, localFacts, outEvents)` | Advances `Speaking -> WaitingForTurn -> Speaking -> Completed` transitions and emits `DialogueEvent` stream | **0 allocs** |
| `EmergentDialogueSystem::conversationState(convId)` / `memoryFootprint()` | Inspects live `ConversationState` and exact byte footprint vs UE 5.9 | **0 allocs** |

#### Campaign Adaptation Bandit API

| Symbol / Method | Signature / Contract | Zero-Alloc Hot Path? |
|---|---|---|
| `tacticalDoctrineName(uint32_t id)` / `encounterContextName(uint32_t id)` | `constexpr std::string_view` human-readable labels with `"CustomDoctrine"` / `"CustomContext"` fallbacks | Compile-time / `constexpr` |
| `CampaignAdaptationDirector::init(cfg, seedVal)` | Initializes `C × T` arms to neutral prior, allocates circular `windowHistory_` and O(1) `windowCounts_`, seeds `Xoshiro256**` | Setup only |
| `CampaignAdaptationDirector::selectTactic(contextId)` | Draws hybrid Beta+Gaussian Thompson samples, enforces dominance cap + mercy relief + epsilon floor, records circular history | **0 allocs** |
| `CampaignAdaptationDirector::selectTacticWeighted(std::span<const float> contextWeights)` | Convex-blends posteriors across active contexts, enforces dominance cap against `dominantCtx` | **0 allocs** |
| `CampaignAdaptationDirector::recordOutcome(ctx, tacticId, eff01, playerDefeated)` | Decays all arms in `ctx` by `recencyDecayGamma`, updates chosen arm Beta+Normal+EMA posteriors, updates `playerLossStreak_` | **0 allocs** |
| `CampaignAdaptationDirector::serializedByteSize()` | Exact wire byte length `64 + 16C + 4CW + 32CT + 4` | **0 allocs** |
| `CampaignAdaptationDirector::serializeToBuffer(std::span<uint8_t> dst)` | Writes `"OCBD"` v1 payload + `fastCrc32` footer into caller buffer | **0 allocs** |
| `CampaignAdaptationDirector::serializeBinary()` | Convenience allocating wrapper returning `std::vector<uint8_t>` | Allocates return vector |
| `CampaignAdaptationDirector::deserializeFromBuffer(std::span<const uint8_t> src)` | Full pre-commit validation (magic, version, length, CRC32, dimensions, finite & positive posterior params) + atomic swap | Reallocates on dimension change |
| `CampaignAdaptationDirector::stateDigest()` | Deterministic 64-bit FNV-1a hash over dimensions, encounters, loss streak, RNG state, window meta/history, and all arm posteriors (normalizing `-0.0f -> +0.0f`) | **0 allocs** |
| `CampaignAdaptationDirector::arm(ctx, tactic)` / `windowSelectionShare(ctx, tactic)` / `memoryFootprintBytes()` | Read-only posterior inspection, O(1) sliding dominance readout, and RAM audit | **0 allocs** |

---

## 10. Deep Algorithmic Internals: Multi-Level SIMD Scan, Dialogue Storage & Marsaglia-Tsang Sampling

### 10.1 Multi-Level Hardware SIMD-Group Exclusive Prefix Sum (`gpuCrowdPrefixSum512`)

`GpuMassiveCrowdSim.metal` (lines 130–191) avoids slow multi-barrier Blelloch shared-memory trees by exploiting Apple Silicon's native 32-lane hardware `simd_prefix_exclusive_sum()` and `simd_sum()` instructions:

1. **Thread Mapping (`2` elements per thread, `256` threads = `8` SIMD-groups = `512` elements per TG):**
   - Thread `tid` loads `v0 = inCounts[base + 2*tid]` and `v1 = inCounts[base + 2*tid + 1]`, forming `pairSum = v0 + v1`.
   - Each 32-lane SIMD-group computes `sgExcl = simd_prefix_exclusive_sum(pairSum)` and `sgSum = simd_sum(pairSum)` in **register-only hardware SIMD instructions** (zero threadgroup memory traffic!).
   - Lane `0` of each of the `8` SIMD-groups writes `sgTotals[sg] = sgSum` (`32 × 4 B = 128 B` threadgroup scratch), followed by a single `threadgroup_barrier(mem_flags::mem_threadgroup)`.
2. **Warp-0 Cross-SIMD Scan:**
   - Only `sg == 0` scans all `numSg` (`8`) SIMD-group totals using a second hardware `simd_prefix_exclusive_sum(x)` + `simd_sum(x)`, storing `sgOffsets[lane] = ex` and emitting `blockSums[tgid] = total` from `lane == 0`.
   - A second barrier makes `sgOffsets[]` visible to all `256` threads, which write `outOffsets[idx0] = sgOffsets[sg] + sgExcl` and `outOffsets[idx1] = elemBase + v0`.
3. **Arbitrary Capacity Scaling (1, 2, or 3 Scan Levels):**
   - `hashTableBuckets <= 512`: `blocksL1 = 1` (1 dispatch, no add-back needed).
   - `512 < hashTableBuckets <= 262,144` (covers default `65,536` → `128` blocks, and `131,072` → `256` blocks): `L0` (`128` or `256` TGs) → `L1` (`1` TG scanning `bufBlockSumsL1` in-place!) → `gpuCrowdPrefixSumAddBlocks` (`L0` add-back).
   - `262,144 < hashTableBuckets <= 134,217,728` (`512³`): automatically engages `L2` (`1` TG scanning `bufBlockSumsL2`) → `L1` add-back → `L0` add-back. Zero hard-coded bucket ceiling!

### 10.2 Complete Internal Memory Layouts of `EmergentDialogueSystem`

```text
FixedFactTable::Slot (16 B)             ConceptBucket (16 B)                CooldownSlot (16 B)
+------+------+--------------------+    +------+------+----------------+    +------+------+-----------------------+
| 0x00 |  4 B | FactKey key        |    | 0x00 |  4 B | ConceptId id   |    | 0x00 |  8 B | uint64_t (spId<<32|r) |
| 0x04 |  8 B | FactValue value    |    | 0x04 |  4 B | uint32_t start |    | 0x08 |  4 B | float expiresAtSec    |
| 0x0C |  1 B | uint8_t occupied   |    | 0x08 |  4 B | uint32_t count |    | 0x0C |  1 B | uint8_t occupied      |
| 0x0D |  3 B | pad[3]             |    | 0x0C |  1 B | uint8_t occ    |    | 0x0D |  3 B | pad[3]                |
+------+------+--------------------+    | 0x0D |  3 B | pad[3]         |    +------+------+-----------------------+
                                        +------+------+----------------+

SpeakerRecord (20 B)
+------+------+--------------------------------------------------------------------+
| 0x00 |  4 B | uint32_t speakerId                                                 |
| 0x04 |  1 B | uint8_t  occupied                                                  |
| 0x05 |  1 B | uint8_t  roleMask                                                  |
| 0x06 |  1 B | uint8_t  currentPriority                                           |
| 0x07 |  1 B | uint8_t  factCount (<= defaultMaxFactsPerSpeaker)                  |
| 0x08 |  4 B | uint32_t activeConvSlot (kInvalidDialogueIndex if idle)            |
| 0x0C |  4 B | float    busyUntilSec                                              |
| 0x10 |  4 B | uint32_t factBaseOffset (= slot * defaultMaxFactsPerSpeaker)       |
+------+------+--------------------------------------------------------------------+

ActiveConversation (88 B)
+------+------+--------------------------------------------------------------------+
| 0x00 | 16 B | conversationId, participantOffset, participantCount, curSpeakerId  |
| 0x10 | 16 B | currentRuleIndex, currentRuleId, currentLineId, currentConceptId   |
| 0x20 |  8 B | curPriority(1), state(1), turnIndex(2), maxTurns(2), pad(2)        |
| 0x28 | 16 B | lineEndSec, nextTurnDueSec, pendingFollowupConcept, pendingSpkId   |
| 0x38 | 16 B | interruptedResumeConcept, intRuleIdx, intRuleId, intLineId         |
| 0x48 |  8 B | intSpeakerId(4), intTurnIndex(2), intPriority(1), hasCheckpoint(1) |
| 0x50 |  8 B | interruptedAtSec(4), resumeWindowSec(4)                            |
+------+------+--------------------------------------------------------------------+
```

#### Exact `EmergentDialogueSystem` Entity-Relationship Topology (`erDiagram`)

```mermaid
erDiagram
    CONCEPT_BUCKET ||--o{ COMPILED_RULE : "contiguous slice in conceptSortedRuleIndices"
    COMPILED_RULE ||--o{ FACT_CRITERION : "criteriaOffset..criteriaCount in criteriaPool"
    SPEAKER_RECORD ||--o{ FACT_ENTRY : "factBaseOffset..factCount in speakerFactPool"
    SPEAKER_RECORD ||--o{ COOLDOWN_SLOT : "key = (speakerId << 32) | ruleIdx"
    ACTIVE_CONVERSATION ||--o{ SPEAKER_RECORD : "participantOffset..participantCount"
    ACTIVE_CONVERSATION }o--|| COMPILED_RULE : "currentRuleIndex & interruptedRuleIndex"
    WORLD_FACT_TABLE ||--o{ FACT_ENTRY : "open-addressed FixedFactTable"
```

#### Exact Pre-Allocated Pool Breakdown (`EmergentDialogueSystem::memoryFootprint`)

| Pool Category | Default (`512` rules, `256` speakers, `32` convs) | Gossip Village (`2048` rules, `512` speakers, `64` convs) |
|---|---:|---:|
| `rules_` (`64 B`) + `criteriaPool_` (`24 B`) + `conceptSortedRuleIndices_` (`4 B`) + `conceptBuckets_` (`16 B`) | `32,768 + 49,152 + 2,048 + 4,096` = **88,064 B (`86.0 KiB`)** | `131,072 + 196,608 + 8,192 + 4,096` = **339,968 B (`332.0 KiB`)** |
| `worldFacts_` (`16 B/slot`) + `speakers_` (`20 B`) + `speakerHashSlots_` (`4 B`) + `speakerFactPool_` (`12 B`) | `8,192 + 5,120 + 2,048 + 49,152` = **64,512 B (`63.0 KiB`)** | `32,768 + 10,240 + 4,096 + 196,608` = **243,712 B (`238.0 KiB`)** |
| `ruleGlobalExpiresSec_` (`4 B`) + `ruleSpokenCount_` (`4 B`) + `speakerCooldowns_` (`16 B`) + `conversations_` (`88 B`) + `participants_` (`4 B`) | `2,048 + 2,048 + 65,536 + 2,816 + 1,024` = **73,472 B (`71.75 KiB`)** | `8,192 + 8,192 + 65,536 + 5,632 + 2,048` = **89,600 B (`87.5 KiB`)** |
| **Total Pre-Allocated RAM (`0` Hot Allocs)** | **226,048 B (`220.75 KiB`)** (`441.5 B/rule` all-in) | **673,280 B (`657.5 KiB`)** (`328.8 B/rule` all-in) |
| **UE 5.9 Reference (`2,048 B/rule`)** | `1,048,576 B` (`1,024 KiB`) — **4.64× larger** | `4,194,304 B` (`4,096 KiB`) — **6.23× larger** |

### 10.3 Deterministic `Xoshiro256**` & Exact Marsaglia-Tsang (2000) Beta Sampler

`CampaignAdaptationDirector::Xoshiro256` (lines 1605–1676) eliminates all platform STL PRNG divergence across macOS/iOS/ARM64/x86_64:
- **Seeding:** Feeds `seedVal` (falling back to `0x5EED123456789ABCu` if `0`) through four iterations of `SplitMix64` to initialize `s[0..3]` with high-entropy non-zero state.
- **Strictly Open Uniform `(0, 1)`:** `nextOpen01()` takes the top 53 bits (`nextU64() >> 11`) and evaluates `(u + 0.5) / 2^53`, mathematically guaranteeing neither `0.0` nor `1.0` ever reaches `std::log(u1)` in Box-Muller `nextNormal()`.
- **Marsaglia & Tsang (2000) `nextGamma(shape)`:**
  - For `shape < 1.0`, applies the exact boost identity $\text{Gamma}(\alpha) = \text{Gamma}(\alpha + 1) \cdot U^{1/\alpha}$.
  - For `shape >= 1.0`, sets $d = \alpha - \tfrac{1}{3}$, $c = 1/\sqrt{9d}$, draws $x \sim \mathcal{N}(0, 1)$, computes $v = (1 + cx)^3$, applies the fast squeeze test $u < 1 - 0.0331 x^4$, then exact log-acceptance $\ln u < \tfrac{1}{2} x^2 + d(1 - v + \ln v)$, bounded to `64` iterations (mean iterations $\approx 1.04$, worst-case fallback `d` guarantees bounded real-time latency!).
- **Beta Draw:** Draws independent $G_x \sim \text{Gamma}(\max(\alpha, 0.05))$ and $G_y \sim \text{Gamma}(\max(\beta, 0.05))$ and returns $\operatorname{clamp}(G_x / (G_x + G_y),\, 0,\, 1)$.

---

## 11. Production Single-Encoder Metal Harness & Ready-to-Paste JSON Override Recipes

### 11.1 Production Single-Encoder Metal Dispatch Skeleton (Objective-C++ / Metal 3.1)

This production harness mirrors the verified 17-buffer, 8-kernel single-encoder architecture in `OrraMetal/tests/FrontierAiNextGenTest.mm` (lines 256–531):

```objc
#import <Metal/Metal.h>
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include <algorithm>
#include <bit>
#include <span>

struct ProductionGpuCrowdPipeline {
    id<MTLDevice> gpu = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLComputePipelineState> psoClear = nil, psoDemote = nil, psoHashCount = nil;
    id<MTLComputePipelineState> psoScan512 = nil, psoScanAdd = nil, psoScatter = nil;
    id<MTLComputePipelineState> psoStep = nil, psoLodPromote = nil;

    id<MTLBuffer> bufAgentsA = nil, bufAgentsB = nil;
    id<MTLBuffer> bufAgentIdsA = nil, bufAgentIdsB = nil, bufAgentIdToSlot = nil;
    id<MTLBuffer> bufAgentCell = nil, bufAgentRank = nil;
    id<MTLBuffer> bufCellCounts = nil, bufCellOffsets = nil;
    id<MTLBuffer> bufBlockSumsL1 = nil, bufBlockSumsL2 = nil, bufDummySum = nil;
    id<MTLBuffer> bufFlowField = nil, bufThreats = nil;
    id<MTLBuffer> bufHeroPromotions = nil, bufHeroDemotions = nil, bufCounters = nil;

    engine::ai::frontier::GpuMassiveCrowdSimConfig cfg{};
    uint32_t maxAgents = 0u, buckets = 0u, blocksL1 = 1u, blocksL2 = 1u;

    void encodeFrame( id<MTLCommandBuffer> cmd,
                      const engine::ai::frontier::GpuCrowdSimParams& params ) {
        using namespace engine::ai::frontier;
        const uint32_t tg = std::min<uint32_t>( cfg.threadgroupSize, 256u );
        id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

        auto dispatch1D = [&]( id<MTLComputePipelineState> pso, uint32_t n, uint32_t gSz ) {
            if ( n == 0u ) return;
            [enc setComputePipelineState:pso];
            [enc dispatchThreadgroups:MTLSizeMake( ( n + gSz - 1u ) / gSz, 1, 1 )
                threadsPerThreadgroup:MTLSizeMake( gSz, 1, 1 )];
        };

        // Pass 0: Clear spatial histogram & 12 atomic counters
        [enc setBuffer:bufCellCounts offset:0 atIndex:0];
        [enc setBuffer:bufCounters offset:0 atIndex:1];
        [enc setBytes:&params length:sizeof( params ) atIndex:2];
        dispatch1D( psoClear, std::max<uint32_t>( buckets, uint32_t( kCrowdCounterCount ) ), tg );

        // Pass 0b: O(1) CPU -> GPU Hero Demotions
        if ( params.demoteCount > 0u ) {
            [enc setBuffer:bufHeroDemotions offset:0 atIndex:0];
            [enc setBuffer:bufAgentsA offset:0 atIndex:1];
            [enc setBuffer:bufAgentIdsA offset:0 atIndex:2];
            [enc setBuffer:bufAgentIdToSlot offset:0 atIndex:3];
            [enc setBuffer:bufCounters offset:0 atIndex:4];
            [enc setBytes:&params length:sizeof( params ) atIndex:5];
            dispatch1D( psoDemote, params.demoteCount, std::min( tg, 64u ) );
        }

        // Pass 1: 2D Morton Spatial Hash & Atomic Cell Histogram
        [enc setBuffer:bufAgentsA offset:0 atIndex:0];
        [enc setBuffer:bufCellCounts offset:0 atIndex:1];
        [enc setBuffer:bufAgentCell offset:0 atIndex:2];
        [enc setBuffer:bufAgentRank offset:0 atIndex:3];
        [enc setBytes:&params length:sizeof( params ) atIndex:4];
        dispatch1D( psoHashCount, params.agentCount, tg );

        // Pass 2a/2b: Multi-Level Hardware SIMD Exclusive Prefix Sum (512 elems/TG)
        GpuCrowdSimParams pL0 = params;
        pL0.scanElementCount = buckets;
        [enc setComputePipelineState:psoScan512];
        [enc setBuffer:bufCellCounts offset:0 atIndex:0];
        [enc setBuffer:bufCellOffsets offset:0 atIndex:1];
        [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:2];
        [enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:3];
        [enc dispatchThreadgroups:MTLSizeMake( blocksL1, 1, 1 )
            threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

        if ( blocksL1 > 1u ) {
            GpuCrowdSimParams pL1 = params;
            pL1.scanElementCount = blocksL1;
            [enc setComputePipelineState:psoScan512];
            [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
            [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
            [enc setBuffer:( blocksL2 > 1u ? bufBlockSumsL2 : bufDummySum ) offset:0 atIndex:2];
            [enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:3];
            [enc dispatchThreadgroups:MTLSizeMake( blocksL2, 1, 1 )
                threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

            if ( blocksL2 > 1u ) {
                GpuCrowdSimParams pL2 = params;
                pL2.scanElementCount = blocksL2;
                [enc setComputePipelineState:psoScan512];
                [enc setBuffer:bufBlockSumsL2 offset:0 atIndex:0];
                [enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
                [enc setBuffer:bufDummySum offset:0 atIndex:2];
                [enc setBytes:&pL2 length:sizeof( pL2 ) atIndex:3];
                [enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 )
                    threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

                [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:0];
                [enc setBuffer:bufBlockSumsL2 offset:0 atIndex:1];
                [enc setBytes:&pL1 length:sizeof( pL1 ) atIndex:2];
                dispatch1D( psoScanAdd, ( blocksL1 + 1u ) / 2u, tg );
            }
            [enc setBuffer:bufCellOffsets offset:0 atIndex:0];
            [enc setBuffer:bufBlockSumsL1 offset:0 atIndex:1];
            [enc setBytes:&pL0 length:sizeof( pL0 ) atIndex:2];
            dispatch1D( psoScanAdd, ( buckets + 1u ) / 2u, tg );
        }

        // Pass 2c: Zero-Atomic Morton Scatter + O(1) ID->Slot Table Update (A -> B)
        [enc setBuffer:bufAgentsA offset:0 atIndex:0];
        [enc setBuffer:bufAgentIdsA offset:0 atIndex:1];
        [enc setBuffer:bufAgentCell offset:0 atIndex:2];
        [enc setBuffer:bufAgentRank offset:0 atIndex:3];
        [enc setBuffer:bufCellOffsets offset:0 atIndex:4];
        [enc setBuffer:bufAgentsB offset:0 atIndex:5];
        [enc setBuffer:bufAgentIdsB offset:0 atIndex:6];
        [enc setBuffer:bufAgentIdToSlot offset:0 atIndex:7];
        [enc setBytes:&params length:sizeof( params ) atIndex:8];
        dispatch1D( psoScatter, params.agentCount, tg );

        // Pass 3: Coalesced 3x3 Social/VO/Lane/Flow/Panic Integration (B -> A)
        [enc setBuffer:bufAgentsB offset:0 atIndex:0];
        [enc setBuffer:bufCellCounts offset:0 atIndex:1];
        [enc setBuffer:bufCellOffsets offset:0 atIndex:2];
        [enc setBuffer:bufFlowField offset:0 atIndex:3];
        [enc setBuffer:bufThreats offset:0 atIndex:4];
        [enc setBuffer:bufAgentsA offset:0 atIndex:5];
        [enc setBuffer:bufCounters offset:0 atIndex:6];
        [enc setBytes:&params length:sizeof( params ) atIndex:7];
        dispatch1D( psoStep, params.agentCount, tg );

        // Pass 4: Camera-Proximity LOD & Atomic Hero Promotion Bridge
        [enc setBuffer:bufAgentsA offset:0 atIndex:0];
        [enc setBuffer:bufAgentIdsB offset:0 atIndex:1];
        [enc setBuffer:bufHeroPromotions offset:0 atIndex:2];
        [enc setBuffer:bufCounters offset:0 atIndex:3];
        [enc setBytes:&params length:sizeof( params ) atIndex:4];
        dispatch1D( psoLodPromote, params.agentCount, tg );

        [enc endEncoding];
        // Caller commits cmd, awaits completion, then executes: std::swap(bufAgentIdsA, bufAgentIdsB);
    }
};
```

### 11.2 Ready-to-Paste Upward-Override JSON Recipes

#### Recipe A — 150,000-Agent Siege Battlefield (`AI/Frontier/GpuMassiveCrowdSim`)

```json
{
  "schema_version": 1,
  "default_max_agents": 150000,
  "hash_table_buckets": 131072,
  "max_neighbors_per_agent": 32,
  "max_hero_promotions": 384,
  "max_hero_demotions": 384,
  "max_threat_impulses": 128,
  "panic_contagion_radius_cm": 650.0,
  "panic_contagion_rate": 5.5,
  "hero_radius_cm": 2200.0,
  "lod_near_radius_cm": 5500.0,
  "lod_mid_radius_cm": 15000.0
}
```

#### Recipe B — Large Multi-Biome Campaign (`16` Contexts × `24` Doctrines) & `2,048`-Rule City (`AI/Frontier/EmergentDialogueAndCampaignAdaptation`)

```json
{
  "schema_version": 1,
  "dialogue": {
    "default_max_rules": 2048,
    "default_max_criteria": 8192,
    "default_max_world_facts": 1024,
    "default_max_speakers": 512,
    "default_max_facts_per_speaker": 32,
    "default_max_active_conversations": 128,
    "default_speaker_cooldown_sec": 5.0,
    "default_global_cooldown_sec": 1.5,
    "novelty_bonus_weight": 2.5
  },
  "campaign_director": {
    "default_num_contexts": 16,
    "default_num_tactics": 24,
    "dominance_window_encounters": 48,
    "min_window_for_dominance_clamp": 8,
    "recency_decay_gamma": 0.94,
    "thompson_beta_weight": 0.70,
    "min_exploration_epsilon": 0.10,
    "max_counter_dominance": 0.80,
    "anti_frustration_loss_streak": 3,
    "anti_frustration_mercy_explore_prob": 0.65
  }
}
```
