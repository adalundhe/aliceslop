---
name: system-settings
description: "Use when tuning an engine or game system, turning any of the 3,643 presets on or off, authoring sparse overrides under OrraMetal/Game/Overrides, checking strict finite JSON rules, or tracing which layer won with config_explain and presets MCP tools."
---

# Settings, presets and overrides

Every engine tunable lives in a pure Engine-only config file under `OrraMetal/Engine/Config/` (`Engine` files never load `Game/` configs and never carry game symbols). A project never edits Engine defaults directly; it changes individual keys through sparse partial files under `OrraMetal/Game/Overrides/`, and `ConfigRegistry` merges them over the defaults.

## Strict RFC 8259 finite JSON rules

`OrraMetal/Engine/Core/Config.hpp` enforces strict RFC 8259 parsing on every config, preset, and override:

- **Finite numbers only**: `NaN`, `Inf`, `-Inf`, and IEEE-754 double-overflow literals like `1e309` are rejected (`"JSON number is non-finite or overflows IEEE-754 double"`).
- **No comments or trailing commas**: standard JSON only; unknown keys fail `finishStrict()`.
- **Sparse overrides**: include only `schema_version` plus the exact keys being overridden. Check boundaries and mirrors with `python3 -B Tools/check-config-mirror.py --check-boundaries` or `Tools/orra lint`.

## Application order

| Layer | Where | Who writes it |
|---|---|---|
| EngineBase | `OrraMetal/Engine/Config/<Dir>/<module>_config.json` (and `OrraMetal/Game/Config/...` for game-owned modules) | The module's author |
| PresetStack | **3,643 shipped presets** (`325` directory manifests + `3,318` catalog entries across `12` `*.preset_catalog.json` bundles under `OrraMetal/Engine/Presets/`) | The engine |
| Environment & Search Roots | `ORRA_CONFIG_OVERRIDES` directories in order, then registered search roots | The caller |
| GameSparseOverride | `OrraMetal/Game/Overrides/<Engine or Game>/Config/<Dir>/<module>_config.json` | You, or Orra Studio |
| ProgrammaticRuntimeOverride | Runtime patches registered via `setEngineOverrideJson(...)` | The host runtime |

A later layer wins key by key. Nested objects merge. Arrays and scalar values are replaced as a whole. Use the `config_explain` MCP tool (or `Tools/orra explain <module> <key>`) to trace all 6 layers for any leaf key, and the `presets` MCP tool (or `Tools/orra presets` / `presets-and-scene-recipes` skill) to search, diff, and stack-preview across all 3,643 presets.

`search` lists what exists and what is chosen:

```js
async () => spec.presets.filter(p => p.system === 'Physics').map(p => `${p.on ? 'on ' : 'off'} ${p.id}: ${p.summary}`)
async () => spec.project        // { overrides, presetsOn, overrideDirectories }
async () => spec.modules.filter(m => m.config && m.area.startsWith('Engine/Physics')).map(m => m.config)
async () => spec.parts.filter(p => p.system === 'Physics').map(p => `${p.area}: ${p.inGame}/${p.modules.length} in the game${p.optIn ? ', opt-in' : ''}`)
```

## Check that it matters here first

Most of the engine's settings belong to systems this game does not run, and changing them changes nothing. Each session writes a receipt of the files it read, and the catalog answers from the newest ones:

```js
async () => spec.project.configsRead                                        // every config file the game reads
async () => spec.modules.find(m => m.name === 'SpatialAudioEngine').settingsRead
async () => spec.presets.filter(p => p.filesRead > 0).length               // presets with any effect here
async () => spec.project.overlaps                                           // values two active presets disagree on
```

- A preset with `refused` stops the game from starting. Do not turn it on.
- Some settings are accepted only at their compiled value. Their reader has a small check called with a comparison and the key, such as `compiled( cfg.crownSide == ::orra::CrownSide, "crown_side" )`. Change the constant in the source instead.
- An override for a config the game does not load is never opened, so a mistake in it is silent until something loads it.

## Change one value for this project

The `settings` tool does this and refuses what the engine would: a value outside its limits, a word its reader does not know, a key fixed in the source, a preset that stops the launch.

```
settings {}                                                                        what is on, changed and in conflict
settings { module: "InputActionSystem" }                                           every key, its limits and where its value comes from
settings { module: "InputActionSystem", key: "default_stick.exponent", value: 2 }  change one
settings { module: "InputActionSystem", key: "default_stick.exponent", reset: true }
settings { presets: ["…", "…"] }                                                   replace the whole ordered stack
```

By hand, write a partial file that holds only the keys you change, plus `schema_version` copied from the default file. To change `velocity_iterations` in `OrraMetal/Engine/Config/Physics/Rigid/parallel_solver_config.json`, create `OrraMetal/Game/Overrides/Engine/Config/Physics/Rigid/parallel_solver_config.json`.

```json
{
  "schema_version": 1,
  "velocity_iterations": 12
}
```

The limits on a key are in the module's own reader, the `require…( "key", least, most )` calls in its `fromConfig`. A value outside them makes the config fail to load, so read them first. Delete the key, and the file once it is empty, to go back to the default.

## Turn a preset on or off

Read `OrraMetal/Game/Config/Runtime/studio_profiles_config.json` and the current project selection before editing. Write the ordered selection in `OrraMetal/Game/Overrides/Game/Config/Runtime/studio_profiles_config.json`. A selection replaces the entire list, so retain every ID that should stay on.

```json
{
  "schema_version": 1,
  "presets": [
    "Subsystems/Rigging/HeroAnatomical_12Weights_400Bones",
    "Subsystems/Rigging/FacialCloseUp_96AU_FACS",
    "Subsystems/Render/Frontier2030_NeuralAndGlints"
  ]
}
```

Later IDs win. A manifest's recommended layer is guidance only. Use an explicit empty array to turn off all presets. Remove the project selection to restore the authored order. The library sets the stack limit. Check `spec.presets[i].changes` for the modules a preset affects.

## Launch and verify

Studio, MCP and the direct Metal launcher all use `projectRegistry`. Keep the caller's session environment intact. Launch again to apply edits. Each session keeps the same settings throughout play, capture and replay.

```js
async () => orra.config.check({ scope: 'loaded' })     // reads the files on disk as a new launch would
async () => orra.config.sources({ limit: 40 })         // each loaded module and the files behind it, in order
async () => orra.config.status({ keys: ['Game/Runtime/FrameStats', 'Game/Runtime/StudioProfiles'] })
```

`config.check` is worth calling before every relaunch. `problems` would stop the launch, each with its file, line and key. `changed` names the modules a relaunch would read differently from this session.

1. Inspect `spec.project.presetsOn` for the project selection in order. Directory paths appear in `spec.project.overrideDirectories`. A catalog entry is identified by its preset ID.
2. After launch, compare `presets`, `projectOverrides`, `overrideEnvironment` and `overrideRoots` from `config.status`. Session overrides can change the selection. The running game reports `reloadable: false` and `requiresRelaunch: true`.
3. Confirm the requested key appears in `loaded`, then verify the actual consumer with a changed value, an unchanged control and a rejected invalid input. Registry membership alone cannot establish a change in play or the recording.
