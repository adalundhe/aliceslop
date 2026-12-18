# OrraMetal Input Action System, Priority Context Stack & Procedural Haptics Reference Manual

> **Scope:** Authoritative studio reference for `Engine/Input/InputActionSystem.hpp` (`RawInputSnapshot`, `InputSource`, `ConsumedInputMask`, `InputContext`, `InputBindingProfile`, `InputActionSystem`, `processStick2D()`, `processTrigger1D()`, `HapticImpulseDesc`, `HapticOutput`, `HapticsSynthesizer`, `hapticsFromCombatImpact()`, `hapticsFromDestruction()`, `InputActionSystemConfig`), its mirrored JSON configuration `Engine/Config/Input/input_action_system_config.json`, and deterministic replay integration with `Engine/Persistence/SaveReplaySystem.hpp` (`QuantizedInputFrame`, `TimeScrubRing`) and `Engine/Core/EventBus.hpp` (`CombatImpactEvent`).
>
> **Build & Include Contract:** Pure header-only C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) with `-IOrraMetal`. Zero Objective-C / AppKit / GameController dependencies inside the header—OS event layers (macOS `NSEvent`, `GCController`, replay streams, or test harnesses) simply fill the 88-byte POD `RawInputSnapshot` each tick. **Zero heap allocations at construction AND steady state** (`sizeof(InputActionSystem) == 40,664 B`, `sizeof(HapticsSynthesizer) == 856 B`, fixed `std::array` storage throughout).
>
> **Hardware & Memory Baseline:** Verified on Apple M5 Max (`tests/RuntimeTier1Test.cpp` 1,000-tick `ScopedNoAlloc` gate; `tests/EngineMemoryAuditTest.mm` Audit 18). Entire `InputActionSystem` + `HapticsSynthesizer` footprint is **40.55 KiB** (`0 B` heap)—over **100× smaller** than Unreal Engine 5.9 Enhanced Input (`UEnhancedInputLocalPlayerSubsystem` + `UInputMappingContext` + `UInputAction` + `UForceFeedbackComponent`).

---

## Table of Contents

