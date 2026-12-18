---
name: feature-shader-graph
description: "Use when authoring, composing, linking, or diagnosing modular Metal 3.1 shaders with FeatureShaderGraph, atomic Feature Cartridges, Metal function constants, MTLDynamicLibrary, #line SourceMap remapping, or the shaders MCP tool. Covers pre-compile validation, 8-canary self-tests, and rejecting OSL ShaderNodeScript."
---

# FeatureShaderGraph and modular Metal shaders

`FeatureShaderGraph` (`OrraMetal/Engine/Build/FeatureShaderGraph.h`, config `OrraMetal/Engine/Config/Build/feature_shader_graph_config.json`) composes Metal 3.1 shaders from atomic **Feature Cartridges** (`FeatureCartridgeSpec`) instead of monolithic `#ifdef` ubershaders. A pre-compile linker validates dependencies, exported symbols, buffer/texture/function-constant slots, config keys, POD ABI strides, and required frameworks in under 1 ms before invoking `metal`.

## Atomic Feature Cartridges

Each `FeatureCartridgeSpec` declares its entire contract up front:

| Field | Purpose |
|---|---|
| `featureId`, `sourceFile`, `sourceLine` | Unique cartridge identity and origin for `#line` remapping |
| `shaderSource` | Metal 3.1 source body (pure MSL, no OSL) |
| `exportedSymbols`, `requiredSymbols` | Symbols defined by this cartridge vs. symbols it calls |
| `dependsOnFeatures` | Explicit DAG dependency edges (topologically sorted; cycles rejected) |
| `functionConstants` | Typed `[[function_constant(index)]]` specs (`Bool`, `Int32`, `UInt32`, `Float32`) |
| `bufferBindings`, `textureBindings` | Per-stage slot indices, access modes (`ReadOnly`, `WriteOnly`, `ReadWrite`, `Sample`), expected POD stride bytes |
| `configModulePath`, `requiredConfigKeys` | Engine config module and leaf keys required at bind time |
| `podAbiStructName`, `podAbiSizeBytes` | Host-vs-GPU struct stride assertion |
| `requiredFrameworks`, `physicalFieldBusPorts` | Required Apple frameworks (e.g. `MetalFX`, `MetalPerformanceShadersGraph`) and bus ports |
| `exportAsDynamicLibrary`, `dynamicLibraryDecls` | Emits reusable `MTLDynamicLibrary` + entry-point link source |

## Pre-compile validation (< 1 ms)

Before `xcrun metal` runs, the linker checks every invariant and returns structured `FeatureGraphDiagnosticReport` errors with `fixHint` and `dependentFeatures`:

- **Graph & ODR**: `FSG_DUPLICATE_FEATURE`, `FSG_MISSING_FEATURE`, `FSG_CIRCULAR_DEPENDENCY`, `FSG_MISSING_SYMBOL`, `FSG_DELETED_SYMBOL_BODY`, `FSG_DUPLICATE_SYMBOL_ODR`.
- **Slot collisions**: `FSG_BUFFER_SLOT_COLLISION`, `FSG_TEXTURE_SLOT_COLLISION`, `FSG_FUNCTION_CONSTANT_COLLISION`.
- **Contracts**: `FSG_MISSING_CONFIG_KEY`, `FSG_CONFIG_PARSE_ERROR`, `FSG_ABI_STRIDE_MISMATCH`, `FSG_MISSING_FRAMEWORK`.
- **Tri-mode header hygiene**: `HeaderHygieneKind` catches duplicate sibling helper symbols, C++17 nested `namespace a::b` syntax inside shared MSL headers, unguarded Objective-C inside pure C++ headers, macOS `sigemptyset` macro collisions, and forbidden OSL `ShaderNodeScript` nodes.

Cascaded diagnostics are deduplicated (`deduplicate_cascaded_diagnostics: true`) so one missing root symbol does not spam dozens of secondary errors.

## `#line` SourceMap diagnostic remapping

When `enable_source_map_line_directives` is true, composed Metal source emits `#line` directives and populates a bidirectional `SourceMap`:

- `sourceMap.mapGeneratedLine(genLine)` maps compiler errors in the generated translation unit back to the original cartridge (`featureId`, `originalFile`, `originalLine`).
- `sourceMap.mapOriginalLocation(file, line)` and `sourceMap.mapFeatureLine(featureId, line)` map the other direction for IDE breakpoints and graph highlighting.

## Metal 3.1 `[[function_constant]]` and `MTLDynamicLibrary`

- Toggle shader branches at pipeline specialization time via `FeatureFunctionConstantSpec::makeBool` / `makeInt32` / `makeUInt32` / `makeFloat32` rather than duplicating source files.
- Set `exportAsDynamicLibrary = true` to emit shared `dynamicLibrarySource` linked by entry points (`entryPointLinkSource`), cutting PSO compile time and `.air` churn.
- Every resolved bundle carries a deterministic SHA-256 `bundleActionKey` (`Digest256`) that feeds `OrraDagEngine::buildIncrementalShaderPipeline(...)` and `MTLBinaryArchive` prewarming (`OrraMetal/Engine/Build/ShaderPipeline.hpp`).

## 8-canary self-tests

Run the built-in 8-canary suite whenever changing the linker or shader cartridges. Each canary mutates one invariant and proves the linker catches it before GPU compilation:

1. Missing feature dependency (`FSG_MISSING_FEATURE`)
2. Circular feature dependency (`FSG_CIRCULAR_DEPENDENCY`)
3. Missing required symbol (`FSG_MISSING_SYMBOL`)
4. Deleted symbol body in source (`FSG_DELETED_SYMBOL_BODY`)
5. Duplicate exported symbol ODR (`FSG_DUPLICATE_SYMBOL_ODR`)
6. Buffer / texture / function-constant slot collision (`FSG_*_SLOT_COLLISION`)
7. Missing config key or POD ABI stride mismatch (`FSG_MISSING_CONFIG_KEY` / `FSG_ABI_STRIDE_MISMATCH`)
8. Forbidden OSL `ShaderNodeScript` / tri-mode header hygiene violation (`FSG_HEADER_HYGIENE`)

## Strict OSL rejection and Nell shader checks

- Reject OSL script nodes (`ShaderNodeScript`) everywhere, including inside nested shader node groups. Night and all Blender-sourced materials must use native Blender shader nodes compiled to native Metal (`AliceSlop/Shaders/Private` for UE parity, `OrraMetal` MSL for Metal).
- Never fall back to CPU rendering automatically.
- After any look or shader graph change on Nell, run `Tools/check-nell-shaders-mac.sh` and verify both numerical outputs and rendered Metal pixels.

## MCP `shaders` tool and `orra-dag shaders`

Use the `shaders` MCP tool (and `orra-dag shaders` CLI) to inspect recipes, draft-compile unsaved graphs against their live Metal consumers, and validate cartridges without launching the game:

```bash
# Inspect a project shader recipe without compiling
Saved/OrraMetal/orra-dag shaders --manifest Build/Glass --list
Saved/OrraMetal/orra-dag shaders --manifest Build/Glass --explain MainPass
Saved/OrraMetal/orra-dag shaders --manifest Build/Glass --bindings

# Draft-compile an unsaved graph with its real Metal consumers
Saved/OrraMetal/orra-dag shaders --manifest Build/Glass --draft OrraMetal/Game/Shaders/Draft.metal < draft.metal
```

For node-graph authoring in `OrraMetal/Game/Graphs/`, pair `shaders` with the `graph` MCP tool (`check`, `trace`, `code`, `publish`) and run `OrraMetal/tests/StudioShaderTest.py`.
