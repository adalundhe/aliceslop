---
name: presets-and-scene-recipes
description: "Use when searching, diffing, stack-previewing, VRAM-budget-checking, or delta-capturing across OrraMetal's 3,643 shipped presets, or authoring declarative SceneRecipes. Covers SceneRecipeDslAndPresetExplorer, Tools/orra presets, Tools/orra-presets.py, and the presets and recipe MCP tools."
---

# Presets and declarative SceneRecipes

OrraMetal ships **3,643 validated presets** (`325` directory manifests + `3,318` catalog entries across `12` `.preset_catalog.json` bundles, covering `195` config modules and `63,222` catalog leaf overrides) organized into 5 stack layers:

| Layer | Purpose | Count |
|---|---|---|
| L1 | Performance / Hardware (`AppleSilicon_M5Max_*`, etc.) | 176 |
| L2 | Genre / Gameplay | 247 |
| L3 | LookDev / Art Direction | 1,562 |
| L4 | Authoring / Studio Workflow | 131 |
| L5 | Subsystem Override (Lenses, Film, Weather, Physics, AI, Rigging, Audio, etc.) | 1,527 |

## C++20 `SceneRecipeDslAndPresetExplorer`

`OrraMetal/Engine/API/SceneRecipeDslAndPresetExplorer.hpp` (config `OrraMetal/Engine/Config/API/scene_recipe_dsl_and_preset_explorer_config.json`, namespace `engine::api`) provides both runtime preset discovery and a declarative `SceneRecipe` composition DSL with zero external dependencies:

- **`PresetExplorer`**: indexes all directory and catalog presets from `PresetLibrary`:
  - `search(...)` — ranked multi-field token + fuzzy subsequence search (`enable_fuzzy_subsequence_match: true`).
  - `diffPresets(presetIdA, presetIdB)` — exact leaf-level JSON diff between any two presets.
  - `previewStack(...)` — simulates an ordered stack and reports every `ShadowedKeyConflict` where a later preset overrides an earlier one.
  - `captureDeltaPreset(...)` — computes the minimal sparse diff between live engine state and base defaults, formatted to pass `Tools/orra-presets.py validate` immediately.
- **`SceneRecipe` / `SceneRecipeBuilder` / `SceneRecipeCompiler`**:
  - Composes `SceneStudioBit` studio masks, ordered preset stacks (`max_presets_per_recipe: 32`), inline overrides, and VRAM ceiling checks (`default_vram_ceiling_mib`, `strict_vram_budget_enforcement: true`).
  - Strict RFC 8259 JSON round-trip (`toJson()` / `fromJson()`) and atomic application via `SceneRecipeCompiler::compile(...)` + `applyToRegistry(...)`.

## CLI: `Tools/orra presets` and `Tools/orra-presets.py`

Use `Tools/orra presets` (unified CLI) or `python3 -B Tools/orra-presets.py` to explore, stack, compose, and validate presets from the terminal without building C++:

```bash
# Library summary across all 3,643 presets
python3 -B Tools/orra-presets.py --stats

# Search and inspect a preset's exact base -> preset leaf diffs
Tools/orra presets search "anamorphic"
python3 -B Tools/orra-presets.py inspect Subsystems/Render/Frontier2030_NeuralAndGlints

# Deep-merge an ordered stack, detect shadowed conflicts, and preview overrides
python3 -B Tools/orra-presets.py stack Performance/AppleSilicon_M5Max_60fps Subsystems/Rigging/FacialCloseUp_96AU_FACS

# Multi-axis recipe explorer (Performance x Genre x Camera x Color x Lighting x World)
python3 -B Tools/orra-presets.py compose --help

# Strictly validate every directory manifest & .preset_catalog.json against Engine/Config/**
python3 -B Tools/orra-presets.py validate
```

## MCP `presets` and `recipe` tools

Use the `presets` and `recipe` MCP tools directly when working through the `orra` server:

- **`presets`**: search by keyword/tag/category/layer, inspect exact leaf diffs, diff two presets side-by-side, preview an ordered stack with conflict detection, or filter by VRAM budget.
- **`recipe`**: validate, compile, VRAM-budget-check, preview effective overrides, or capture a minimal delta preset from a declarative `SceneRecipe`.
- For changing Saint Orra's active project stack (`OrraMetal/Game/Overrides/Game/Config/Runtime/studio_profiles_config.json`), see the `system-settings` skill and the `settings` tool.

## Validation rules

- Never edit defaults under `OrraMetal/Engine/Config/**` directly; author sparse overrides or presets instead.
- Check `filesRead` before adding a preset to Saint Orra: a preset with `filesRead: 0` affects only opt-in modules that the game does not load.
- Run `PresetCatalogScaleTest`, `PresetLibraryTest`, and `SubsystemPresetsValidationTest` after modifying presets or catalogs.
