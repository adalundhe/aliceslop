---
name: asset-provenance-and-cooking
description: "Use when cooking GPU-ready .orck v2 asset bundles, compressing ASTC/BC7 textures, streaming via MTLIOCommandQueue, auditing 5-stage asset provenance (Blender to Rendered), running omission canaries, or calling the assets MCP tool. Covers NativeGpuAssetCooker, AssetProvenanceLedger, and AssetValidator."
---

# Asset provenance and native GPU cooking

OrraMetal guarantees zero silent drops from DCC authoring to rendered Metal pixels by combining native GPU asset cooking (`NativeGpuAssetCooker`), structural/graph validation (`AssetValidator`), and a 5-stage provenance auditor (`AssetProvenanceLedger`).

## 1. Native GPU asset cooker (`.orck` v2)

`OrraMetal/Engine/Cooker/NativeGpuAssetCooker.hpp` (+ `.h`, `.metal`, namespace `engine::cooker`) builds compact, hardware-ready `.orck` v2 bundles and `.orrapak` streams directly on Apple Silicon:

- **Meshlet DAG**: clusters triangles to `<= 64` vertices and `<= 124` triangles per meshlet with verified bounding spheres (`ClusterLodDag` + `GpuVisibility`).
- **GPU texture compression**: native Metal 3.1 compute encoders for **ASTC CEM=12 RGBA** (Apple Silicon native) and **BC7**, plus `libcompression` / Accelerate packing.
- **Zero-hitch I/O**: aligns cooked chunks for direct `MTLIOCommandQueue` streaming into `MTLHeap` / `MTLBuffer` with IEEE-802.3 CRC32 headers and SHA-256 chunk integrity verification (`NativeCookError::CorruptHeaderCrc`, `CorruptChunkChecksum`, `CorruptChunkHash`).

Cook or bake from the CLI with `orra-dag`:

```bash
Saved/OrraMetal/orra-dag cook --out Saved/OrraMetal/bundle.orck --pak Saved/OrraMetal/bundle.orrapak
Saved/OrraMetal/orra-dag bake --out Saved/OrraMetal/tile.orst --tile 0,0 --lod 0
```

## 2. 5-stage `AssetProvenanceLedger`

`OrraMetal/Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.hpp` (config `OrraMetal/Engine/Config/Persistence/Diagnostics/asset_provenance_and_time_travel_repro_config.json`, namespace `engine::persistence::diagnostics`) tracks every asset slot across all **5 pipeline stages** and **9 channel kinds**:

- **Stages (`PipelineStage`)**: `SourceAuthored` (Blender/Maya) -> `Exported` -> `Imported` -> `BoundLive` -> `FinalRendered`.
- **Channels (`AssetChannelKind`)**: `Bone`, `Blendshape`, `MaterialSlot`, `UvChannel`, `GroomAttribute`, `TextureMap`, `ShaderFeature`, `PhysicsCollider`, `AudioSocket`.
- **4 defect classes (`ProvenanceDefectKind`)**:
  1. `OmittedAtExport` — present in `SourceAuthored`, missing in `Exported`.
  2. `ExportedButUnused` — exported cleanly, never imported into the runtime asset.
  3. `ImportedButUnbound` — imported into memory, never bound to a live component/slot.
  4. `OverriddenDownstream` — bound, then silently clobbered by a later pose, material, or fallback write before `FinalRendered`.

Counts alone never prove a feature survived. The ledger hashes channel content/descriptors per stage and exports human reports or strict RFC 8259 `--format=json` defect payloads.

## 3. `AssetValidator` and omission-canary self-tests

`OrraMetal/Engine/Cooker/AssetValidator.hpp` (config `Engine/Config/Cooker/asset_validator_config.json`) audits meshes, shader graphs, rigs, correctives, grooms, and `.orck` bundles:

- **Meshes**: rejects `NaN`/`Inf`, non-unit normals, zero-area degenerate triangles, inverted winding on closed solids, open/non-manifold edges, unbound material slots, and meshlet bound overflows.
- **Shaders**: strictly rejects OSL `ShaderNodeScript` (`reject_osl_shader_nodes: true`), even inside deeply nested Blender node groups.
- **Rigs, correctives & grooms**: detects parent cycles, zero-length bones, inverted joint limits, unnormalized skin weights, missing RBF corrective targets, and dropped groom strands.
- **Omission canaries**: both `AssetValidator::runOmissionCanarySuite()` (11 C++ canaries), `AssetProvenanceLedger::runOmissionCanarySelfTest()` (`require_omission_canary_pass: true`), and `python3 -B Tools/validate-cooked-assets.py` (18 CLI canaries) deliberately strip one channel at a time to prove the validator catches every omission.

## 4. MCP `assets` tool and tests

Use the `assets` MCP tool to inspect cooked `.orck` manifests, audit 5-stage provenance ledgers, and run omission canaries without launching the game.

Tests: `NativeGpuAssetCookerTest`, `Tools/validate-cooked-assets.py`, `OrraMetal/tests/ProvenanceTest.py`, `OrraMetal/tests/test_dcc_bridges.py`.
