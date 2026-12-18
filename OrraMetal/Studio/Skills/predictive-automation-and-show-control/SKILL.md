---
name: predictive-automation-and-show-control
description: "Use when driving cross-domain show control, camera/lighting automation, receding-horizon MPC, STL temporal triggers, Tarjan SCC feedback-loop stability, Director Intent macros, DMX/sACN/GrandMA3 cues, or the non-bypassable WCAG 2.3.1 / ITU-R BT.1702 safety governor via UniversalAutomationDirector and PredictiveControlStlConsoleAndIntentAutomation."
---

# Predictive automation and show control

OrraMetal splits live show control across two pure-C++20, zero-steady-state-allocation engines under `OrraMetal/Engine/Core/Automation/`, both available directly or via `CinemaAndAutomationStudio`:

1. **`UniversalAutomationDirector`** (`UniversalAutomationDirector.hpp`, config `Engine/Config/Core/Automation/universal_automation_director_config.json`) — the 4-pillar, 12-domain automation and MasterCue desk.
2. **`PredictiveControlStlConsoleAndIntentAutomation`** (`PredictiveControlStlConsoleAndIntentAutomation.hpp`, config `Engine/Config/Core/Automation/predictive_control_stl_console_and_intent_automation_config.json`) — receding-horizon MPC, Signal Temporal Logic (STL) quantitative triggers, Tarjan SCC loop-stability analysis, console recording modes, MIDI 2.0 / GrandMA3 cue import, and Director Intent macro expansion.

## The 4 pillars of `UniversalAutomationDirector`

| Pillar | Primitives | What it drives |
|---|---|---|
| Location | Spatial volumes, landmarks, track markers | Smooth spatial blends and proximity-driven parameter curves |
| Event / Trigger | Trigger rules, active trigger actions, blast fan-out | Event-driven state jumps (overpressure -> camera trauma, pendulum swing, grid brownout, EM arc, audio SPL, haptics, crowd panic) |
| Temporal | Timeline lanes, keyframes, beat/bar clock, world time-of-day, look-ahead horizon | Beat-locked and wall-clock automation across 12 opt-in domain binding ports |
| Effect | Transfer curves, A/R envelopes, critically-damped springs, 1D Kalman filters, Schmitt hysteresis, sidechain duckers, closed-loop goal seekers | Middle-gray exposure PID, silhouette contrast, human-lag attention auto-focus/auto-key, frame-budget LOD/VRS |

All blend contributions sort deterministically with `orderKey` into pre-allocated pools (`0 B` steady-state heap allocations), support GGPO rollback POD snapshots, `AtomicSaveJournal` deltas, and sandboxed VM proposals with per-frame gas budgets.

## Predictive MPC, STL, and Tarjan SCC stability

Use `PredictiveControlStlConsoleAndIntentAutomation` when simple keyframe blends are not enough:

- **Receding-horizon MPC & minimum-jerk optimizer**: solves finite-horizon smooth trajectories (`default_horizon_steps`, tracking weight `Q`, control weight `R`, jerk weight `J`, terminal weight `P`, velocity/acceleration/jerk clamps) with **lexicographic null-space priority arbitration** across Tiers 0..3 (Tier 0 safety/wall clearance is never violated by lower-tier aesthetic goals).
- **Online STL/CEP quantitative robustness**: evaluates temporal specifications over ring-buffered signal history with signed robustness margins, rising thresholds, falling hysteresis, dwell durations, and cooldowns instead of brittle boolean triggers.
- **Bind-time feedback-loop stability analyzer**: runs iterative **Tarjan strongly connected components (SCC)** plus shifted Perron-Frobenius spectral-radius analysis across the signal-flow DAG. Rejects undamped positive feedback (`reject_undamped_positive_feedback: true`) when loop gain exceeds `max_safe_loop_gain`, or automatically applies algebraic damping / frame-delay mitigation (`damping_target_gain`, `default_delay_frames`).

## Console modes, Director Intent macros, and DMX / sACN / GrandMA3

- **Console automation modes**: `Read`, `Touch` (returns smoothly over `touch_release_return_sec` on release), `Latch`, `Write`, and `Trim` (`trim_max_offset`), followed by iterative Ramer-Douglas-Peucker (`rdp_thinning_epsilon`) keyframe thinning.
- **Director Intent macros**: expand high-level semantic phrases (such as tension, intimacy, dread, reveal) into bounded multi-domain leaf overrides across camera, gaffer, color, audio, and weather without hand-wiring dozens of curves.
- **Show-control protocols**: ingests 32-bit MIDI 2.0 UMP CC messages, imports GrandMA3 XML/JSON cue lists (`max_grand_ma3_cues`), and pairs with `LiveLinkAndVirtualProduction` (`DmxStageProtocol`) for bidirectional Art-Net 4 (`OpDmx 0x5000`) and ANSI E1.31 sACN DMX universes plus authoritative networked master cue ticks.

## Non-bypassable WCAG 2.3.1 / ITU-R BT.1702 safety governor

Both engines enforce a final-stage safety and accessibility governor that **cannot be bypassed** by cues, intents, DMX overrides, or VM scripts:

- **Photosensitive flash limit**: `max_flashes_per_sec <= 3.0` with `flash_luminance_delta_threshold` (default `0.10`).
- **Audio peak limiter**: `max_audio_peak_spl_db` (default `98.0 dB`, hard ceiling `105 dB`).
- **Reduced motion mode**: clamps Dutch roll (`<= 3.0 deg`), FOV warp delta (`<= 0.05`), and camera trauma (`<= 0.15`).
- **Color vision deficiency (CVD) accessibility**: configurable CVD mode and strength.

## Authoring, benching, and testing

- On a stage file, author `show.zone`, `show.landmark`, `show.marker`, `show.rule`, `show.lane`, `show.route`, `show.ducker`, `show.goal`, `show.cue`, `show.safety`, and `show.clock` via the `stage` MCP tool (see `stage-building`).
- Test offline with `UniversalAutomationDirectorTest`, `PredictiveControlStlConsoleAndIntentAutomationTest`, `CameraTrackAutomationTest`, `LightingTrackAndAutomationTest`, and `CinemaAndAutomationStudioTest`.