1. [Architecture Overview & Ownership Matrix](#1-architecture-overview--ownership-matrix)
2. [Design Philosophy & Input Pattern Decision Tree](#2-design-philosophy--input-pattern-decision-tree)
3. [Priority Context Stack, Consumption Policies & Runtime Rebinding](#3-priority-context-stack-consumption-policies--runtime-rebinding)
4. [Trigger State Machine, Chord Suppression & Combat Action Buffering](#4-trigger-state-machine-chord-suppression--combat-action-buffering)
5. [Analog Deadzones, Response Curves & Dual-Input Axis Merging](#5-analog-deadzones-response-curves--dual-input-axis-merging)
6. [Procedural Dual-Motor & Adaptive Trigger Haptics Synthesizer](#6-procedural-dual-motor--adaptive-trigger-haptics-synthesizer)
7. [Deterministic Replay Recording & NetSync Integration](#7-deterministic-replay-recording--netsync-integration)
8. [Compiler-Verified Binary ABI & Byte-Offset Memory Layouts](#8-compiler-verified-binary-abi--byte-offset-memory-layouts)
9. [Complete API Reference Catalog](#9-complete-api-reference-catalog)
10. [Mirrored JSON Configuration Schema & Override Recipes](#10-mirrored-json-configuration-schema--override-recipes)
11. [Production C++20 Engineering Recipes](#11-production-c20-engineering-recipes)
12. [Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9](#12-apple-m5-max-performance-memory-budgets--comparison-vs-ue-59)
13. [Concurrency Contract, Verified Code Nuances & Troubleshooting Playbook](#13-concurrency-contract-verified-code-nuances--troubleshooting-playbook)

---

## 1. Architecture Overview & Ownership Matrix

Action-combat and platforming games live or die by input feel: a parry pressed 4 frames before hit-stun ends must execute on the **exact first legal frame**; pressing `R1 + Triangle` for a special slash must never leak a stray `Triangle` light attack; opening the pause menu must swallow movement axes cleanly; and every sword parry or collapsing stone pillar should synthesize distinct high-frequency metallic ring vs. low-frequency seismic rumble across dual actuators and adaptive triggers without allocating a single byte on the heap.

OrraMetal decouples physical hardware polling from logical gameplay actions across a strictly bounded, value-typed pipeline:

| Component | Header & Line Range | Exact `sizeof` (ARM64) | Responsibility |
|---|---|---|---|
| `RawInputSnapshot` | `Engine/Input/InputActionSystem.hpp:270-318` | `88 B` | Device-agnostic per-frame hardware snapshot (256-bit keyboard bitset, 8 mouse buttons, 16 gamepad buttons, mouse pos/delta/wheel, dual analog sticks, dual analog triggers) |
| `InputSource` & `ConsumedInputMask` | `Engine/Input/InputActionSystem.hpp:324-417` | `8 B` / `40 B` | Physical input address (`Key`, `MouseBtn`, `GamepadBtn`, `LeftTrigger`, `RightTrigger`) and per-tick bitmask tracking consumed hardware sources across contexts and chords |
| `StickConfig`, `processStick2D()`, `processTrigger1D()` | `Engine/Input/InputActionSystem.hpp:115-264` | `20 B` | `Axial` / `Radial` / `ScaledRadial` deadzones + `Linear` / `Quadratic` / `Cubic` / `Exponential` response curves + trigger normalization |
| `ActionBinding`, `Axis2DBinding`, `InputContext`, `InputBindingProfile` | `Engine/Input/InputActionSystem.hpp:419-534` | `32 B` / `32 B` / `1,816 B` / `29,060 B` | Rebindable action/axis mappings grouped into up to 16 prioritized contexts (`<= 48` action bindings + `<= 8` 2D axes per context) |
| `InputActionSystem` | `Engine/Input/InputActionSystem.hpp:543-922` | `40,664 B` (`39.71 KiB`) | Stateful fixed-array evaluator: priority context stack, 2-pass chord-first conflict resolution, 7 trigger state machines, 64-slot combat action buffer |
| `HapticsSynthesizer` & Event Mappers | `Engine/Input/InputActionSystem.hpp:928-1116` | `856 B` | 16-channel polyphonic AHD + harmonic ripple synthesizer with priority stealing, soft-saturation dual-motor mixing, adaptive trigger arbitration, and Combat/Destruction event mappers |
| `InputActionSystemConfig` | `Engine/Input/InputActionSystem.hpp:137-198` | `48 B` | Strict Schema v1 config loader mirrored by `Engine/Config/Input/input_action_system_config.json` (key `"Input/InputActionSystem"`) |
| `QuantizedInputFrame` & `TimeScrubRing` | `Engine/Persistence/SaveReplaySystem.hpp:901-1060` | `16 B` / frame | Bitwise-exact deterministic replay ring storing quantized action bitmasks and `int16` stick axes |

### Subsystem Entity-Relationship & Class Topology

```mermaid
erDiagram
    RAW_INPUT_SNAPSHOT ||--|| INPUT_ACTION_SYSTEM : "fed once per fixed tick (88 B POD)"
    INPUT_BINDING_PROFILE ||--|{ INPUT_CONTEXT : "owns up to 16 contexts"
    INPUT_CONTEXT ||--o{ ACTION_BINDING : "owns up to 48 bindings"
    INPUT_CONTEXT ||--o{ AXIS_2D_BINDING : "owns up to 8 2D axes"
    ACTION_BINDING ||--|| INPUT_SOURCE : "primary (+ optional secondary chord)"
    AXIS_2D_BINDING ||--|| STICK_CONFIG : "deadzone + response curve"
    INPUT_ACTION_SYSTEM ||--|| INPUT_BINDING_PROFILE : "embeds profile (29 KiB)"
    INPUT_ACTION_SYSTEM ||--o{ ACTION_OUTPUT : "produces 64 ActionOutputs (12 B each)"
    INPUT_ACTION_SYSTEM ||--o{ BUFFERED_SLOT : "maintains 64 timed combat buffers"
    COMBAT_IMPACT_EVENT ||--o{ HAPTIC_IMPULSE_DESC : "hapticsFromCombatImpact()"
    HAPTIC_IMPULSE_DESC ||--o{ HAPTICS_SYNTHESIZER : "triggers 1 of 16 channels"
    HAPTICS_SYNTHESIZER ||--|| HAPTIC_OUTPUT : "mixes dual-motor + L2/R2 triggers"
```

```mermaid
classDiagram
    class RawInputSnapshot {
        +array~uint64_t,4~ keyBits
        +uint8_t mouseButtons
        +uint16_t gamepadButtons
        +V2 mousePosPx
        +V2 mouseDeltaPx
        +float mouseWheel
        +V2 leftStickRaw
        +V2 rightStickRaw
        +float leftTriggerRaw
        +float rightTriggerRaw
        +setKey(KeyCode, bool) void
        +setMouseButton(MouseButton, bool) void
        +setGamepadButton(GamepadButton, bool) void
    }
    class InputBindingProfile {
        +array~InputContext,16~ contexts
        +uint32_t contextCount
        +addContext(id, prio, policy) InputContext*
        +findContext(id) InputContext*
        +rebind(ctxId, actId, prim, sec) bool
    }
    class InputActionSystem {
        -InputBindingProfile profile
        -array triggerStates
        -array~ActionOutput,64~ actions
        -array~V2,8~ axes2D
        -array~BufferedSlot,64~ actionBuffer
        -double clockSec
        +setProfile(profile) void
        +pushContext(id) bool
        +popContext(id) bool
        +update(raw, dtSec) void
        +action(id) ActionOutput
        +axis2D(id) V2
        +tryConsumeBuffered(id, canExec) bool
        +consumeHighestPriorityBuffered(mask) ActionId
    }
    class HapticsSynthesizer {
        -array~Channel,16~ channels
        -HapticOutput lastOutput
        +clear() void
        +trigger(desc) void
        +update(dtSec) HapticOutput
        +output() HapticOutput
        +activeChannelCount() uint32_t
    }
    RawInputSnapshot ..> InputActionSystem : sampled by update()
    InputActionSystem *-- InputBindingProfile : owns copy
```

---

## 2. Design Philosophy & Input Pattern Decision Tree

### 2.1 Why Static Value-Typed Input Beats Dynamic Delegate Graphs

Unreal Engine 5.9's Enhanced Input stacks `UInputAction` UObjects, `UInputMappingContext` assets, polymorphic `UInputTrigger` / `UInputModifier` subobjects, and multicast delegates (`FEnhancedInputActionEventBinding`). While flexible for Blueprints, it scatters input evaluation across hundreds of heap objects, makes deterministic rollback / replay recording non-trivial, and leaves combat input buffering to ad-hoc Blueprint timers.

`Engine/Input/InputActionSystem.hpp` takes the opposite, Decima-inspired systems approach:
1. **Zero Heap Allocations Ever:** Every table (`kMaxActions = 64`, `kMaxAxes2D = 8`, `kMaxContexts = 16`, `kMaxBindingsPerContext = 48`, `kMaxHapticChannels = 16`) is a fixed `std::array`. `InputActionSystem` can be placed on the stack, inside a simulation state struct, or copied directly during rollback snapshotting!
2. **Pull-Based Deterministic Queries:** Rather than firing re-entrant callbacks mid-update that mutate gameplay state in arbitrary binding order, `update(raw, dtSec)` resolves the entire frame cleanly into `actions[64]`, `axes2D[8]`, and `actionBuffer[64]`. Downstream systems (`Locomotion`, `Combat`, `Camera`, `UI`) pull outputs in deterministic `SystemScheduler` DAG order.
3. **First-Class Combat Buffering:** Buffering is not an afterthought bolted onto animation montages; every `ActionBinding` declares its own `bufferWindowSec` (e.g., `0.150f` for 150 ms) and `bufferPriority` (`0..255`), and the combat state machine atomically consumes the single highest-priority legal action on the exact first frame a cancel window opens.

### 2.2 Decision Tree: Selecting Trigger Kinds, Buffering & Axes

```mermaid
flowchart TD
    Start["Designing a New Player Input"] --> Q1{"Is this a continuous 2D vector\n(move, camera look, aim)?"}
    Q1 -- "Yes" --> Axis["Use Axis2DBinding (0..7)\nChoose DeadZoneMode + ResponseCurve"]
    Axis --> Q1a{"Locomotion or Aiming?"}
    Q1a -- "Locomotion / Camera" --> Scaled["DeadZoneMode::ScaledRadial\nResponseCurve::Cubic (smooth micro-walk)"]
    Q1a -- "Strict 4-way D-Pad / Grid" --> Axial["DeadZoneMode::Axial\nResponseCurve::Linear"]

    Q1 -- "No (Discrete / Modal Action)" --> Q2{"Requires two simultaneous\ninputs (e.g. R1 + Triangle)?"}
    Q2 -- "Yes" --> Chord["TriggerKind::Chord\nPass 0 suppresses Pass 1 standalone\nbindings sharing primary or secondary"]
    Q2 -- "No" --> Q3{"Depends on press timing\n(charge, quick press, double-tap)?"}

    Q3 -- "Charge / Heavy Attack / Interact Hold" --> Hold["TriggerKind::Hold\nSet paramSec = hold duration (e.g. 0.30s)\nRead holdProgress01 for UI ring"]
    Q3 -- "Quick Tap vs Hold Split" --> Tap["TriggerKind::Tap\nSet paramSec = max tap duration (e.g. 0.18s)\nFires on release if held <= paramSec"]
    Q3 -- "Double-Tap Dash / Sprint" --> Dbl["TriggerKind::DoubleTap\nSet paramSec = max gap (e.g. 0.25s)\nFires on 2nd rising edge"]
    Q3 -- "Immediate Edge or Sustained Guard" --> Q4{"Sustained state (Block/Sprint)\nor single edge (Attack/Parry/Jump)?"}

    Q4 -- "Sustained while held" --> Down["TriggerKind::Down\n(or check action(id).isDown)"]
    Q4 -- "Release edge (Bow release)" --> Rel["TriggerKind::Released"]
    Q4 -- "Single press edge" --> Press["TriggerKind::Pressed"]

    Press --> Q5{"Can player press slightly early\nduring recovery / hit-stun?"}
    Chord --> Q5
    Hold --> Q5
    Q5 -- "Yes (Combat / Vault / Jump)" --> Buf["Set bufferWindowSec = 0.12 - 0.18s\nSet bufferPriority (Parry > Dodge > Attack)\nPoll consumeHighestPriorityBuffered(legalMask)"]
    Q5 -- "No (Menu / Photo Mode / Debug)" --> Direct["Poll action(id).triggered directly\nSet bufferWindowSec = 0.0f"]
```

---

## 3. Priority Context Stack, Consumption Policies & Runtime Rebinding

### 3.1 Priority Ordering & Tie-Breaking Semantics

`InputBindingProfile` holds up to `kMaxContexts = 16` contexts (`InputContext`), each configured with:
- `ContextId id` (`uint16_t`) — built-in `StandardContext` values (`Gameplay = 0`, `CombatLockOn = 1`, `Climb = 2`, `Dialogue = 3`, `Menu = 4`) or custom game IDs (`>= 5`).
- `int32_t priority` — higher integer evaluates **first** (e.g., `Menu = 1000`, `Dialogue = 600`, `CombatLockOn = 300`, `Climb = 250`, `Gameplay = 100`).
- `ContextPolicy policy` — controls how lower-priority contexts see physical inputs.
- `bool enabled` & `uint32_t stackOrder` — mutated by `pushContext(id)` / `popContext(id)`.

Each frame inside `InputActionSystem::update()` (`InputActionSystem.hpp:655-675`):
1. Collects indices of all contexts where `enabled == true` into a stack-allocated `std::array<uint32_t, 16> order`.
2. Insertion-sorts `order` in **descending** order by `(priority, stackOrder)`:
   ```cpp
   const bool higher = ( kc.priority > pc.priority ) ||
                       ( kc.priority == pc.priority && kc.stackOrder > pc.stackOrder );
   ```
   When two enabled contexts share the same `priority`, the one **most recently pushed** (`pushContext()` assigns `nextStackSerial++`) wins! Re-pushing an already enabled context bumps its `stackOrder` to the top of its priority tier.

### 3.2 `ContextPolicy` Conflict Resolution Matrix

A single `ConsumedInputMask consumed{}` starts clear at the top of `update()` and accumulates masked hardware inputs after each enabled context finishes evaluating:

| `ContextPolicy` | Inputs Consumed for Lower-Priority Contexts | Does It Consume Unpressed Bound Inputs? | Canonical Use Cases |
|---|---|---|---|
| `Passthrough` (`0`) | **None** (`consumed` untouched) | No | Telemetry overlay, screenshot hotkey, passive camera look-assist, accessibility monitor |
| `ConsumeBoundInputs` (`1`) | Every active `ActionBinding::primary` (and `secondary` if `TriggerKind::Chord`), every active `Axis2DBinding` stick (`leftStick`/`rightStick`) and cardinal `KeyCode` (`PosX/NegX/PosY/NegY`) declared in this context | **Yes — unconditionally while context is enabled!** | `CombatLockOn` remapping `East` from `Roll` to `Sidestep` while letting unbound `WASD`/`LeftStick` pass through to `Gameplay` |
| `BlockAllLower` (`2`) | **All physical inputs** (`consumed.consumeAll()`: all 256 keys, 8 mouse buttons, 16 gamepad buttons, both triggers, both sticks) | **Yes — swallows everything below** | `Menu`, Pause screen, Modal confirmation, Photo Mode, Cutscene Dialogue |

> **Design Callout (`InputActionSystem.hpp:834-860`):** Because `ConsumeBoundInputs` marks a context's declared bindings as consumed *even when the button is not currently pressed*, releasing a button while `CombatLockOn` is active will NOT accidentally fire a `Released` or `Tap` trigger on the shadowed `Gameplay` binding below it! However, if `CombatLockOn` is popped while a button is physically held down, the lower `Gameplay` context will immediately see `curr == true` on the next tick (creating a rising edge if `prevActive` was false). Clear/gate transitions intentionally if you don't want held buttons to fire on context pop.

### 3.3 Runtime Player Rebinding

Players can rebind any action at runtime with zero allocations:
```cpp
// Rebind ActRoll inside Gameplay context from Gamepad East to Keyboard LeftShift
bool ok = sys.bindingProfile().rebind(
    engine::input::ContextId( engine::input::StandardContext::Gameplay ),
    ActRoll,
    engine::input::InputSource::key( engine::input::KeyCode::LeftShift ) );
```
- `InputContext::rebindAction()` scans `bindings[0..bindingCount)` for the **first** active binding matching `actionId` and replaces its `primary` and `secondary` `InputSource`.
- **Nuance:** If a single `actionId` has *two* bindings inside the same context (e.g., one keyboard binding and one gamepad binding), `rebindAction()` only modifies the first match! To support independent KB/M and Gamepad rebinding cleanly, either keep separate `GameplayKeyboard` and `GameplayGamepad` contexts (both at priority `100` with `Passthrough` or separate `ContextId`s) or iterate `ctx->bindings` directly by `SourceKind`.

### 3.4 Worked Context-Stack Trace: `Menu` (1000) -> `CombatLockOn` (300) -> `Gameplay` (100)

The exact sequence exercised by `tests/RuntimeTier1Test.cpp:943-1067` demonstrates how `(priority, stackOrder)` sorting and `ConsumedInputMask` compose across three live contexts:

| Step | Enabled Context Stack (Eval Order) | Raw Physical Input | `consumed` After Context 0 | `consumed` After Context 1 | Resolved Outputs (`actions` / `axes2D`) |
|---|---|---|---|---|---|
| **1** | `[Gameplay(100)]` | `Gamepad::East` + `Key::W` | `East`, `LeftStick`, `WASD` | — | `ActRoll.triggered = true`, `ActSidestep = false`, `axes2D[0].y > 0.9` |
| **2** | `[CombatLockOn(300), Gameplay(100)]` | `Gamepad::East` + `Key::W` | `East` ONLY (`ConsumeBoundInputs`) | `East`, `LeftStick`, `WASD` | `ActSidestep.triggered = true`, `ActRoll = false` (shadowed!), `axes2D[0].y > 0.9` (`W` passed through!) |
| **3** | `[Menu(1000), CombatLockOn(300), Gameplay(100)]` | `Gamepad::East` + `Gamepad::South` + `Key::W` | **ALL** (`BlockAllLower -> consumeAll()`) | **ALL** | `ActMenuConfirm.triggered = true`, `ActSidestep = false`, `ActRoll = false`, `axes2D[0] = (0, 0)` |
| **4** | `[Gameplay(100)]` after `rebind(Gameplay, ActRoll, LeftShift)` | `Key::LeftShift` | `LeftShift`, `LeftStick`, `WASD` | — | `ActRoll.triggered = true` (0 allocs, live rebind took effect immediately!) |

---

## 4. Trigger State Machine, Chord Suppression & Combat Action Buffering

### 4.1 Complete Action & Buffer Lifecycle (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Idle

    Idle --> Pressed : "Rising edge (curr && !prevActive)"
    Idle --> ChordActive : "Pass 0: primary && secondary both active"

    state "Chord Suppression (Pass 0 -> Pass 1)" as ChordBlock {
        ChordActive --> ChordHeld : "Marks primary & secondary in ctxLocalConsumed"
        ChordHeld --> ChordHeld : "Pass 1 standalone bindings see evalSource == 0"
    }
    ChordHeld --> Released : "Either chord input drops"

    Pressed --> Down : "TriggerKind::Pressed fires 1 tick"
    Pressed --> HoldCharging : "TriggerKind::Hold (heldSec = dt)"
    Pressed --> TapTiming : "TriggerKind::Tap (heldSec = dt)"
    Pressed --> DoubleTapArmed : "TriggerKind::DoubleTap (1st rising, sinceTapSec = 0)"

    HoldCharging --> HoldCharging : "curr && heldSec < paramSec (holdProgress01 grows)"
    HoldCharging --> HoldFired : "heldSec + 1e-5 >= paramSec (fires ONCE)"
    HoldCharging --> Released : "Released before paramSec (aborted)"
    HoldFired --> Released : "Input drops (resets holdFired = false)"

    TapTiming --> TapFired : "Falling edge && heldSec <= paramSec + 1e-5"
    TapTiming --> Released : "Held past paramSec (no fire on release)"

    DoubleTapArmed --> DoubleTapFired : "2nd rising edge && sinceTapSec <= paramSec + 1e-5"
    DoubleTapArmed --> Idle : "sinceTapSec > paramSec + 1e-5 (disarms)"

    Pressed --> Buffered : "fired && bufferWindowSec > 0 -> stampBuffer()"
    ChordActive --> Buffered : "fired && bufferWindowSec > 0 -> stampBuffer()"
    HoldFired --> Buffered : "fired && bufferWindowSec > 0 -> stampBuffer()"
    TapFired --> Buffered : "fired && bufferWindowSec > 0 -> stampBuffer()"
    DoubleTapFired --> Buffered : "fired && bufferWindowSec > 0 -> stampBuffer()"

    state "Combat Input Buffer (per ActionId)" as BufferState {
        Buffered --> Buffered : "clockSec <= expiresAtSec && !canExecuteNow"
        Buffered --> Consumed : "tryConsumeBuffered / consumeHighestPriorityBuffered"
        Buffered --> Expired : "clockSec > expiresAtSec + 1e-6"
    }

    Consumed --> Idle : "slot.active = false (fires exactly once)"
    Expired --> Idle : "slot.active = false (dropped cleanly)"
    Down --> Released : "Falling edge (!curr && prevActive)"
    Released --> Idle : "TriggerKind::Released fires 1 tick"
```

### 4.2 Exact Evaluation Rules for All 7 `TriggerKind` Modes (`InputActionSystem.hpp:688-796`)

Inside each enabled context `ci`, `update()` runs **two passes**:
- **Pass 0 (`pass == 0`):** Evaluates only bindings where `b.trigger == TriggerKind::Chord`. Whenever a chord is currently active (`v1 > 0 && v2 > 0`), it sets `ctxLocalConsumed.markConsumed(b.primary)` and `ctxLocalConsumed.markConsumed(b.secondary)`.
- **Pass 1 (`pass == 1`):** Computes `combined = consumed | ctxLocalConsumed` (for keys, mouse, gamepad, triggers) and evaluates all non-chord bindings. Any standalone binding using either button of an active chord reads `evalSource() == 0.f` and is completely suppressed!

Every `(contextIndex, bindingIndex)` slot owns an independent `TriggerState` (`prevActive`, `holdFired`, `armedDoubleTap`, `heldSec`, `sinceTapSec`). Exact trigger behavior:

| `TriggerKind` | `paramSec` Meaning | Fires (`triggered = true`) When | `holdProgress01` | State Reset Rule |
|---|---|---|---|---|
| `Pressed` (`0`) | Unused | `curr && !st.prevActive` (rising edge, 1 frame) | `0.0` | Next tick |
| `Released` (`1`) | Unused | `!curr && st.prevActive` (falling edge, 1 frame) | `0.0` | Next tick |
| `Down` (`2`) | Unused | `curr` (every tick while held) | `0.0` | When released |
| `Hold` (`3`) | Required hold duration (`max(1e-3, paramSec)`) | First tick where `curr && !st.holdFired && st.heldSec + 1e-5 >= req` | `clamp01(st.heldSec / req)` | Resets `heldSec = 0`, `holdFired = false` when `!curr` |
| `Tap` (`4`) | Max tap duration (`max(1e-3, paramSec)`) | Falling edge (`!curr && st.prevActive`) where `st.heldSec <= maxTap + 1e-5` | `0.0` | Resets `heldSec = 0` when `!curr` |
| `DoubleTap` (`5`) | Max inter-press window (`max(1e-3, paramSec)`) | 2nd rising edge while `st.armedDoubleTap && st.sinceTapSec <= win + 1e-5` | `0.0` | Disarms if `sinceTapSec > win + 1e-5`; resets to `999.f` after firing |
| `Chord` (`6`) | Unused | Rising edge of `(v1 > 0 && v2 > 0)` (Pass 0) | `0.0` | Suppresses Pass 1 inputs for entire duration `curr == true` |

**Multi-Binding OR Aggregation (`InputActionSystem.hpp:787-791`):**
If multiple bindings map to the same `ActionId` (e.g., Keyboard `Space` AND Gamepad `South` both bound to `ActJump`), their outputs merge monotonically each tick:
- `out.triggered = out.triggered || fired`
- `out.isDown = out.isDown || curr`
- `out.holdProgress01 = std::max(out.holdProgress01, holdProg)`
- `out.value = std::max(out.value, curr ? v1 : 0.f)`

### 4.3 Frame-Accurate Combat Input Buffer Deep Dive

Whenever a binding fires (`fired == true`) and `b.bufferWindowSec > 0.f`, `stampBuffer()` writes `actionBuffer[actionId]`:
```cpp
slot.active         = true;
slot.actionId       = actionId;
slot.priority       = priority;
slot.triggeredAtSec = clockSec;
slot.expiresAtSec   = clockSec + double( windowSec );
```
Note that `clockSec` is accumulated in **64-bit IEEE `double`** (`clockSec += double(dt)`), avoiding 32-bit float precision drift even after 100+ hours of continuous play.

**Two Consumption APIs:**
1. **`bool tryConsumeBuffered(ActionId id, bool canExecuteNow)` (`InputActionSystem.hpp:872-886`):**
   - Checks expiry (`clockSec > slot.expiresAtSec + 1e-6`), deactivating stale slots.
   - If `!canExecuteNow`, returns `false` **without** clearing the slot (so it remains armed for the next tick).
   - On the first tick where `canExecuteNow == true`, clears `slot.active = false` and returns `true` **exactly once**.
2. **`ActionId consumeHighestPriorityBuffered(uint64_t legalActionMask)` (`InputActionSystem.hpp:896-921`):**
   - Scans all 64 slots against a 64-bit `legalActionMask` (`(legalActionMask >> i) & 1ull` — matching `kMaxActions == 64` 1-to-1!).
   - Among all active, non-expired, legal actions, selects the winner by:
     1. Highest `slot.priority` (`uint8_t`, e.g., `Parry = 5 > Sidestep = 3 > Roll = 2 > LightAttack = 1`).
     2. Tie-breaker: **most recent** `slot.triggeredAtSec` (the player's latest conscious correction wins if two equal-priority actions were buffered).
   - Consumes the winner (`actionBuffer[best].active = false`) and returns its `ActionId` (or `kInvalidAction` if none eligible).
   - **Important:** Non-winning buffered slots remain active until they expire or are explicitly consumed; if you want executing a Parry to wipe a lower-priority buffered Attack, clear or ignore lower slots after committing the Parry state.

#### Worked 60 Hz Combat Cancel-Window Trace (`dt = 16.667 ms`, `bufferWindowSec = 150 ms`)

| Frame | `clockSec` (ms) | Combat State | Legal Mask | Player Input | Buffered Slots Active | `consumeHighestPriorityBuffered()` Result |
|---|---|---|---|---|---|---|
| `F0` | `0.0` | Light Attack Active (Locked) | `0` | Presses `LightAttack` (P1) | `{Attack: exp 150.0}` | `kInvalidAction` (locked) |
| `F2` | `33.3` | Light Attack Active (Locked) | `0` | Enemy swings! Presses `Parry` (P5) | `{Attack: exp 150.0, Parry: exp 183.3}` | `kInvalidAction` (locked) |
| `F5` | `83.3` | Cancel Window Opens (Parry + Dodge) | `bit(Parry) \| bit(Roll)` | None (buttons already released!) | `{Attack: exp 150.0, Parry: exp 183.3}` | **`ActParry` (P5 wins immediately on Frame 5!)** |
| `F6` | `100.0` | Parry Active (Locked) | `0` | None | `{Attack: exp 150.0}` (Parry already consumed) | `kInvalidAction` |
| `F10` | `166.7` | Parry Recovery Ends | `bit(Attack)` | None | `{}` (`Attack` expired at `150.0 ms`!) | `kInvalidAction` (stale attack dropped cleanly!) |

---

## 5. Analog Deadzones, Response Curves & Dual-Input Axis Merging

### 5.1 Raw-to-Logical 2D Axis Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    RawStick["RawInputSnapshot\nleftStickRaw / rightStickRaw\n[-1..+1]^2"] --> DZ["DeadZone Filter\nAxial | Radial | ScaledRadial\n(innerDeadZone, outerDeadZone)"]
    DZ --> Curve["ResponseCurve Shaping\nLinear | Quadratic | Cubic | Exp\n* sensitivity"]
    RawKeys["RawInputSnapshot\nkeyBits[4] (WASD / Arrows)"] --> KeyMask["evalSource() vs\nConsumedInputMask\nNormalize diagonal <= 1.0"]
    Curve --> Merge["Sum Stick + Key Vector\nClamp length <= 1.0\nKeep max length_sq across contexts"]
    KeyMask --> Merge
    Merge --> Out["InputActionSystem::axes2D[axisId]\nFinal V2 [-1..+1]^2"]
```

### 5.2 Exact Mathematical Comparison of `DeadZoneMode` & `ResponseCurve` (`InputActionSystem.hpp:206-255`)

Let $i = \text{clamp01}(\text{innerDeadZone})$, $o = \max(i + 10^{-3}, \text{clamp01}(\text{outerDeadZone}))$, and $\text{spanInv} = \frac{1}{o - i}$.

| `DeadZoneMode` | Formula on Raw Vector $\mathbf{r} = (r_x, r_y)$ | Behavioral Trade-off |
|---|---|---|
| `Axial` (`0`) | Independently maps each axis: if $|r_k| \le i \Rightarrow 0$, else $\text{sign}(r_k) \cdot f(\text{clamp01}((|r_k|-i)\cdot\text{spanInv}))$. Then clamps total vector length $\le 1$, then multiplies by `sensitivity`. | Snaps cleanly to pure horizontal/vertical axes (good for 2D menus/ladders); creates dead cross-shaped bands near diagonals. |
| `Radial` (`1`) | Computes $m = \|\mathbf{r}\|$. If $m \le i$ or non-finite $\Rightarrow (0, 0)$. Else $\hat{\mathbf{d}} = \mathbf{r}/m$, outputs $\hat{\mathbf{d}} \cdot f(\text{clamp01}(m)) \cdot \text{sensitivity}$. | Preserves exact radial direction, but produces a **step discontinuity** from `0` to $f(i)$ when crossing the inner deadzone boundary! |
| **`ScaledRadial` (`2`)** *(Default)* | Computes $m = \|\mathbf{r}\|$. If $m \le i$ or non-finite $\Rightarrow (0, 0)$. Else $\hat{\mathbf{d}} = \mathbf{r}/m$, $n = \text{clamp01}((m - i)\cdot\text{spanInv})$, outputs $\hat{\mathbf{d}} \cdot f(n) \cdot \text{sensitivity}$. | **Recommended for 3D character movement & camera look:** zero discontinuity at inner edge, reaches `1.0` cleanly at `outerDeadZone = 0.96` even on worn thumbsticks! |

**Response Curves $f(n)$ for $n \in [0, 1]$:**
- `Linear`: $f(n) = n$
- `Quadratic`: $f(n) = n^2$
- `Cubic` *(default)*: $f(n) = n^3$ (gives fine slow-walk / stealth micro-control across the first 50% of thumbstick deflection while still snapping smoothly to full sprint near the rim)
- `Exponential`: $f(n) = n^{\max(0.1,\ \text{exponent})}$ (default `exponent = 2.2`)

**Worked Verification Values (`inner = 0.15, outer = 0.95, sensitivity = 1.0`, matching `RuntimeTier1Test.cpp:909-920`):**
- Raw `(0.10, 0.05)` $\rightarrow$ $m = 0.1118 \le 0.15 \Rightarrow (0.0,\ 0.0)$
- Raw `(0.55, 0.00)` $\rightarrow$ $n = (0.55 - 0.15) / 0.80 = 0.50 \Rightarrow$ `Linear = 0.50`, `Quadratic = 0.25`, **`Cubic = 0.125`**, `Exp(2.2) = 0.2176`
- Raw `(1.00, 0.00)` $\rightarrow$ $n = \text{clamp01}((1.0 - 0.15)/0.80) = 1.00 \Rightarrow (1.0,\ 0.0)$

#### Complete Response Curve Lookup Table (`ScaledRadial`, Default `inner = 0.14`, `outer = 0.96`, `exp = 2.2`)

| Raw Magnitude $\|\mathbf{r}\|$ | Rescaled $n$ | `Linear` ($n$) | `Quadratic` ($n^2$) | `Cubic` ($n^3$, Default) | `Exponential` ($n^{2.2}$) | Locomotion Feel Band |
|---|---|---|---|---|---|---|
| `0.00` – `0.14` | `0.000` | `0.000` | `0.000` | `0.000` | `0.000` | Rest deadzone (zero drift) |
| `0.25` | `0.134` | `0.134` | `0.018` | `0.002` | `0.012` | Ultra-fine micro-step / aim nudge |
| `0.40` | `0.317` | `0.317` | `0.101` | `0.032` | `0.080` | Slow stealth / careful balance walk |
| `0.55` | `0.500` | `0.500` | `0.250` | `0.125` | `0.218` | Measured walk / strafe control |
| `0.70` | `0.683` | `0.683` | `0.466` | `0.318` | `0.432` | Brisk walk / jog transition |
| `0.85` | `0.866` | `0.866` | `0.750` | `0.649` | `0.728` | Fast run |
| `0.96` – `1.00` | `1.000` | `1.000` | `1.000` | `1.000` | `1.000` | Full sprint / max turn rate |

**1D Analog Trigger Helper (`processTrigger1D`, lines 257–264):**
$$\text{processTrigger1D}(\text{raw}, i, o) = \begin{cases} 0 & \text{if } \text{raw} \le i \\ \text{clamp01}\left(\frac{\text{raw} - i}{\max(i + 10^{-3}, o) - i}\right) & \text{otherwise} \end{cases}$$

---

## 6. Procedural Dual-Motor & Adaptive Trigger Haptics Synthesizer

### 6.1 16-Channel Polyphonic Envelope & Soft-Saturation Architecture

`HapticsSynthesizer` (`InputActionSystem.hpp:998-1116`) turns physical simulation impulses (energy in Joules, distance in meters, parry flags) into continuous dual-motor (`lowFreqMotor`, `highFreqMotor`) and adaptive trigger (`leftTriggerResistance`, `rightTriggerResistance`, `startPos`) drive signals:

```mermaid
flowchart LR
    Ev1["CombatImpactEvent\n(energyJ, parried)"] --> Map1["hapticsFromCombatImpact()"]
    Ev2["Destruction Fracture\n(fractureWorkJ, distM)"] --> Map2["hapticsFromDestruction()"]
    Ev3["Custom Gameplay\nHapticImpulseDesc"] --> Pool

    Map1 --> Pool["HapticsSynthesizer\n16 Fixed Channels\n(Lowest-Priority Stealing)"]
    Map2 --> Pool
    Pool --> Env["Per-Channel AHD Envelope\nAttack -> Hold -> exp(-t/decay)\n* Optional sin(2*pi*rippleHz*t)"]
    Env --> PrioMix["Priority Weight\n0.65 + 0.35*(clamp(prio,0.25,4)/4)"]
    PrioMix --> Sat["Perceptual Soft-Saturation\n1 - exp(-1.35 * sum)"]
    Env --> TrigMax["Adaptive Trigger Arbitration\nMax resistance wins L2 / R2\n+ winner triggerStartPos"]
    Sat --> Out["HapticOutput (24 B)\nlowFreq, highFreq, L2/R2"]
    TrigMax --> Out
```

### 6.2 Exact Envelope, Auto-Reap & Voice-Stealing Formulas

1. **Channel Allocation (`trigger()`, lines 1045–1063):**
   - Scans `channels[0..15]`. Takes the first inactive channel immediately.
   - If all 16 channels are busy, steals the channel with the strictly lowest `c.desc.priority < desc.priority`; if every active channel has priority $\ge$ incoming `desc.priority`, the incoming low-priority impulse is dropped cleanly (0 allocs).
2. **Envelope Evaluation (`evalEnvelope()`, lines 1008–1027):**
   $$\text{env}(t) = \begin{cases} t / t_{\text{atk}} & 0 \le t < t_{\text{atk}} \\ 1 & t_{\text{atk}} \le t < t_{\text{atk}} + t_{\text{hold}} \\ e^{-(t - t_{\text{atk}} - t_{\text{hold}}) / t_{\text{dec}}} & t \ge t_{\text{atk}} + t_{\text{hold}} \end{cases}$$
   When `rippleHz > 0` and `rippleDepth > 0`:
   $$\text{mod}(t) = \tfrac{1}{2} + \tfrac{1}{2}\sin(2\pi f_{\text{ripple}} t), \qquad \text{env}_{\text{out}}(t) = \text{env}(t) \cdot \big(1 - \text{clamp01}(\text{rippleDepth}) \cdot (1 - \text{mod}(t))\big)$$
3. **Automatic Channel Reap (`update()`, lines 1080–1084):**
   A channel deactivates when `elapsedSec >= attackSec + holdSec + 5.5f * decaySec` AND `env < 5e-3f` ($e^{-5.5} \approx 0.00409 < 0.005$, guaranteeing silent smooth tail retirement).
4. **Soft-Saturation Dual-Motor Mix (`update()`, lines 1085–1106):**
   $$w_k = 0.65 + 0.35 \cdot \frac{\text{clamp}(p_k, 0.25, 4.0)}{4.0}$$
   $$S_{\text{low}} = \sum_k \text{lowFreqPeak}_k \cdot \text{env}_k \cdot w_k, \qquad \text{lowFreqMotor} = 1 - e^{-1.35 \cdot S_{\text{low}}}$$
   (identical curve for `highFreqMotor`). Stacking 3 heavy explosions smoothly saturates toward `1.0` instead of flat-topping abruptly.

### 6.3 Built-In Physical Waveform Profiles

| Event Mapper | Condition | `lowFreqPeak` | `highFreqPeak` | Attack / Hold / Decay (ms) | Ripple | Adaptive Triggers | Priority |
|---|---|---|---|---|---|---|---|
| `hapticsFromCombatImpact()` | `ev.parried != 0` ($E_n = \text{clamp01}(E/180\text{ J})$) | `0.28 + 0.30 E_n` | **`0.72 + 0.28 E_n`** | `4 / 18 / 110` | `140 Hz`, depth `0.35` (steel ring!) | `L2 = 0.65 + 0.30 E_n`, `R2 = 0.45`, start `0.15` | `3.0` |
| `hapticsFromCombatImpact()` | `ev.parried == 0` (kinetic strike) | **`0.45 + 0.55 E_n`** | `0.25 + 0.45 E_n` | `10 / 30 / 180` | `38 Hz`, depth `0.20` (body thump!) | `L2 = 0`, `R2 = 0.35 + 0.50 E_n`, start `0.25` | `2.0` |
| `hapticsFromDestruction()` | $A = \frac{1}{1 + 0.12 d^2}$, $E_n = \text{clamp01}(W/900\text{ J}) A$ | `min(1, 0.25 + 0.85 E_n) * A` | `min(1, 0.15 + 0.65 E_n) * A` | `18 / 55 / 320` | `24 Hz`, depth `0.35` (seismic rumble) | `0` | `2.5 * A` |

### 6.4 Worked Numerical Haptics Waveform & Soft-Saturation Table

Evaluating `evalEnvelope()` and `HapticsSynthesizer::update()` across time illustrates the stark tactile contrast between a crisp steel parry (`120 J`, `parried = 1`), a heavy kinetic hit (`120 J`, `parried = 0`), and a nearby stone fracture (`800 J` at `2.0 m`):

| Metric / Time Sample | Steel Parry (`120 J`, `parried=1`) | Kinetic Strike (`120 J`, `parried=0`) | Stone Fracture (`800 J`, `d=2.0 m`) |
|---|---|---|---|
| Normalized Energy $E_n$ / Atten $A$ | $E_n = 120/180 = 0.6667$ | $E_n = 120/180 = 0.6667$ | $A = \frac{1}{1+0.12\cdot 4} = 0.6757$, $E_n = 0.6006$ |
| Peaks `(lowFreqPeak, highFreqPeak)` | `(0.480, 0.907)` | `(0.817, 0.550)` | `(0.514, 0.365)` |
| Priority Weight $w_k$ | $0.65 + 0.35\cdot(3/4) = 0.9125$ | $0.65 + 0.35\cdot(2/4) = 0.8250$ | $0.65 + 0.35\cdot(1.689/4) = 0.7978$ |
| `t = 4 ms` (End of Parry Attack) | `env = 1.000`, `low = 0.446`, **`high = 0.673`** | `env = 0.400`, `low = 0.305`, `high = 0.217` | `env = 0.222`, `low = 0.116`, `high = 0.084` |
| `t = 12 ms` (Parry Plateau Peak) | `env ≈ 0.83–1.00` (140 Hz ring), **`L2 = 0.85`** | `env = 1.000`, **`low = 0.597`**, `R2 = 0.683` | `env = 0.667`, `low = 0.309`, `high = 0.231` |
| `t = 50 ms` (Early Decay) | `env = e^{-28/110} = 0.775` (modulated) | `env = e^{-10/180} = 0.946` | `env = 1.000` (still in 55 ms hold plateau!) |
| `t = 200 ms` (Mid Tail) | `env = e^{-178/110} = 0.198` | `env = e^{-160/180} = 0.411` | `env = e^{-127/320} = 0.672` |
| Auto-Reap Time (`atk+hold+5.5*dec`) | `627 ms` | `1,030 ms` | `1,833 ms` |

**Perceptual Soft-Saturation Curve (`softMix(s) = 1 - exp(-1.35 * s)`):**
- Single hit (`s = 0.50`) $\rightarrow$ `0.491` (nearly linear response for nuanced light hits)
- Strong parry (`s = 0.83`) $\rightarrow$ `0.674` (punchy headroom left for simultaneous impacts)
- Double clash (`s = 1.60`) $\rightarrow$ `0.885` (distinctly stronger without harsh clipping)
- Quad explosion (`s = 3.20`) $\rightarrow$ `0.987` (asymptotic ceiling $\le 1.0$)

---

## 7. Deterministic Replay Recording & NetSync Integration

`InputActionSystem.hpp` itself does not own disk I/O or replay rings—instead, it integrates cleanly with **`Engine/Persistence/SaveReplaySystem.hpp`** (`QuantizedInputFrame`, `TimeScrubRing`) and **`Engine/Gameplay/DeterministicNetSync.hpp`** (`RollbackSession`). Because `InputActionSystem` is 100% deterministic given identical `(RawInputSnapshot, fixedDtSec)` sequences (and `RawInputSnapshot` is an 88-byte trivially copyable POD struct), studios can choose between two recording tiers:

| Recording Tier | Wire Struct & Size | Bandwidth @ 60 Hz | Best For |
|---|---|---|---|
| **Tier A: Resolved Logical Replay** *(Shipping Default)* | `engine::persistence::QuantizedInputFrame` (`16 B`: `tick`, `uint32_t actionMask`, `int16_t moveX/moveY/lookX/lookY`) | **`960 B/s`** (`57.6 KiB/min`) | Time-scrubbing killcams, combat replays, bug reports, deterministic save archives, GGPO rollback netplay (independent of player key bindings!) |
| **Tier B: Raw Hardware Capture** *(QA / Automated Input Soak)* | `engine::input::RawInputSnapshot` (`88 B`) + context push/pop log | `5.28 KiB/s` (`316.8 KiB/min`) | Reproducing exact chord timing, deadzone edge cases, and rebinding bugs across hardware changes |

### End-to-End Record & Deterministic Time-Scrub Replay Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant OS as "macOS NSEvent / GCController"
    participant Input as "InputActionSystem"
    participant Sim as "Fixed-Tick Simulation (60/120 Hz)"
    participant Ring as "TimeScrubRing (SaveReplaySystem)"

    Note over OS,Ring: LIVE RECORDING PATH (0 Heap Allocations)
    OS->>Input: Fill 88 B RawInputSnapshot
    Input->>Input: update(raw, kFixedDt)
    Input->>Sim: Pack triggered/buffered actions -> uint32 actionMask + axis2D(0/1)
    Sim->>Ring: qf = QuantizedInputFrame::make(tick, mask, move.x, move.y, look.x, look.y)
    Sim->>Sim: stepWorld(state, qf) -> digest = hashWorld(state)
    Sim->>Ring: recordTick(qf, digest) [+ recordKeyframe every 30 ticks]

    Note over OS,Ring: DETERMINISTIC TIME-SCRUB / REPLAY PATH
    Ring->>Sim: scrubToTick(targetTick): locate nearest keyframe <= targetTick
    Ring->>Sim: restoreKeyframe(blob) + verify CRC32
    loop For t = keyframeTick + 1 .. targetTick
        Ring->>Sim: Feed stored QuantizedInputFrame[t] (dequantizeAxis -> float)
        Sim->>Sim: stepWorld(state, qf)
    end
    Sim->>Ring: Assert actualDigest == expectedDigest (bitwise exact!)
```

---

## 8. Compiler-Verified Binary ABI & Byte-Offset Memory Layouts

All sizes and byte offsets below were compiler-verified on Apple Silicon ARM64 (`LP64`, `clang++ -std=c++20`):

### 8.1 `RawInputSnapshot` — Exact 88 Bytes (`alignof = 8 B`)

```text
struct engine::input::RawInputSnapshot  (sizeof = 88 B, alignof = 8 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field & Semantics                                             |
+---------------+---------------------------------------------------------------+
|   0 ..  31    | keyBits[4]      : uint64_t[4]  (256-bit keyboard bitset)      |
|  32           | mouseButtons    : uint8_t      (bits 0..4 = Left..X2)         |
|  33           | [padding 1 B]                                                 |
|  34 ..  35    | gamepadButtons  : uint16_t     (bits 0..13 = South..Select)   |
|  36 ..  39    | [padding 4 B]   (aligns simd_float2 to 8-byte boundary)       |
|  40 ..  47    | mousePosPx      : V2 (simd_float2, native display px)         |
|  48 ..  55    | mouseDeltaPx    : V2 (simd_float2, per-frame delta px)        |
|  56 ..  59    | mouseWheel      : float                                       |
|  60 ..  63    | [padding 4 B]                                                 |
|  64 ..  71    | leftStickRaw    : V2 (simd_float2, [-1..+1]^2)                |
|  72 ..  79    | rightStickRaw   : V2 (simd_float2, [-1..+1]^2)                |
|  80 ..  83    | leftTriggerRaw  : float [0..1]                                |
|  84 ..  87    | rightTriggerRaw : float [0..1]                                |
+---------------+---------------------------------------------------------------+
Total: 88 bytes (trivially copyable POD; 0.69 Apple Silicon cache lines)
```

### 8.2 `ActionBinding` (32 B), `InputSource` (8 B) & `ActionOutput` (12 B)

```text
struct engine::input::ActionBinding  (sizeof = 32 B, alignof = 4 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field & Semantics                                             |
+---------------+---------------------------------------------------------------+
|   0 ..   1    | actionId        : uint16_t (0..63, or kInvalidAction 0xFFFF)  |
|   2           | trigger         : TriggerKind (uint8_t, 0..6)                 |
|   3           | [padding 1 B]                                                 |
|   4 ..  11    | primary         : InputSource {kind(4), code(5), pad(6..7),   |
|               |                   analogThreshold(8..11)}                     |
|  12 ..  19    | secondary       : InputSource {kind(12), code(13), pad(14..15)|
|               |                   analogThreshold(16..19)} (Chord 2nd input)  |
|  20 ..  23    | paramSec        : float (Hold / Tap / DoubleTap duration sec) |
|  24 ..  27    | bufferWindowSec : float (combat input buffer window in sec)   |
|  28           | bufferPriority  : uint8_t (0..255, higher wins mask tie)      |
|  29           | active          : bool                                        |
|  30 ..  31    | [padding 2 B]                                                 |
+---------------+---------------------------------------------------------------+

struct engine::input::ActionOutput  (sizeof = 12 B, alignof = 4 B)
+---------+---------+---------+----------------+----------------+
| Byte 0  | Byte 1  | 2 .. 3  | Bytes 4 .. 7   | Bytes 8 .. 11  |
| trig(1B)| down(1B)| pad(2B) | holdProgress01 | value (float)  |
+---------+---------+---------+----------------+----------------+

struct engine::persistence::QuantizedInputFrame  (sizeof = 16 B, Replay Wire ABI)
+-------------+-------------+---------+---------+---------+---------+
| Bytes 0..3  | Bytes 4..7  | 8 .. 9  | 10..11  | 12..13  | 14..15  |
| tick (u32)  | actionMask  | moveX   | moveY   | lookX   | lookY   |
|             | (u32 bits)  | (int16) | (int16) | (int16) | (int16) |
+-------------+-------------+---------+---------+---------+---------+
```

### 8.3 `HapticImpulseDesc` (44 B), `HapticOutput` (24 B) & System Totals

```text
struct engine::input::HapticImpulseDesc  (sizeof = 44 B, 11 contiguous floats)
[0..3] lowFreqPeak | [4..7] highFreqPeak | [8..11] attackSec | [12..15] holdSec
[16..19] decaySec  | [20..23] rippleHz   | [24..27] rippleDepth
[28..31] leftTriggerResistance | [32..35] rightTriggerResistance
[36..39] triggerStartPos       | [40..43] priority

struct engine::input::HapticOutput  (sizeof = 24 B, 6 contiguous floats)
[0..3] lowFreqMotor | [4..7] highFreqMotor | [8..11] leftTriggerResistance
[12..15] leftTriggerStartPos | [16..19] rightTriggerResistance | [20..23] rightTriggerStartPos

Complete Embedded Footprint (0 Heap Allocations):
  InputActionSystem   = 40,664 B (39.71 KiB):
    profile           = 29,060 B (16 InputContext x 1,816 B + 4 B count)
    triggerStates     =  9,216 B (16 x 48 x 12 B TriggerState)
    actions           =    768 B (64 x 12 B ActionOutput)
    axes2D            =     64 B (8 x 8 B V2)
    actionBuffer      =  1,536 B (64 x 24 B BufferedSlot)
    clockSec + serial =     16 B (+ 4 B alignment)
  HapticsSynthesizer  =    856 B (16 x 52 B Channel + 24 B lastOutput)
```

### 8.4 `ConsumedInputMask` (40 B), `Axis2DBinding` (32 B), `BufferedSlot` (24 B) & `InputContext` (1,816 B)

```text
struct engine::input::ConsumedInputMask  (sizeof = 40 B, alignof = 8 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field & Semantics                                             |
+---------------+---------------------------------------------------------------+
|   0 ..  31    | keys[4]        : uint64_t[4] (256-bit consumed keyboard mask) |
|  32           | mouseButtons   : uint8_t     (bits 0..7)                      |
|  33           | [padding 1 B]                                                 |
|  34 ..  35    | gamepadButtons : uint16_t    (bits 0..15)                     |
|  36 ..  39    | leftTrigger(36), rightTrigger(37), leftStick(38), rightStick  |
+---------------+---------------------------------------------------------------+

struct engine::input::Axis2DBinding  (sizeof = 32 B, alignof = 4 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field & Semantics                                             |
+---------------+---------------------------------------------------------------+
|   0 ..   1    | axisId         : uint16_t (0..7)                              |
|   2 ..   3    | useLeftStick(2), useRightStick(3)                             |
|   4 ..   7    | keyPosX(4), keyNegX(5), keyPosY(6), keyNegY(7)                |
|   8 ..  27    | stickConfig    : StickConfig (20 B: deadZone, curve, 2B pad,  |
|               |                  innerDZ, outerDZ, exponent, sensitivity)     |
|  28           | active         : bool (+ 3 B tail padding 29..31)             |
+---------------+---------------------------------------------------------------+

struct engine::input::InputActionSystem::BufferedSlot  (sizeof = 24 B, alignof = 8 B)
+---------+---------+---------+---------+---------+-------------------+-------------------+
| Byte 0  | Byte 1  | 2 .. 3  | Byte 4  | 5 .. 7  | Bytes 8 .. 15     | Bytes 16 .. 23    |
| active  | pad(1B) | actionId| priority| pad(3B) | triggeredAtSec(f64)| expiresAtSec(f64)|
+---------+---------+---------+---------+---------+-------------------+-------------------+

struct engine::input::InputContext  (sizeof = 1,816 B, alignof = 4 B)
  [0..19]      id(2), pad(2), priority(4), policy(1), enabled(1), pad(2),
               stackOrder(4), bindingCount(4), axisBindingCount(4) -> 24 B header
  [24..1559]   bindings[48]     : 48 x 32 B = 1,536 B
  [1560..1815] axisBindings[8]  :  8 x 32 B =   256 B
```

---

## 9. Complete API Reference Catalog

### 9.1 Compile-Time Limits & Type Aliases (`InputActionSystem.hpp:39-51`)

| Symbol | Type / Value | Purpose |
|---|---|---|
| `kMaxActions` | `uint32_t = 64` | Maximum discrete logical actions (maps 1-to-1 to `uint64_t legalActionMask`) |
| `kMaxAxes2D` | `uint32_t = 8` | Maximum continuous 2D analog/keyboard axes |
| `kMaxContexts` | `uint32_t = 16` | Maximum contexts in an `InputBindingProfile` |
| `kMaxBindingsPerContext` | `uint32_t = 48` | Maximum `ActionBinding` entries per context |
| `kMaxHapticChannels` | `uint32_t = 16` | Maximum simultaneous polyphonic haptic envelopes |
| `kInputTwoPi` | `float = 6.2831853f` | $2\pi$ constant for harmonic haptic ripple oscillator |
| `ActionId`, `Axis2DId`, `ContextId` | `uint16_t` | Compact integer IDs (`kInvalidAction = UINT16_MAX`) |

### 9.2 Enumerations (`InputActionSystem.hpp:52-433`)

| Enum | Values |
|---|---|
| `StandardContext` | `Gameplay = 0`, `CombatLockOn = 1`, `Climb = 2`, `Dialogue = 3`, `Menu = 4` |
| `KeyCode` (`uint8_t`, USB HID Usage IDs) | `None(0)`, `A(4)`, `B(5)`, `C(6)`, `D(7)`, `E(8)`, `F(9)`, `G(10)`, `Q(20)`, `R(21)`, `S(22)`, `W(26)`, `Digit1..4(30..33)`, `Enter(40)`, `Escape(41)`, `Tab(43)`, `Space(44)`, `Right(79)`, `Left(80)`, `Down(81)`, `Up(82)`, `LeftCtrl(224)`, `LeftShift(225)`, `LeftAlt(226)` *(raw `keyBits[4]` supports all 256 codes `0..255`)* |
| `MouseButton` (`uint8_t`) | `Left = 0`, `Right = 1`, `Middle = 2`, `X1 = 3`, `X2 = 4` |
| `GamepadButton` (`uint8_t`) | `South(0)`, `East(1)`, `West(2)`, `North(3)`, `LeftBumper(4)`, `RightBumper(5)`, `LeftStickClick(6)`, `RightStickClick(7)`, `DPadUp(8)`, `DPadDown(9)`, `DPadLeft(10)`, `DPadRight(11)`, `Start(12)`, `Select(13)` |
| `DeadZoneMode` (`uint8_t`) | `Axial = 0`, `Radial = 1`, `ScaledRadial = 2` |
| `ResponseCurve` (`uint8_t`) | `Linear = 0`, `Quadratic = 1`, `Cubic = 2`, `Exponential = 3` |
| `SourceKind` (`uint8_t`) | `None = 0`, `Key = 1`, `MouseBtn = 2`, `GamepadBtn = 3`, `LeftTrigger = 4`, `RightTrigger = 5` |
| `TriggerKind` (`uint8_t`) | `Pressed(0)`, `Released(1)`, `Down(2)`, `Hold(3)`, `Tap(4)`, `DoubleTap(5)`, `Chord(6)` |
| `ContextPolicy` (`uint8_t`) | `Passthrough = 0`, `ConsumeBoundInputs = 1`, `BlockAllLower = 2` |

#### USB HID `KeyCode` Bit-Slot Mapping (`keyBits[code >> 6]` & `1ull << (code & 63)`)

| `KeyCode` Enum | Decimal | Hex | `keyBits` Word (`code >> 6`) | Bit Position (`code & 63`) | Typical Role |
|---|---|---|---|---|---|
| `A` / `B` / `C` / `D` | `4..7` | `0x04..0x07` | `keyBits[0]` | `4..7` | Strafe Left (`A`), Right (`D`), Crouch (`C`) |
| `E` / `F` / `G` | `8..10` | `0x08..0x0A` | `keyBits[0]` | `8..10` | Vault / Interact (`E`), Use (`F`) |
| `Q` / `R` / `S` / `W` | `20, 21, 22, 26` | `0x14..0x1A` | `keyBits[0]` | `20, 21, 22, 26` | Move Forward (`W`), Back (`S`), Lock/Item (`Q`/`R`) |
| `Digit1` .. `Digit4` | `30..33` | `0x1E..0x21` | `keyBits[0]` | `30..33` | Equipment / stance quick-slots |
| `Enter` / `Escape` / `Tab` / `Space` | `40, 41, 43, 44` | `0x28..0x2C` | `keyBits[0]` | `40, 41, 43, 44` | Confirm, Pause, Inventory, Jump/Dodge |
| `Right` / `Left` / `Down` / `Up` | `79..82` | `0x4F..0x52` | `keyBits[1]` | `15..18` | Menu navigation / camera nudges |
| `LeftCtrl` / `LeftShift` / `LeftAlt` | `224..226` | `0xE0..0xE2` | `keyBits[3]` | `32..34` | Crouch hold, Sprint/Dash, Slow Walk |

> **Key Bitset Indexing Invariant:** `setKey()` and `keyDown()` index `keyBits[code >> 6]` (4 words × 64 bits = 256 keys). Any valid USB HID Keyboard/Keypad Page `0x07` usage ID (`0..255`) can be cast via `static_cast<KeyCode>(hidUsageId)` without modifying the header.

### 9.3 Core Methods & Free Functions

| Type / Scope | Signature | `noexcept` / Alloc | Behavior |
|---|---|---|---|
| Free fn | `V2 processStick2D(V2 raw, const StickConfig& cfg) noexcept` | `noexcept`, 0 alloc | Applies deadzone + curve + sensitivity to 2D stick |
| Free fn | `float processTrigger1D(float raw01, float inner = 0.05f, float outer = 0.98f) noexcept` | `noexcept`, 0 alloc | Rescales raw `[0..1]` trigger into deadzoned `[0..1]` |
| `InputSource` | `key(KeyCode)`, `mouse(MouseButton)`, `gamepad(GamepadButton)`, `leftTrigger(thresh = 0.45f)`, `rightTrigger(thresh = 0.45f)`, `valid()` | `constexpr noexcept` | Factory constructors for physical sources |
| `InputContext` | `addBinding(const ActionBinding&)`, `rebindAction(ActionId, InputSource, InputSource = {})`, `addAxisBinding(const Axis2DBinding&)` | `noexcept`, 0 alloc | Returns `false` if capacity full or ID out of range |
| `InputBindingProfile` | `addContext(ContextId, int32_t prio, ContextPolicy)`, `findContext(ContextId)`, `rebind(ContextId, ActionId, InputSource, InputSource = {})` | `noexcept`, 0 alloc | `addContext` updates existing context if `id` already registered |
| `InputActionSystem` | `setProfile(const InputBindingProfile&)` | `noexcept`, 0 alloc | Copies profile and resets all `triggerStates` + `actionBuffer` |
| `InputActionSystem` | `pushContext(ContextId)`, `popContext(ContextId)`, `isContextActive(ContextId)` | `noexcept`, 0 alloc | Enables/disables context; `pushContext` stamps `stackOrder = nextStackSerial++` |
| `InputActionSystem` | `update(const RawInputSnapshot& raw, float dtSec)` | `noexcept`, 0 alloc | Evaluates full priority stack, chords, triggers, axes, buffer expiry |
| `InputActionSystem` | `action(ActionId)`, `axis2D(Axis2DId)`, `nowSec()` | `noexcept`, 0 alloc | O(1) bounds-safe read of resolved frame outputs |
| `InputActionSystem` | `hasBuffered(ActionId)`, `tryConsumeBuffered(ActionId, bool canExecuteNow)`, `consumeHighestPriorityBuffered(uint64_t legalActionMask)` | `noexcept`, 0 alloc | Combat action buffer inspection & exact first-legal-frame consumption |
| Free fn | `HapticImpulseDesc hapticsFromCombatImpact(const events::CombatImpactEvent& ev) noexcept` | `noexcept`, 0 alloc | Maps steel parry vs kinetic hit into dual-motor + trigger waveform |
| Free fn | `HapticImpulseDesc hapticsFromDestruction(float fractureWorkJ, float distanceM) noexcept` | `noexcept`, 0 alloc | Inverse-square distance-attenuated fracture tremor waveform |
| `HapticsSynthesizer` | `clear()`, `activeChannelCount()`, `trigger(const HapticImpulseDesc&)`, `update(float dtSec)`, `output()` | `noexcept`, 0 alloc | 16-channel polyphonic AHD + ripple synthesizer |

---

## 10. Mirrored JSON Configuration Schema & Override Recipes

`InputActionSystemConfig::fromConfig()` (`InputActionSystem.hpp:147-198`) strictly validates `Engine/Config/Input/input_action_system_config.json` (registry key `"Input/InputActionSystem"`).

### 10.1 Complete Configuration Schema Table

| JSON Key | C++ Field (`InputActionSystemConfig`) | Type | Default | Valid Range / Enum |
|---|---|---|---|---|
| `schema_version` | — | `uint32` | `1` | `== 1` |
| `default_stick.dead_zone_mode` | `defaultStick.deadZone` | `string` | `"scaled_radial"` | `"axial"`, `"radial"`, `"scaled_radial"` |
| `default_stick.response_curve` | `defaultStick.curve` | `string` | `"cubic"` | `"linear"`, `"quadratic"`, `"cubic"`, `"exponential"` |
| `default_stick.inner_dead_zone` | `defaultStick.innerDeadZone` | `float` | `0.14` | `[0.0, 0.9]` |
| `default_stick.outer_dead_zone` | `defaultStick.outerDeadZone` | `float` | `0.96` | `[0.1, 1.0]` |
| `default_stick.exponent` | `defaultStick.exponent` | `float` | `2.2` | `[0.1, 8.0]` |
| `default_stick.sensitivity` | `defaultStick.sensitivity` | `float` | `1.0` | `[0.05, 10.0]` |
| `trigger_inner_dead_zone` | `triggerInnerDeadZone` | `float` | `0.05` | `[0.0, 0.9]` |
| `trigger_outer_dead_zone` | `triggerOuterDeadZone` | `float` | `0.98` | `[0.1, 1.0]` |
| `default_analog_threshold` | `defaultAnalogThreshold` | `float` | `0.45` | `[0.05, 0.99]` |
| `combat_energy_norm_j` | `combatEnergyNormJ` | `float` | `180.0` | `[1.0, 100000.0]` |
| `destruction_energy_norm_j` | `destructionEnergyNormJ` | `float` | `900.0` | `[1.0, 1000000.0]` |
| `haptic_soft_mix_gain` | `hapticSoftMixGain` | `float` | `1.35` | `[0.1, 10.0]` |
| `max_haptic_channels` | `maxHapticChannels` | `uint32` | `16` | `[1, 64]` |

### 10.2 Override Presets

#### Tight Competitive Action Preset (Lower Deadzone, Faster Exponential Turn Curve)
```json
{
  "schema_version": 1,
  "default_stick": {
    "dead_zone_mode": "scaled_radial",
    "response_curve": "exponential",
    "inner_dead_zone": 0.08,
    "outer_dead_zone": 0.95,
    "exponent": 1.8,
    "sensitivity": 1.15
  },
  "trigger_inner_dead_zone": 0.03,
  "trigger_outer_dead_zone": 0.92,
  "default_analog_threshold": 0.30,
  "combat_energy_norm_j": 160.0,
  "destruction_energy_norm_j": 850.0,
  "haptic_soft_mix_gain": 1.45,
  "max_haptic_channels": 16
}
```

---

## 11. Production C++20 Engineering Recipes

### 11.1 Recipe 1: Complete Action-Combat + Camera + Menu Context Stack

```cpp
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Core/Config.hpp"

enum GameAction : engine::input::ActionId {
    ActRoll          = 0,
    ActSidestep      = 1,
    ActParry         = 2,
    ActLightAttack   = 3,
    ActHeavyHold     = 4,
    ActSweepChord    = 5,
    ActVaultInteract = 6,
    ActSprintDash    = 7,
    ActToggleLockOn  = 8,
    ActMenuConfirm   = 9,
    ActMenuCancel    = 10,
    ActMenuUp        = 11,
    ActMenuDown      = 12,
    ActMenuLeft      = 13,
    ActMenuRight     = 14,
};

enum GameAxis : engine::input::Axis2DId {
    AxisMove = 0,
    AxisLook = 1,
};

inline engine::input::InputBindingProfile buildNellCombatProfile(
    const engine::input::InputActionSystemConfig& cfg ) {
    using namespace engine::input;
    InputBindingProfile prof{};

    // --- 1. Base Gameplay Context (Priority 100) ---
    auto* game = prof.addContext( ContextId( StandardContext::Gameplay ), 100,
                                  ContextPolicy::ConsumeBoundInputs );
    // Combat buffered actions (150 ms window; Parry P5 > Sweep P4 > Sidestep P3 > Roll P2 > Attack P1)
    game->addBinding( { ActParry, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::LeftBumper ), {}, 0.f, 0.150f, 5u, true } );
    game->addBinding( { ActParry, TriggerKind::Pressed,
                        InputSource::mouse( MouseButton::Right ), {}, 0.f, 0.150f, 5u, true } );
    // Chord (R1 + Triangle) evaluated in Pass 0 -> suppresses standalone LightAttack!
    game->addBinding( { ActSweepChord, TriggerKind::Chord,
                        InputSource::gamepad( GamepadButton::RightBumper ),
                        InputSource::gamepad( GamepadButton::North ), 0.f, 0.150f, 4u, true } );
    game->addBinding( { ActLightAttack, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::North ), {}, 0.f, 0.150f, 1u, true } );
    game->addBinding( { ActLightAttack, TriggerKind::Pressed,
                        InputSource::mouse( MouseButton::Left ), {}, 0.f, 0.150f, 1u, true } );
    game->addBinding( { ActHeavyHold, TriggerKind::Hold,
                        InputSource::gamepad( GamepadButton::West ), {}, 0.28f, 0.120f, 2u, true } );
    game->addBinding( { ActRoll, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::East ), {}, 0.f, 0.150f, 2u, true } );
    game->addBinding( { ActRoll, TriggerKind::Pressed,
                        InputSource::key( KeyCode::Space ), {}, 0.f, 0.150f, 2u, true } );
    game->addBinding( { ActVaultInteract, TriggerKind::Tap,
                        InputSource::key( KeyCode::E ), {}, 0.18f, 0.100f, 2u, true } );
    game->addBinding( { ActSprintDash, TriggerKind::DoubleTap,
                        InputSource::key( KeyCode::LeftShift ), {}, 0.25f, 0.f, 1u, true } );
    game->addBinding( { ActToggleLockOn, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::RightStickClick ), {}, 0.f, 0.f, 1u, true } );

    // Move axis (Left Stick + WASD) using JSON-configured deadzone & curve
    game->addAxisBinding( { AxisMove, true, false,
                            KeyCode::D, KeyCode::A, KeyCode::W, KeyCode::S, cfg.defaultStick, true } );
    // Camera look axis (Right Stick with slightly higher sensitivity)
    StickConfig lookStick = cfg.defaultStick;
    lookStick.sensitivity = 1.35f;
    game->addAxisBinding( { AxisLook, false, true,
                            KeyCode::None, KeyCode::None, KeyCode::None, KeyCode::None, lookStick, true } );

    // --- 2. CombatLockOn Overlay (Priority 300): Overrides East -> Sidestep, leaves WASD/Stick open ---
    auto* lock = prof.addContext( ContextId( StandardContext::CombatLockOn ), 300,
                                  ContextPolicy::ConsumeBoundInputs );
    lock->addBinding( { ActSidestep, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::East ), {}, 0.f, 0.150f, 3u, true } );
    lock->addBinding( { ActSidestep, TriggerKind::Pressed,
                        InputSource::key( KeyCode::Space ), {}, 0.f, 0.150f, 3u, true } );

    // --- 3. Pause / Settings Menu (Priority 1000): BlockAllLower swallows ALL gameplay/camera input ---
    auto* menu = prof.addContext( ContextId( StandardContext::Menu ), 1000,
                                  ContextPolicy::BlockAllLower );
    menu->addBinding( { ActMenuConfirm, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::South ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuConfirm, TriggerKind::Pressed,
                        InputSource::key( KeyCode::Enter ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuCancel, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::East ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuCancel, TriggerKind::Pressed,
                        InputSource::key( KeyCode::Escape ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuUp, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::DPadUp ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuDown, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::DPadDown ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuLeft, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::DPadLeft ), {}, 0.f, 0.f, 1u, true } );
    menu->addBinding( { ActMenuRight, TriggerKind::Pressed,
                        InputSource::gamepad( GamepadButton::DPadRight ), {}, 0.f, 0.f, 1u, true } );

    return prof;
}
```

### 11.2 Recipe 2: Combat Cancel-Window Polling & Priority Resolution (Zero Allocs)

```cpp
// Inside fixed-timestep combat tick (e.g. 60 Hz or 120 Hz):
uint64_t legalMask = 0ull;
if ( combat.canParryNow() )      legalMask |= ( 1ull << ActParry );
if ( combat.canCancelToDodge() ) legalMask |= ( 1ull << ActSidestep ) | ( 1ull << ActRoll );
if ( combat.canChainAttack() )   legalMask |= ( 1ull << ActSweepChord ) | ( 1ull << ActLightAttack ) | ( 1ull << ActHeavyHold );

const engine::input::ActionId chosen = inputSys.consumeHighestPriorityBuffered( legalMask );
switch ( chosen ) {
    case ActParry:       combat.startParry(); break;
    case ActSidestep:    combat.startSidestep( inputSys.axis2D( AxisMove ) ); break;
    case ActRoll:        combat.startRoll( inputSys.axis2D( AxisMove ) ); break;
    case ActSweepChord:  combat.startSweepSlash(); break;
    case ActLightAttack: combat.startLightCut(); break;
    case ActHeavyHold:   combat.startHeavyLunge(); break;
    default: break;
}
```

### 11.3 Recipe 3: Bridging `InputActionSystem` Menu Context to `UiLayoutEngine::moveFocus()`

```cpp
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/UI/UiEngine.hpp"

void driveMenuNavigation( const engine::input::InputActionSystem& input,
                          engine::ui::UiLayoutEngine& ui ) {
    if ( !input.isContextActive( engine::input::ContextId( engine::input::StandardContext::Menu ) ) ) {
        return;
    }
    using engine::ui::FocusDir;
    if ( input.action( ActMenuUp ).triggered )    (void)ui.moveFocus( FocusDir::Up );
    if ( input.action( ActMenuDown ).triggered )  (void)ui.moveFocus( FocusDir::Down );
    if ( input.action( ActMenuLeft ).triggered )  (void)ui.moveFocus( FocusDir::Left );
    if ( input.action( ActMenuRight ).triggered ) (void)ui.moveFocus( FocusDir::Right );
}
```

### 11.4 Recipe 4: Wiring `EventBus` Combat Impacts & Destruction into `HapticsSynthesizer`

```cpp
#include "Engine/Core/EventBus.hpp"
#include "Engine/Input/InputActionSystem.hpp"

void stepHapticsFromEvents( engine::events::EventBus& bus,
                            engine::events::SubscriptionCursor<engine::events::CombatImpactEvent>& combatCursor,
                            engine::input::HapticsSynthesizer& haptics,
                            float dtSec ) {
    // Drain all confirmed combat impacts from the previous tick
    const auto impacts = bus.drain<engine::events::CombatImpactEvent>( combatCursor );
    for ( const auto& env : impacts ) {
        haptics.trigger( engine::input::hapticsFromCombatImpact( env.payload ) );
    }

    // Advance 16-channel AHD + ripple envelopes -> dual-motor + adaptive trigger output
    const engine::input::HapticOutput out = haptics.update( dtSec );

    // Forward out.lowFreqMotor, out.highFreqMotor, out.leftTriggerResistance, out.rightTriggerResistance
    // to CoreHaptics / GCController DualSense actuators in your platform ObjC++ bridge.
    (void)out;
}
```

### 11.5 Recipe 5: Deterministic Replay Recording Loop (`InputActionSystem` + `TimeScrubRing`)

```cpp
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"

inline engine::persistence::QuantizedInputFrame packReplayFrame(
    uint32_t tick, const engine::input::InputActionSystem& input ) noexcept {
    uint32_t mask = 0u;
    for ( uint32_t i = 0; i < 32u; ++i ) {
        if ( input.action( engine::input::ActionId( i ) ).triggered ) {
            mask |= ( 1u << i );
        }
    }
    const auto move = input.axis2D( AxisMove );
    const auto look = input.axis2D( AxisLook );
    return engine::persistence::QuantizedInputFrame::make( tick, mask, move.x, move.y, look.x, look.y );
}
```

### 11.6 Recipe 6: macOS AppKit + `GameController.framework` Platform Bridge (`.mm`)

`Engine/Input/InputActionSystem.hpp` stays 100% OS-agnostic; a thin Objective-C++ bridge translates live macOS `GCExtendedGamepad` / `GCDualSenseGamepad` state and `NSEvent` key/mouse events into the 88-byte `RawInputSnapshot` and drives DualSense adaptive triggers from `HapticOutput`:

```objc
#import <AppKit/AppKit.h>
#import <GameController/GameController.h>
#include "Engine/Input/InputActionSystem.hpp"

inline void pollMacGamepadIntoSnapshot( GCController* ctrl,
                                        engine::input::RawInputSnapshot& raw ) noexcept {
    if ( ctrl == nil || ctrl.extendedGamepad == nil ) return;
    GCExtendedGamepad* gp = ctrl.extendedGamepad;
    using engine::input::GamepadButton;

    raw.setGamepadButton( GamepadButton::South, gp.buttonA.isPressed );
    raw.setGamepadButton( GamepadButton::East,  gp.buttonB.isPressed );
    raw.setGamepadButton( GamepadButton::West,  gp.buttonX.isPressed );
    raw.setGamepadButton( GamepadButton::North, gp.buttonY.isPressed );
    raw.setGamepadButton( GamepadButton::LeftBumper,  gp.leftShoulder.isPressed );
    raw.setGamepadButton( GamepadButton::RightBumper, gp.rightShoulder.isPressed );
    raw.setGamepadButton( GamepadButton::LeftStickClick,  gp.leftThumbstickButton.isPressed );
    raw.setGamepadButton( GamepadButton::RightStickClick, gp.rightThumbstickButton.isPressed );
    raw.setGamepadButton( GamepadButton::DPadUp,    gp.dpad.up.isPressed );
    raw.setGamepadButton( GamepadButton::DPadDown,  gp.dpad.down.isPressed );
    raw.setGamepadButton( GamepadButton::DPadLeft,  gp.dpad.left.isPressed );
    raw.setGamepadButton( GamepadButton::DPadRight, gp.dpad.right.isPressed );
    raw.setGamepadButton( GamepadButton::Start,  gp.buttonMenu.isPressed );
    raw.setGamepadButton( GamepadButton::Select, gp.buttonOptions.isPressed );

    raw.leftStickRaw    = engine::core::V2{ gp.leftThumbstick.xAxis.value,  gp.leftThumbstick.yAxis.value };
    raw.rightStickRaw   = engine::core::V2{ gp.rightThumbstick.xAxis.value, gp.rightThumbstick.yAxis.value };
    raw.leftTriggerRaw  = gp.leftTrigger.value;
    raw.rightTriggerRaw = gp.rightTrigger.value;
}

inline void applyHapticOutputToDualSense( GCController* ctrl,
                                          const engine::input::HapticOutput& out ) {
    if ( ctrl == nil || ![ctrl.extendedGamepad isKindOfClass:[GCDualSenseGamepad class]] ) return;
    GCDualSenseGamepad* ds = (GCDualSenseGamepad*)ctrl.extendedGamepad;
    if ( out.leftTriggerResistance > 0.02f ) {
        [ds.leftTrigger setModeFeedbackWithStartPosition:out.leftTriggerStartPos
                                       resistiveStrength:out.leftTriggerResistance];
    } else {
        [ds.leftTrigger setModeOff];
    }
    if ( out.rightTriggerResistance > 0.02f ) {
        [ds.rightTrigger setModeFeedbackWithStartPosition:out.rightTriggerStartPos
                                        resistiveStrength:out.rightTriggerResistance];
    } else {
        [ds.rightTrigger setModeOff];
    }
}
```

### 11.7 Recipe 7: Packing Resolved Actions for GGPO Rollback NetSync (`DeterministicNetSync.hpp`)

When coupling `InputActionSystem` to `engine::netsync::RollbackSession` (matching the 4-byte `SimInput` pattern verified under 20% bursty packet loss in `tests/ToolingGameplayTier3Test.cpp:740-975`), sample `InputActionSystem` strictly **once** per local tick to produce a compact quantized wire packet that feeds the deterministic rollback ring:

```cpp
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Gameplay/DeterministicNetSync.hpp"
#include <algorithm>
#include <cmath>

struct CompactNetInput {
    int8_t moveX = 0;
    int8_t moveY = 0;
    uint8_t combatButtons = 0; // bit0=Parry, bit1=Attack, bit2=Dodge, bit3=Heavy
    uint8_t flags = 0;
    bool operator==( const CompactNetInput& ) const = default;
};
static_assert( sizeof( CompactNetInput ) == 4 );

inline CompactNetInput captureLocalNetInput( const engine::input::InputActionSystem& sys ) noexcept {
    const auto mv = sys.axis2D( AxisMove );
    CompactNetInput out{};
    out.moveX = static_cast<int8_t>( std::clamp( std::lround( mv.x * 127.f ), -127L, 127L ) );
    out.moveY = static_cast<int8_t>( std::clamp( std::lround( mv.y * 127.f ), -127L, 127L ) );
    if ( sys.hasBuffered( ActParry ) || sys.action( ActParry ).triggered )       out.combatButtons |= ( 1u << 0 );
    if ( sys.hasBuffered( ActLightAttack ) || sys.action( ActLightAttack ).triggered ) out.combatButtons |= ( 1u << 1 );
    if ( sys.hasBuffered( ActRoll ) || sys.action( ActSidestep ).triggered )     out.combatButtons |= ( 1u << 2 );
    if ( sys.action( ActHeavyHold ).triggered )                                  out.combatButtons |= ( 1u << 3 );
    return out;
}
```

### 11.8 Recipe 8: Split Tap-vs-Hold & Analog Trigger Dual-Stage Bindings (Zero Conflict)

A classic AAA action-RPG pattern shares **one** physical button across a quick **Tap** (e.g., `East` = Dodge Roll on release `<= 0.18 s`) and a sustained **Hold** (e.g., `East` = Sprint after `0.20 s`), or splits **Right Trigger** into light pressure (`0.35`) vs. full pull (`0.85`). Because `TriggerState` is stored per `(contextIndex, bindingIndex)` slot—not per `ActionId` or `InputSource`—both bindings coexist cleanly in the **same** `InputContext` with zero interference:

```cpp
inline void addTapVsHoldAndDualTriggerBindings( engine::input::InputContext* gameCtx,
                                                const engine::input::InputActionSystemConfig& cfg ) {
    using namespace engine::input;

    // 1. Same physical button (Gamepad East): Tap <= 0.18s -> Dodge Roll; Hold >= 0.20s -> Sprint
    //    No overlap because Tap fires ONLY on falling edge when heldSec <= 0.18s,
    //    whereas Hold fires ONLY while held at heldSec >= 0.20s!
    constexpr ActionId kActDodgeTap  = 20u;
    constexpr ActionId kActSprintHld = 21u;
    gameCtx->addBinding( { kActDodgeTap, TriggerKind::Tap,
                           InputSource::gamepad( GamepadButton::East ), {},
                           0.18f, 0.150f, 3u, true } );
    gameCtx->addBinding( { kActSprintHld, TriggerKind::Hold,
                           InputSource::gamepad( GamepadButton::East ), {},
                           0.20f, 0.0f, 1u, true } );

    // 2. Dual-stage analog trigger (RightTrigger):
    //    Stage 1 (>= defaultAnalogThreshold = 0.45): Ready/Draw stance (Down)
    //    Stage 2 (>= 0.88): Heavy Strike commitment (Pressed + 120 ms buffer)
    constexpr ActionId kActDrawStance  = 22u;
    constexpr ActionId kActFullTrigger = 23u;
    gameCtx->addBinding( { kActDrawStance, TriggerKind::Down,
                           InputSource::rightTrigger( cfg.defaultAnalogThreshold ), {},
                           0.f, 0.f, 1u, true } );
    gameCtx->addBinding( { kActFullTrigger, TriggerKind::Pressed,
                           InputSource::rightTrigger( 0.88f ), {},
                           0.f, 0.120f, 4u, true } );

    // 3. Extending beyond the 26 named KeyCode enums using arbitrary USB HID usage codes (0..255):
    //    RawInputSnapshot::keyBits[4] stores a full 256-bit mask (codes 0..255).
    //    Example: USB HID Usage 0x0E ('K' = 14) or 0x3A (F1 = 58):
    constexpr KeyCode kKeyF1 = static_cast<KeyCode>( 58u );
    constexpr ActionId kActDebugOverlay = 24u;
    gameCtx->addBinding( { kActDebugOverlay, TriggerKind::Pressed,
                           InputSource::key( kKeyF1 ), {}, 0.f, 0.f, 1u, true } );
}
```

### 11.9 Active-Device Detection (Seamless Keyboard/Mouse vs. Gamepad Glyph Prompts)

To swap HUD button prompts (`[E]` vs. `[Square]`) automatically without touching `InputActionSystem`, inspect `RawInputSnapshot` before `update()`:

```cpp
enum class ActivePromptDevice : uint8_t { KeyboardMouse, Gamepad };

inline ActivePromptDevice detectActiveDevice( const engine::input::RawInputSnapshot& raw,
                                              ActivePromptDevice prev ) noexcept {
    const bool anyPadBtn = ( raw.gamepadButtons != 0u ) ||
                           ( raw.leftTriggerRaw > 0.15f ) || ( raw.rightTriggerRaw > 0.15f ) ||
                           ( simd_length_squared( raw.leftStickRaw ) > 0.06f ) ||
                           ( simd_length_squared( raw.rightStickRaw ) > 0.06f );
    if ( anyPadBtn ) return ActivePromptDevice::Gamepad;

    const bool anyKey = ( raw.keyBits[0] | raw.keyBits[1] | raw.keyBits[2] | raw.keyBits[3] ) != 0ull;
    const bool anyMouse = ( raw.mouseButtons != 0u ) || ( simd_length_squared( raw.mouseDeltaPx ) > 4.0f );
    if ( anyKey || anyMouse ) return ActivePromptDevice::KeyboardMouse;

    return prev;
}
```

### 11.10 Recipe 9: Validating `InputActionSystemConfig` & Negative-Control Rejection

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include <cassert>

void verifyInputConfigContract( engine::core::ConfigRegistry& registry ) {
    // 1. Verified default schema load from Engine/Config/Input/input_action_system_config.json
    auto defRes = engine::input::InputActionSystemConfig::loadDefaultConfig( registry );
    assert( defRes );
    const auto& cfg = *defRes.value();
    assert( cfg.defaultStick.deadZone == engine::input::DeadZoneMode::ScaledRadial );
    assert( cfg.defaultStick.curve == engine::input::ResponseCurve::Cubic );
    assert( cfg.maxHapticChannels == engine::input::kMaxHapticChannels );

    // 2. Apply config parameters to profile builders & trigger processing
    const float cookedTrigger = engine::input::processTrigger1D(
        0.50f, cfg.triggerInnerDeadZone, cfg.triggerOuterDeadZone );
    assert( cookedTrigger > 0.45f && cookedTrigger < 0.55f );

    // 3. Negative control: unknown dead_zone_mode string MUST fail with RangeViolation
    engine::core::ConfigObject badObj{}; // e.g., dead_zone_mode = "square_grid"
    auto badRes = engine::input::InputActionSystemConfig::fromConfig( badObj, "bad_input.json" );
    assert( !badRes );
}
```

### 11.11 Recipe 10: Deterministic `QuantizedInputFrame` Replay & Rollback Harness

Mirrors `Engine/Persistence/SaveReplaySystem.hpp` (`QuantizedInputFrame`, `TimeScrubRing`) coupled to `InputActionSystem`:

```cpp
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"
#include <array>
#include <cassert>

// Quantizes cooked InputActionSystem outputs into a 16-byte deterministic replay record
// suitable for TimeScrubRing instant-replay or GGPO-style RollbackSession verification.
engine::persistence::QuantizedInputFrame captureDeterministicInputTick(
    uint64_t tick,
    const engine::input::InputActionSystem& inputSys,
    const engine::input::RawInputSnapshot& raw,
    const engine::input::InputActionSystemConfig& cfg ) noexcept {
    using namespace engine::persistence;
    QuantizedInputFrame q{};
    q.tick = tick;

    // Pack cooked move & look axes into int16_t [-32767, +32767]
    const simd_float2 move = inputSys.axis2D( 0u ); // AxisMove
    const simd_float2 look = inputSys.axis2D( 1u ); // AxisLook
    auto q16 = []( float v ) noexcept -> int16_t {
        const float c = std::clamp( v, -1.0f, 1.0f );
        return static_cast<int16_t>( std::lround( c * 32767.0f ) );
    };
    q.moveX = q16( move.x );
    q.moveY = q16( move.y );
    q.lookX = q16( look.x );
    q.lookY = q16( look.y );

    // Pack deadzoned L2/R2 analog triggers into uint8_t [0..255]
    const float lt = engine::input::processTrigger1D(
        raw.leftTriggerRaw, cfg.triggerInnerDeadZone, cfg.triggerOuterDeadZone );
    const float rt = engine::input::processTrigger1D(
        raw.rightTriggerRaw, cfg.triggerInnerDeadZone, cfg.triggerOuterDeadZone );
    q.leftTrigger = static_cast<uint8_t>( std::clamp( lt * 255.0f, 0.0f, 255.0f ) );
    q.rightTrigger = static_cast<uint8_t>( std::clamp( rt * 255.0f, 0.0f, 255.0f ) );

    // Pack high-frequency combat action bits (bitmask over first 16 ActionIds)
    uint16_t mask = 0u;
    for ( uint16_t a = 0u; a < 16u; ++a ) {
        if ( inputSys.isDown( a ) ) mask |= static_cast<uint16_t>( 1u << a );
    }
    q.actionBits = mask;
    return q;
}
```

### 11.12 Verification Gate Matrix

| Test Suite | Target Function / Lines | Verified Invariants |
|---|---|---|
| `tests/RuntimeTier1Test.cpp` | `testInputActionSystemAndHaptics()` (`905–1163`) | `ScaledRadial`+`Cubic` exact `0.125` midpoint, `Axial`+`Linear` exact `0.50`, 3-tier priority context stack (`Menu` > `CombatLockOn` > `Gameplay`), `ConsumeBoundInputs` vs `BlockAllLower`, live `rebind()`, `Hold(0.30s)` single-fire, `Tap(0.18s)` release-fire, `DoubleTap(0.25s)`, `Chord` Pass-0 suppression of standalone button, 150 ms `tryConsumeBuffered()` exact first-legal-frame firing & 180 ms expiry negative control, `hapticsFromCombatImpact()` parry high>low + L2 resistance, 1,000 combined ticks under `ScopedNoAlloc` (`0` heap allocs). |
| `tests/EngineMemoryAuditTest.mm` | `auditGameplayInputCameraNet()` (`1557–1605`) | Measures live C++ heap + `sizeof(InputActionSystem) + sizeof(HapticsSynthesizer)` inside the Runtime bundle against UE 5.9 `20.0 MiB` ceiling. |
| `tests/ConfigSystemTest.cpp` | Schema load + strict override checks | Validates `Engine/Config/Input/input_action_system_config.json` via `InputActionSystemConfig::loadDefaultConfig()`. |

---

## 12. Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9

### 12.1 Memory Footprint Breakdown & Comparison vs. UE 5.9 (`xychart-beta`)

Every byte is accounted for with zero dynamic allocations (`tests/RuntimeTier1Test.cpp:1152-1158`, `tests/EngineMemoryAuditTest.mm:1557-1605`):

| Subsystem / Object | OrraMetal Footprint | Allocation Site | UE 5.9 Equivalent Baseline |
|---|---|---|---|
| `InputActionSystem` (16 contexts, 768 bindings, 64 actions, 64 buffers) | **`40,664 B` (`39.71 KiB`)** | Inline / Static (`0 B` heap) | `UEnhancedInputLocalPlayerSubsystem` + `UInputMappingContext` + `UInputAction` + Trigger/Modifier UObjects (`~4–6 MiB` inside the `20 MiB` Runtime bundle) |
| `HapticsSynthesizer` (16 polyphonic AHD+ripple channels) | **`856 B` (`0.84 KiB`)** | Inline / Static (`0 B` heap) | `UForceFeedbackComponent` + `UForceFeedbackEffect` curves + `FActiveForceFeedbackEffect` heap arrays |
| `RawInputSnapshot` (per-frame raw capture) | **`88 B`** | Stack / Ring | `FKeyState` map (`TMap<FKey, FKeyState>`, dynamically allocated nodes) |
| `QuantizedInputFrame` (per replay tick) | **`16 B`** | `TimeScrubRing` pre-alloc | `FReplayExternalData` / `UDemoNetDriver` (`16 MiB` ring) |
| **Combined Input + Haptics Total** | **`41,520 B` (`40.55 KiB`, `0 B` heap)** | **Zero hot allocations** | **~100×+ smaller than UE 5.9 Enhanced Input + Force Feedback!** |

```mermaid
xychart-beta
    title "Input + Haptics CPU Footprint vs UE 5.9 Enhanced Input (KiB, Log-Scale Intuition)"
    x-axis ["Orra InputSys", "Orra Haptics", "Orra Total", "UE5.9 EnhancedInput (Est)"]
    y-axis "CPU RAM (KiB)" 0 --> 4200
    bar [39.7, 0.84, 40.55, 4096]
```

### 12.2 Apple M5 Max Runtime Latency Characteristics

- **`InputActionSystem::update()`:** For a realistic 3-context stack (e.g., `Gameplay` + `CombatLockOn` + `Menu` = ~25 active bindings + 2 axes), the entire update loop runs in **`< 1.5 us`** on an M5 Max Performance/Super core, with the active `InputContext` slice and `triggerStates` residing completely in the 64–128 KiB L1D cache.
- **`HapticsSynthesizer::update()`:** 16 channels × 1 `exp()` + optional `sin()` executes in **`< 0.4 us`**.
- **Zero-Allocation Gate:** `tests/RuntimeTier1Test.cpp:1150-1159` executes 1,000 consecutive ticks of combined `InputActionSystem::update()` + `HapticsSynthesizer::update()` under `ScopedNoAlloc` and asserts **exact `0` allocations**.

### 12.3 Multi-Rate `SystemScheduler` Tick Alignment & Latency Budget

In a 120 Hz simulation / 60 Hz presentation engine (like Saint Orra's `FrameStats` contract in `Game/Runtime/FrameStats.hpp:22`), aligning `InputActionSystem` and `HapticsSynthesizer` across `SystemScheduler` domains avoids both missed 1-frame triggers and haptic aliasing:

```mermaid
flowchart LR
    OS["OS Event Poll\n(120 Hz / VSync)"] --> Snap["RawInputSnapshot\n(88 B Atomic Copy)"]
    Snap --> InputStep["InputActionSystem::update()\n@ 120 Hz (dt = 8.333 ms)\n1-frame edge = 8.33 ms"]
    InputStep --> Combat["Combat + Locomotion\n@ 120 Hz\nconsumeHighestPriorityBuffered()"]
    InputStep --> CamUI["CameraDirector & UiLayoutEngine\n@ 60 Hz Render Rate"]
    Combat --> Bus["EventBus\nCombatImpactEvent +\nDestruction Fracture"]
    Bus --> Hap["HapticsSynthesizer::update()\nDomain::AudioHaptics\n(120-240 Hz smooth 4 ms attack!)"]
    Hap --> Driver["CoreHaptics / DualSense\nDual-Motor + L2/R2 Triggers"]
```

- **Why 120 Hz Input + `AudioHaptics` Matters:** A steel parry haptic (`hapticsFromCombatImpact()`, `attackSec = 0.004 s` = 4 ms, `rippleHz = 140 Hz`) has a Nyquist period of `3.57 ms`. Stepping `HapticsSynthesizer` at 120–240 Hz (or at the `AudioHaptics` scheduler cadence) resolves the crisp 4 ms transient rise without smearing it across a 16.67 ms 60 Hz render frame!
- **Mouse Delta Zeroing Contract:** Unlike held key/button states (`keyBits`, `gamepadButtons`), `RawInputSnapshot::mouseDeltaPx` and `mouseWheel` are **per-tick deltas**—the OS bridge must accumulate deltas between ticks and reset them to `{0, 0}` / `0.0f` immediately after copying the snapshot to the simulation thread so a single mouse flick is never double-counted across multiple 120 Hz sub-steps.

---

## 13. Concurrency Contract, Verified Code Nuances & Troubleshooting Playbook

### 13.1 Threading & Determinism Contract

- **Simulation Thread Ownership:** `InputActionSystem` and `HapticsSynthesizer` contain no mutexes or atomics. Populate `RawInputSnapshot` on the OS/event thread into a lock-free double-buffer (or snapshot copy at frame boundary), then run `update()`, action queries, and buffer consumption exclusively on the fixed-timestep simulation thread.
- **Fixed-Timestep Determinism:** Always pass a fixed simulation `dtSec` (e.g., `1.f / 60.f` or `1.f / 120.f`) rather than jittery wall-clock frame delta when deterministic replay or fighting-game frame-exact cancel windows are required.

### 13.2 Verified Code Nuances & Implementation Discrepancies

Direct audit of `Engine/Input/InputActionSystem.hpp` against `Engine/Config/Input/input_action_system_config.json` surfaces six crucial details engineers must understand:

1. **`InputActionSystemConfig` Is Not Consumed Directly by `InputActionSystem` or `HapticsSynthesizer` Constructors:** `InputActionSystemConfig::fromConfig()` parses `default_stick`, `trigger_inner_dead_zone`, `trigger_outer_dead_zone`, `default_analog_threshold`, `combat_energy_norm_j`, `destruction_energy_norm_j`, `haptic_soft_mix_gain`, and `max_haptic_channels`. However:
   - `InputActionSystem` and `HapticsSynthesizer` currently take no config constructor (`HapticsSynthesizer` uses compile-time `kMaxHapticChannels = 16` and hardcoded soft-mix gain `1.35f` at line 1102).
   - `hapticsFromCombatImpact()` and `hapticsFromDestruction()` hardcode `180.f` J and `900.f` J normalization divisors (lines 953, 985).
   - **Actionable Guidance:** Pass `cfg.defaultStick` into every `Axis2DBinding::stickConfig`, `cfg.defaultAnalogThreshold` into `InputSource::leftTrigger/rightTrigger`, and `cfg.triggerInnerDeadZone/OuterDeadZone` into `processTrigger1D()` when constructing your profile. If a project overrides `combat_energy_norm_j` or `haptic_soft_mix_gain` in JSON, scale the `CombatImpactEvent::energyJ` or `HapticImpulseDesc` peaks accordingly until `applyConfig()` is wired directly into `HapticsSynthesizer`.
2. **Analog Trigger Threshold Bypasses `processTrigger1D()` Inside `evalSource()`:** `InputActionSystem::evalSource()` (lines 581–584) compares `raw.leftTriggerRaw >= src.analogThreshold` directly against the **raw** trigger float and returns `raw.leftTriggerRaw`. If you need deadzoned continuous `[0..1]` trigger pressure (e.g., variable bow draw or throttle), call `processTrigger1D(raw.leftTriggerRaw, cfg.triggerInnerDeadZone, cfg.triggerOuterDeadZone)` directly.
3. **`ConsumeBoundInputs` Consumes Unpressed Bound Sources:** As verified at lines 834–859, any active context with `ContextPolicy::ConsumeBoundInputs` consumes all of its declared `primary`/`secondary` sources, sticks, and cardinal axis keys from lower-priority contexts on every tick, regardless of whether they were pressed.
4. **`popContext()` Preserves Stale `TriggerState`:** `popContext(id)` only sets `ctx->enabled = false` without clearing `triggerStates[ci]`. If a context is disabled while a button is held and re-pushed later while the button is still held, `prevActive` may still be `true` (suppressing a spurious rising edge, which is usually desired—call `setProfile()` if a full trigger reset is needed).
5. **Chord `ActionOutput::value` Reports `v1` Only:** Line 791 sets `out.value = max(out.value, curr ? v1 : 0.f)`. For analog-trigger chords (e.g., `L2 + R2`), `out.value` reflects `primary` (`v1`), not `min(v1, v2)`.
6. **Mouse Wheel & Pointer Coordinates Are Passed Through Only:** `RawInputSnapshot` carries `mousePosPx`, `mouseDeltaPx`, and `mouseWheel`, which are not consumed by `ActionBinding` or `Axis2DBinding`—camera look and UI hover/scroll read `mouseDeltaPx`/`mousePosPx`/`mouseWheel` directly after checking whether a `BlockAllLower` context (`Menu`) is active.

### 13.3 Troubleshooting Playbook

| Symptom | Root Cause | Diagnostic & Verified Fix |
|---|---|---|
| **Pressing `R1 + Triangle` triggers both Special Chord AND standalone Light Attack** | Chord and standalone binding are in *different* contexts with the standalone binding in a higher-priority context, OR `secondary` wasn't set on the `TriggerKind::Chord` binding | Place related chord and standalone bindings in the **same** context (Pass 0 automatically suppresses Pass 1 via `ctxLocalConsumed`), or put the chord in a **higher-priority** `ConsumeBoundInputs` context. |
| **Lower context's `WASD` movement stops working after pushing `CombatLockOn`** | `CombatLockOn` accidentally declared an `Axis2DBinding` with `WASD`/left stick, or used `ContextPolicy::BlockAllLower` instead of `ConsumeBoundInputs` | Verify `CombatLockOn` uses `ContextPolicy::ConsumeBoundInputs` and only binds combat-specific overrides (e.g., `East` $\rightarrow$ `Sidestep`). |
| **Buffered Parry never fires after attack recovery ends** | `bufferWindowSec` left at `0.0f`, OR `legalActionMask` bit was shifted by the wrong `ActionId`, OR `setProfile()` was called mid-combat (wiping `actionBuffer`) | Confirm `bufferWindowSec >= 0.12f` (e.g., `0.150f`), check `sys.hasBuffered(ActParry)` on the frame of press, and verify `(legalMask >> ActParry) & 1ull`. |
| **`Hold` action triggers on every single frame after 0.30 s** | Binding used `TriggerKind::Down` instead of `TriggerKind::Hold`, or raw input flickered `false/true` due to analog trigger jitter near `analogThreshold` | Use `TriggerKind::Hold` (`holdFired` enforces single fire per press) and apply hysteresis or raise `analogThreshold` on noisy analog triggers. |
| **Character drifts slowly at stick rest** | Hardware thumbstick rests at `~0.08–0.12` magnitude while `innerDeadZone` was lowered too far | Raise `default_stick.inner_dead_zone` to `0.14` (default) and use `DeadZoneMode::ScaledRadial`. |
| **Diagonal keyboard movement is $\sqrt{2}\times$ faster than cardinal movement** | Caller bypassed `Axis2DBinding` and summed raw keys manually | Use `Axis2DBinding` (`InputActionSystem.hpp:818-826`), which normalizes diagonal keyboard vectors (`kl > 1.f`) AND clamps the merged stick+keyboard sum to unit length `<= 1.0f`. |
| **Haptics cut out abruptly during heavy multi-enemy clash** | More than 16 concurrent low-decay impulses filled `channels[16]` with higher priority than a new hit | Ensure ambient/footstep haptics use `priority <= 1.0f`, strikes `2.0f`, destruction `2.5f`, and parries `3.0f` so critical parries always win voice stealing (`c.desc.priority < lowestPrio`). |
| **`rebind()` returns `true` but gamepad still fires old button** | Context had two separate `ActionBinding` entries for the same `ActionId` (KB + Gamepad), and `rebindAction()` only updated the first matching slot | Split KB/Mouse and Gamepad into separate contexts or update the specific `ActionBinding` matching the target `SourceKind`. |
