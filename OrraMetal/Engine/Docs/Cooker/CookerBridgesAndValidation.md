# OrraMetal Asset Cooker, DCC Live-Bridges & Automated Integrity Validation

> **Domain Ownership:** `OrraMetal/Engine/Cooker/` (C++20 zero-copy `ORCK` runtime ABI & auditor) + `Tools/` (offline incremental cooker, Blender 4.x+ Live-Bridge, Autodesk Maya Live-Bridge, and automated CI validator).
> **Grounded Sources (Verified Verbatim on Disk):**
> - Runtime ABI & Builder: [AssetCooker.hpp](../../Cooker/AssetCooker.hpp) (834 lines)
> - Runtime Auditor & Canary Harness: [AssetValidator.hpp](../../Cooker/AssetValidator.hpp) (940 lines)
> - Mirrored Engine Configs: [asset_cooker_config.json](../../Config/Cooker/asset_cooker_config.json), [asset_validator_config.json](../../Config/Cooker/asset_validator_config.json)
> - Offline Incremental Cooker & CLI Frontend: [AssetCookerFrontends.hpp](../../Cooker/AssetCookerFrontends.hpp) (`Tools/orra cook`, `Tools/orra validate`, `Tools/orra resources` via [OrraCli.mm](../../CLI/OrraCli.mm))
> - Unified Pure-C++20 DCC Bridge & Thin-Plugin C ABI (Blender 4.x+ & Autodesk Maya): [DccBridgeEngine.hpp](../../Bridge/DccBridgeEngine.hpp), [OrraDccBridgeCapi.cpp](../../Bridge/OrraDccBridgeCapi.cpp) (`Tools/orra bridge`)
> - End-to-End Parity & Round-Trip Native Test Suites: [DccBridgeEngineNativeTest.mm](../../../tests/DccBridgeEngineNativeTest.mm), [NativeCookerAndBuildPackagerTest.mm](../../../tests/NativeCookerAndBuildPackagerTest.mm)

---

## 1. End-to-End Content Architecture & Single-Source-of-Truth Pipeline

OrraMetal enforces a **strictly zero-silent-drop, deterministic, zero-copy content pipeline** from authoring DCCs (Blender 4.x+ and Autodesk Maya) and offline geometry/texture repositories (glTF 2.0, Wavefront OBJ, PNG/PPM/RAW, JSON materials) directly into Apple Silicon GPU-visibility structures (`engine::render::visibility::QueryInstance`) and live hot-reloaded editor/runtime sessions.

Every asset moving through this pipeline satisfies five hard architectural invariants:

1. **Zero-Copy, Zero-Allocation Runtime Open:** `engine::cooker::CookBundleView::open()` maps an 8-byte-aligned memory span (`std::span<const uint8_t>`) in-place with zero heap allocations, verifies the 144-byte `ORCK` v1 header, checks hardware-accelerated IEEE-802.3 CRC32 (byte-exact with Python `zlib.crc32`), validates every section bound, meshlet constraint, mesh AABB, and texture mip slice, and exposes direct `std::span<const T>` views straight into the mapped bytes.
2. **Deterministic UUIDv5 Identity:** Every bundle, mesh, texture, material, and asset derives a stable 128-bit UUIDv5 from the fixed project namespace `ORRA_UUID_NAMESPACE = 7f3b92e1-4c8d-5a12-9e6f-0b3c1d2e4f5a` (`Tools/cook_assets.py:72`, `Tools/BlenderBridge/orra_blender_bridge.py:62`), guaranteeing bit-identical binary bundles across machines, DCCs, and incremental rebuilds.
3. **Single-Source-of-Truth DCC Parity:** `Tools/MayaBridge/orra_maya_bridge.py` imports its `ORCK` binary emitter, `normalize_skin_weights`, `LiveSyncPublisher`, `load_asset_validator_config`, OSL shader guard, and UUIDv5 derivation directly from `Tools/BlenderBridge/orra_blender_bridge.py`. A character authored in Blender (Z-up, meters) and Maya (Y-up, cm/m/mm/in/ft/yd) transforms via exact rigid rotation $R_x(+90^\circ)$ ($\det = +1$) into vertex-for-vertex, normal-for-normal, quaternion-for-quaternion identical canonical `.orra_asset.json` interchange and `.orracook` binaries.
4. **Lifted, Config-Driven Ceilings (Zero Hardcoded Studio Policy Caps):** `AssetCookerConfig` sets all bundle-wide count ceilings (`max_assets`, `max_meshlets`, `max_dependencies`, `max_mip_levels`, `max_materials`, `max_textures`, `max_vertices_per_bundle`) to `0` (unbounded), distinguishes the true binary ABI ceiling (`uint8_t` local meshlet primitive indices $\Rightarrow$ `kMeshletFormatMaxVertices = 256`) from default GPU-visibility tuning (`64` vertices / `124` triangles), and drives `max_bone_influences` (default `8`, valid `[1, 65535]`, supporting 4/8/12/16+ weights and 400+ to 65,535 bones via `uint16_t` bone indices) from `asset_validator_config.json` across C++, Blender, Maya, and CI.
5. **Proven Zero-Silent-Drop Auditing:** Both C++ (`AssetValidator::runOmissionCanarySuite`, 11 canaries) and Python CLI (`Tools/validate-cooked-assets.py --run-canaries`, 18 canaries) include built-in deliberate-omission canary suites that mutate one channel at a time on a known-good package and assert 100% detection (`18/18 PASS` Python CLI, `11/11 PASS` C++ — 19 unique checks combined) with exact `ValidationErrorCode` reporting.

```mermaid
flowchart LR
    subgraph DCC["DCC Authoring Sources"]
        BL["Blender 4.x+ (bpy, Z-up meters)"]
        MY["Autodesk Maya (OpenMaya v2, Y-up/Z-up)"]
        OFF["Offline Source Tree (glTF/GLB, OBJ, PNG/PPM/RAW, .mat.json)"]
    end

    subgraph BRIDGE["Canonical Bridge & Offline Cooker"]
        BLB["orra_blender_bridge.py (Recursive OSL Guard, Skin Norm)"]
        MYB["orra_maya_bridge.py (Rx +90 deg Parity, Units -> cm)"]
        CA["Tools/cook_assets.py (Kaiser/Box Mips, SHA-256 Cache)"]
        JSON[".orra_asset.json (7 SHA-256 Channels, Z-up cm)"]
    end

    subgraph ARTIFACTS["Cooked Binary & Live-Sync Transport"]
        ORCK[".orracook / .orrapak (ORCK v1, 16 B Aligned, CRC32)"]
        SYNC["LiveSyncPublisher (Atomic orra_live_sync.json + AF_UNIX)"]
    end

    subgraph VALIDATE["Zero-Silent-Drop Validation Gates"]
        CLI["validate-cooked-assets.py (Interchange + ORCK + 18 Canaries)"]
        CPPVAL["AssetValidator.hpp (C++ Package + ORCK + 11 Canaries)"]
    end

    subgraph RUNTIME["OrraMetal Apple Silicon Runtime"]
        VIEW["CookBundleView::open (Zero-Copy, Zero-Alloc)"]
        VIS["GpuVisibility QueryInstance (Sphere + Normal Cone)"]
        HOT["Engine Hot-Reload Watcher (Channel-Selective Reload)"]
    end

    BL --> BLB
    MY --> MYB
    MYB --> BLB
    BLB --> JSON
    BLB --> ORCK
    BLB --> SYNC
    OFF --> CA
    CA --> ORCK
    JSON --> CLI
    ORCK --> CLI
    ORCK --> CPPVAL
    ORCK --> VIEW
    VIEW --> VIS
    SYNC --> HOT
    HOT --> VIEW
```

---

## 2. `ORCK` v1 Zero-Copy Binary Wire Format Specification

The `ORCK` binary format (`.orracook` / `.orrapak`) is shared verbatim across three producers (`Tools/cook_assets.py`, `Tools/BlenderBridge/orra_blender_bridge.py` / `orra_maya_bridge.py`, and C++ `engine::cooker::CookBundleBuilder`) and two validators (`CookBundleView::open()` and `validate_orck_bundle()`). Every struct is little-endian ARM64/x86-64 trivially copyable with explicit fields and zero implicit compiler padding (enforced by `static_assert(sizeof(...))` and `static_assert(offsetof(...))` in `AssetCooker.hpp` and `assert struct.calcsize(...)` in Python).

### 2.1 Binary ABI Constants & Enumerations

| Symbol (C++ `engine::cooker`) | Symbol (Python) | Value | Meaning / Constraint |
|---|---|---|---|
| `kOrraCookMagic` | `ORRA_COOK_MAGIC` | `0x4B43524Fu` | ASCII `"ORCK"` stored little-endian (`4F 52 43 4B`) |
| `kOrraCookVersion` | `ORRA_COOK_VERSION` | `1u` | Binary container format version |
| `kOrraCookSchemaVersion` | `ORRA_COOK_SCHEMA_VERSION` | `1u` | Semantic table/record schema version |
| `kOrraCookFlagLittleEndianArm64` | `ORRA_COOK_FLAG_LITTLE_ENDIAN_ARM64` | `1u << 0u` (`0x1`) | Little-endian ARM64-aligned section layout flag |
| `kMeshletDefaultMaxVertices` / `kMeshletMaxVertices` | `MESHLET_MAX_VERTICES` | `64u` | Default GPU-visibility meshlet vertex budget |
| `kMeshletDefaultMaxTriangles` / `kMeshletMaxTriangles` | `MESHLET_MAX_TRIANGLES` | `124u` | Default GPU-visibility meshlet triangle budget |
| `kMeshletFormatMaxVertices` | *(implicit 256)* | `256u` | Hard binary ABI ceiling: `primitiveIndices` are `uint8_t` (`0..255`) |
| *(UUIDv5 namespace)* | `ORRA_UUID_NAMESPACE` | `7f3b92e1-4c8d-5a12-9e6f-0b3c1d2e4f5a` | Deterministic UUIDv5 namespace for all cooked assets |

#### `CookAssetKind` (`uint32_t`)
| Enumerator | Value | Python Constant | Payload Table |
|---|---:|---|---|
| `CookAssetKind::Mesh` | `1` | `ASSET_KIND_MESH` | `meshes[payloadIndex]` |
| `CookAssetKind::Texture` | `2` | `ASSET_KIND_TEXTURE` | `textures[payloadIndex]` |
| `CookAssetKind::Material` | `3` | `ASSET_KIND_MATERIAL` | `materials[payloadIndex]` |
| `CookAssetKind::Scene` | `4` | `ASSET_KIND_SCENE` | Scene metadata (reserved in v1) |
| `CookAssetKind::Config` | `5` | `ASSET_KIND_CONFIG` | Config metadata (reserved in v1) |

#### `CookDependencyKind` (`uint32_t`)
| Enumerator | Value | Python Constant | Edge Semantics (`fromUuid` $\rightarrow$ `toUuid`) |
|---|---:|---|---|
| `CookDependencyKind::Hard` | `0` | `DEP_KIND_HARD` | Unconditional load-order dependency |
| `CookDependencyKind::Material` | `1` | `DEP_KIND_MATERIAL` | Mesh $\rightarrow$ Material binding |
| `CookDependencyKind::Texture` | `2` | `DEP_KIND_TEXTURE` | Material $\rightarrow$ Albedo / Normal Texture |
| `CookDependencyKind::SceneMesh` | `3` | `DEP_KIND_SCENE_MESH` | Scene $\rightarrow$ Mesh reference |

#### `CookTextureFormat`, `CookMipFilter`, `CookMaterialFlag` (`uint32_t`)
| Type | Enumerator | Value | Python Constant | Semantics |
|---|---|---:|---|---|
| `CookTextureFormat` | `Rgba8Unorm` | `1` | `TEX_FORMAT_RGBA8_UNORM` | Linear 8-bit RGBA (`normal`, `rough`, `metal`, `mask`, `orm`) |
| `CookTextureFormat` | `Rgba8Srgb` | `2` | `TEX_FORMAT_RGBA8_SRGB` | sRGB-encoded RGB + linear Alpha |
| `CookMipFilter` | `Box` | `0` | `MIP_FILTER_BOX` | Exact energy-preserving 2×2 linear box downsample |
| `CookMipFilter` | `Kaiser` | `1` | `MIP_FILTER_KAISER` | Separable 6-tap Kaiser-windowed Sinc (`radius=3, beta=4.0`) |
| `CookMaterialFlag` | `kMatFlagDoubleSided` | `1 << 0` | `MAT_FLAG_DOUBLE_SIDED` | Disables backface culling |
| `CookMaterialFlag` | `kMatFlagAlphaCutout` | `1 << 1` | `MAT_FLAG_ALPHA_CUTOUT` | Alpha-test cutout (`alphaMode == "MASK"`) |
| `CookMaterialFlag` | `kMatFlagConductive` | `1 << 2` | `MAT_FLAG_CONDUCTIVE` | Conductive PBR flag (`conductive: true` in `.mat.json`) |

---

### 2.2 Complete File & Section Alignment Layout

Every `ORCK` file begins with the 144-byte `CookBundleHeader`, followed by **12 contiguous sections** placed in fixed order. Each section starts at an offset rounded up to `section_alignment_bytes` (default `16`, configurable power-of-two in `[16, 65536]` in C++ `CookBundleBuilder`). Because `sizeof(CookBundleHeader) == 144` is already a multiple of 16, `assetsOffset == 144` under default 16-byte alignment (or `alignUp(144, align)` when `sectionAlignmentBytes > 16`).

```text
ORCK v1 Binary Container Layout (Little-Endian, Default Alignment = 16 B)
====================================================================================================
Offset (Bytes)      Section                        Element Type & Size            Count Field
----------------------------------------------------------------------------------------------------
0x0000 .. 0x008F    CookBundleHeader               144 B  ("<IIIIQ16s26I")        (fixed)
                    [padding to alignUp(144, A)]   0 B when A=16
assetsOffset        Section 0:  Asset Directory    CookAssetRecord (48 B)         assetCount
                    [zero pad to A]
dependenciesOffset  Section 1:  Dependency DAG     CookDependencyEdge (40 B)      dependencyCount
                    [zero pad to A]
meshesOffset        Section 2:  Mesh Descriptors   CookMeshDesc (64 B)            meshCount
                    [zero pad to A]
meshletsOffset      Section 3:  Meshlet Descs      CookMeshletDesc (64 B)         meshletCount
                    [zero pad to A]
verticesOffset      Section 4:  Vertex Buffer      CookVertex (48 B)              vertexCount
                    [zero pad to A]
vertexIndicesOff    Section 5:  Meshlet Vert Idx   uint32_t (4 B)                 vertexIndexCount
                    [zero pad to A]
primitiveIndicesOff Section 6:  Meshlet Prim Idx   uint8_t (1 B, 3 per tri)       primitiveIndexBytes
                    [zero pad to A]
texturesOffset      Section 7:  Texture Descs      CookTextureDesc (48 B)         textureCount
                    [zero pad to A]
mipLevelsOffset     Section 8:  Mip Descriptors    CookMipDesc (24 B)             mipLevelCount
                    [zero pad to A]
texelDataOffset     Section 9:  Texel Data Blob    RGBA8 raw (each mip A-aligned) texelDataBytes
                    [zero pad to A]
materialsOffset     Section 10: Material Descs     CookMaterialDesc (80 B)        materialCount
                    [zero pad to A]
stringTableOffset   Section 11: UTF-8 String Table NUL-terminated (byte 0 = '\0') stringTableBytes
                    [zero pad to A]                => totalBytes == exact file size
====================================================================================================
```

---

### 2.3 Exact Byte-Offset Structure Maps

#### 1. `CookBundleHeader` — 144 Bytes (`FMT_BUNDLE_HEADER = "<IIIIQ16s26I"`)

```text
Byte Offset   0               4               8               12              16
            +---------------+---------------+---------------+---------------+
0x0000 (0)  | magic ("ORCK")|  version (1)  | schemaVer (1) |   flags (1)   |
            +---------------+---------------+---------------+---------------+
0x0010 (16) |          totalBytes (uint64_t)                | bundleUuid    |
            +-----------------------------------------------+  [0..7]       |
0x0020 (32) |              bundleUuid [8..15]               |  assetCount   |
            +---------------+---------------+---------------+---------------+
0x0030 (48) |dependencyCount|   meshCount   | meshletCount  |  vertexCount  |
            +---------------+---------------+---------------+---------------+
0x0040 (64) |vertexIndexCnt |primIndexBytes | textureCount  | mipLevelCount |
            +---------------+---------------+---------------+---------------+
0x0050 (80) |texelDataBytes | materialCount |stringTblBytes | assetsOffset  |
            +---------------+---------------+---------------+---------------+
0x0060 (96) |dependenciesOff| meshesOffset  |meshletsOffset |verticesOffset |
            +---------------+---------------+---------------+---------------+
0x0070 (112)|vertexIdxOff   |primIndicesOff |texturesOffset |mipLevelsOffset|
            +---------------+---------------+---------------+---------------+
0x0080 (128)|texelDataOffset|materialsOffset|stringTableOff | crc32 (0x88)  |
            +---------------+---------------+---------------+---------------+
0x0090 (144)| [end: note reserved uint32_t occupies 0x8C..0x8F — see exact offsets below]
```

Exact field-by-field offset verification (`static_assert` verified in `AssetCooker.hpp:181-186`):

| Byte Offset | Size | Field | Type | Notes |
|---:|---:|---|---|---|
| `0` | `4` | `magic` | `uint32_t` | Must equal `0x4B43524Fu` (`"ORCK"`) |
| `4` | `4` | `version` | `uint32_t` | Must equal `1u` |
| `8` | `4` | `schemaVersion` | `uint32_t` | `1u` |
| `12` | `4` | `flags` | `uint32_t` | `kOrraCookFlagLittleEndianArm64` (`1u`) |
| `16` | `8` | `totalBytes` | `uint64_t` | Exact file byte length (`offsetof == 16`) |
| `24` | `16` | `bundleUuid` | `Uuid` | UUIDv5 of `"bundle:<bundle_name>"` (`offsetof == 24`) |
| `40` | `4` | `assetCount` | `uint32_t` | Number of `CookAssetRecord` entries (`offsetof == 40`) |
| `44` | `4` | `dependencyCount` | `uint32_t` | Number of `CookDependencyEdge` entries |
| `48` | `4` | `meshCount` | `uint32_t` | Number of `CookMeshDesc` entries |
| `52` | `4` | `meshletCount` | `uint32_t` | Number of `CookMeshletDesc` entries |
| `56` | `4` | `vertexCount` | `uint32_t` | Number of `CookVertex` entries |
| `60` | `4` | `vertexIndexCount` | `uint32_t` | Number of `uint32_t` entries in Section 5 |
| `64` | `4` | `primitiveIndexBytes` | `uint32_t` | Byte count of `uint8_t` local triangle indices in Section 6 |
| `68` | `4` | `textureCount` | `uint32_t` | Number of `CookTextureDesc` entries |
| `72` | `4` | `mipLevelCount` | `uint32_t` | Number of `CookMipDesc` entries |
| `76` | `4` | `texelDataBytes` | `uint32_t` | Byte length of Section 9 RGBA8 texel blob |
| `80` | `4` | `materialCount` | `uint32_t` | Number of `CookMaterialDesc` entries |
| `84` | `4` | `stringTableBytes` | `uint32_t` | Byte length of Section 11 UTF-8 string table |
| `88` | `4` | `assetsOffset` | `uint32_t` | Byte offset to Section 0 (`offsetof == 88`) |
| `92` | `4` | `dependenciesOffset` | `uint32_t` | Byte offset to Section 1 |
| `96` | `4` | `meshesOffset` | `uint32_t` | Byte offset to Section 2 |
| `100` | `4` | `meshletsOffset` | `uint32_t` | Byte offset to Section 3 |
| `104` | `4` | `verticesOffset` | `uint32_t` | Byte offset to Section 4 |
| `108` | `4` | `vertexIndicesOffset` | `uint32_t` | Byte offset to Section 5 |
| `112` | `4` | `primitiveIndicesOffset` | `uint32_t` | Byte offset to Section 6 |
| `116` | `4` | `texturesOffset` | `uint32_t` | Byte offset to Section 7 |
| `120` | `4` | `mipLevelsOffset` | `uint32_t` | Byte offset to Section 8 |
| `124` | `4` | `texelDataOffset` | `uint32_t` | Byte offset to Section 9 |
| `128` | `4` | `materialsOffset` | `uint32_t` | Byte offset to Section 10 |
| `132` | `4` | `stringTableOffset` | `uint32_t` | Byte offset to Section 11 |
| `136` | `4` | `crc32` | `uint32_t` | IEEE-802.3 CRC32 over entire blob with bytes `[136..139]` zeroed (`offsetof == 136`) |
| `140` | `4` | `reserved` | `uint32_t` | Must be `0` |

> **IEEE-802.3 CRC32 Parity Algorithm:** Both `CookBundleView::computeBundleCrc32()` (`AssetCooker.hpp:330-341`) and Python (`zlib.crc32`) hash bytes `[0..135]`, then four zero bytes `0x00000000` (substituting the `crc32` field at offset `136`), then bytes `[140..totalBytes-1]`. C++ feeds these three slices directly into `engine::core::resources::checksumUpdate()` with zero buffer copy; Python zeroes offset `136` inside its mutable `bytearray` before writing the computed CRC32 back.

---

#### 2. `CookAssetRecord` — 48 Bytes (`FMT_ASSET_RECORD = "<16sQQIIII"`)

```text
Offset   0               4               8               12              16
       +---------------------------------------------------------------+
0x00   |                       assetUuid (16 B)                        |
       +-------------------------------+-------------------------------+
0x10   |    contentHashLo (uint64_t)   |    contentHashHi (uint64_t)   |
       +---------------+---------------+---------------+---------------+
0x20   | kind (u32)    | payloadIndex  |  nameOffset   |  nameLength   |
       +---------------+---------------+---------------+---------------+
```

- `contentHashLo` / `contentHashHi`: First 16 bytes of the asset's SHA-256 digest unpacked as two little-endian `uint64_t` values (`struct.unpack_from("<QQ", digest, 0)`). Note: C++ `CookBundleBuilder` leaves these `0` unless populated by the caller, whereas `cook_assets.py` and `orra_blender_bridge.py` populate them from SHA-256.
- `kind`: `CookAssetKind` (`1=Mesh`, `2=Texture`, `3=Material`).
- `payloadIndex`: Zero-based index into the corresponding descriptor array (`meshes`, `textures`, or `materials`).
- `nameOffset` / `nameLength`: Byte offset into Section 11 (`stringTable`) and UTF-8 byte length excluding NUL terminator.

---

#### 3. `CookDependencyEdge` — 40 Bytes (`FMT_DEP_EDGE = "<16s16sII"`)

```text
Offset   0               4               8               12              16
       +---------------------------------------------------------------+
0x00   |                       fromUuid (16 B)                         |
       +---------------------------------------------------------------+
0x10   |                        toUuid (16 B)                          |
       +---------------+---------------+-------------------------------+
0x20   |  kind (u32)   | reserved (0)  |  (total = 40 B)
       +---------------+---------------+
```

Represents a directed edge `fromUuid -> toUuid` in the bundle's acyclic asset dependency graph (e.g., Mesh $\rightarrow$ Material with `kind = DEP_KIND_MATERIAL`, Material $\rightarrow$ Texture with `kind = DEP_KIND_TEXTURE`). Validated acyclic by 3-color DFS at cook time (`validate_dependency_dag`) and audit time (`validateCookedBundle` / `validate_orck_bundle`).

---

#### 4. `CookMeshDesc` — 64 Bytes (`FMT_MESH_DESC = "<16s4I6f2I"`)

```text
Offset   0               4               8               12              16
       +---------------------------------------------------------------+
0x00   |                       assetUuid (16 B)                        |
       +---------------+---------------+---------------+---------------+
0x10   | firstMeshlet  | meshletCount  |  firstVertex  |  vertexCount  |
       +---------------+---------------+---------------+---------------+
0x20   |  boundsMin.x  |  boundsMin.y  |  boundsMin.z  |  boundsMax.x  |
       +---------------+---------------+---------------+---------------+
0x30   |  boundsMax.y  |  boundsMax.z  | materialIndex |  nameOffset   |
       +---------------+---------------+---------------+---------------+
```

- `firstMeshlet` / `meshletCount`: Contiguous slice of Section 3 (`CookMeshletDesc`) belonging to this mesh; queried via `CookBundleView::meshletsOf(meshIndex)`.
- `firstVertex` / `vertexCount`: Contiguous slice of Section 4 (`CookVertex`).
- `boundsMin[3]` / `boundsMax[3]`: Axis-aligned bounding box in canonical mesh coordinates (verified finite on `open()`).

---

#### 5. `CookMeshletDesc` — 64 Bytes (`FMT_MESHLET = "<4I11fI"`)

```text
Offset   0               4               8               12              16
       +---------------+---------------+---------------+---------------+
0x00   | vertexOffset  |  vertexCount  |primitiveOffset| triangleCount |
       +---------------+---------------+---------------+---------------+
0x10   | boundCenter.x | boundCenter.y | boundCenter.z |  boundRadius  |
       +---------------+---------------+---------------+---------------+
0x20   |  coneApex.x   |  coneApex.y   |  coneApex.z   |  coneCutoff   |
       +---------------+---------------+---------------+---------------+
0x30   |  coneAxis.x   |  coneAxis.y   |  coneAxis.z   | materialIndex |
       +---------------+---------------+---------------+---------------+
```

- `vertexOffset` / `vertexCount`: Range inside Section 5 (`uint32_t vertexIndices`), where each entry indexes directly into Section 4 (`CookVertex`). Must satisfy `1 <= vertexCount <= min(cfg.maxMeshletVertices, 256)`.
- `primitiveOffset` / `triangleCount`: Byte range inside Section 6 (`uint8_t primitiveIndices`) of length `triangleCount * 3`. Each `uint8_t` value is a local vertex index in `[0, vertexCount - 1]` — this 8-bit encoding is why `kMeshletFormatMaxVertices = 256u` is a hard binary ABI ceiling rather than a policy choice.
- `boundCenter[3]`, `boundRadius`: Tight Ritter bounding sphere (refined so every meshlet vertex satisfies $\|p - c\| \le r$).
- `coneApex[3]`, `coneAxis[3]`, `coneCutoff`: Back-projected backface-culling normal cone (`coneCutoff = sin(half_angle)`, or `1.0` when `min_dot <= 0.01` to disable cone culling conservatively).

---

#### 6. `CookVertex` — 48 Bytes (`FMT_VERTEX = "<12f"`)

```text
Offset   0               4               8               12              16
       +---------------+---------------+---------------+---------------+
0x00   |     px        |      py       |      pz       |      nx       |
       +---------------+---------------+---------------+---------------+
0x10   |     ny        |      nz       |      tx       |      ty       |
       +---------------+---------------+---------------+---------------+
0x20   |     tz        |      tw       |       u       |       v       |
       +---------------+---------------+---------------+---------------+
```

Unpacked 48-byte PBR vertex: position `(px, py, pz)`, unit normal `(nx, ny, nz)`, MikkTSpace-compatible tangent `(tx, ty, tz)` with bitangent handedness sign `tw` (`+1.0` or `-1.0`), and primary UV `(u, v)`.

---

#### 7. `CookTextureDesc` (48 Bytes) & `CookMipDesc` (24 Bytes)

```text
CookTextureDesc — 48 Bytes ("<16s8I")
Offset   0               4               8               12              16
       +---------------------------------------------------------------+
0x00   |                       assetUuid (16 B)                        |
       +---------------+---------------+---------------+---------------+
0x10   |     width     |    height     |   mipCount    |   firstMip    |
       +---------------+---------------+---------------+---------------+
0x20   |    format     |  filterKind   |  nameOffset   | reserved (0)  |
       +---------------+---------------+---------------+---------------+

CookMipDesc — 24 Bytes ("<6I")
Offset   0               4               8               12              16
       +---------------+---------------+---------------+---------------+
0x00   |     width     |    height     | rowPitchBytes |   byteSize    |
       +---------------+---------------+---------------+---------------+
0x10   |  dataOffset   | reserved (0)  |  (total = 24 B)
       +---------------+---------------+
```

- `dataOffset` is relative to `hdr.texelDataOffset` (start of Section 9) and is rounded up to `sectionAlignment()` (default `16` bytes) for every individual mip slice.
- `rowPitchBytes = width * 4u` (uncompressed RGBA8 texels).

---

#### 8. `CookMaterialDesc` — 80 Bytes (`FMT_MAT_DESC = "<16s16s16s6f2I"`)

```text
Offset   0               4               8               12              16
       +---------------------------------------------------------------+
0x00   |                       assetUuid (16 B)                        |
       +---------------------------------------------------------------+
0x10   |                     albedoTexUuid (16 B)                      |
       +---------------------------------------------------------------+
0x20   |                     normalTexUuid (16 B)                      |
       +---------------+---------------+---------------+---------------+
0x30   |  baseColor.r  |  baseColor.g  |  baseColor.b  |  baseColor.a  |
       +---------------+---------------+---------------+---------------+
0x40   |   roughness   |   metallic    |     flags     |  nameOffset   |
       +---------------+---------------+---------------+---------------+
```

- Absent texture bindings encode all-zero 16-byte UUID (`00000000-0000-0000-0000-000000000000`).
- Section 11 (`stringTable`) always begins with a single NUL byte (`0x00`) at offset `0` so offset `0` safely resolves to the empty `std::string_view{}` without special-casing.

---

## 3. Runtime C++20 API — `AssetCookerConfig`, `CookBundleView`, `CookBundleBuilder` & `GpuVisibility` Bridge

### 3.1 `AssetCookerConfig` Reference (`OrraMetal/Engine/Config/Cooker/asset_cooker_config.json`)

Loaded via `AssetCookerConfig::loadDefaultConfig(registry)` which resolves logical path `"Cooker/AssetCooker"` to `OrraMetal/Engine/Config/Cooker/asset_cooker_config.json` with strict unknown-key rejection (`r.finishStrict()`).

| JSON Key | C++ Field | Type | Default | Valid Range / Rule | Semantics |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | Must equal `1` | Config schema guard (`requireSchemaVersion(1u)`) |
| `max_meshlet_vertices` | `maxMeshletVertices` | `uint32_t` | `64` | `[3, 256]` | Max vertices per meshlet; hard-capped at `kMeshletFormatMaxVertices = 256` (`uint8_t` prim indices) |
| `max_meshlet_triangles` | `maxMeshletTriangles` | `uint32_t` | `124` | `[1, 65535]` | Max triangles per meshlet (`0` programmatically disables triangle ceiling in `open()`) |
| `max_assets` | `maxAssets` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle asset count cap; **`0` = unbounded** |
| `max_meshlets` | `maxMeshlets` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle meshlet count cap; **`0` = unbounded** |
| `max_dependencies` | `maxDependencies` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle dependency edge cap; **`0` = unbounded** |
| `max_mip_levels` | `maxMipLevels` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle total mip level cap; **`0` = unbounded** |
| `max_materials` | `maxMaterials` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle material count cap; **`0` = unbounded** |
| `max_textures` | `maxTextures` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle texture count cap; **`0` = unbounded** |
| `max_vertices_per_bundle` | `maxVerticesPerBundle` | `uint32_t` | `0` | `[0, UINT32_MAX]` | Bundle vertex count cap; **`0` = unbounded** |
| `section_alignment_bytes` | `sectionAlignmentBytes` | `uint32_t` | `16` | Power of 2 in `[16, 65536]` | Section & mip alignment in `CookBundleBuilder`; non-pow2 fails with `ConfigErrorCode::RangeViolation` |
| `default_roughness` | `defaultRoughness` | `float` | `0.5` | `[0.0, 1.0]` | Default PBR roughness fallback |
| `default_metallic` | `defaultMetallic` | `float` | `0.0` | `[0.0, 1.0]` | Default PBR metallic fallback |
| `verify_checksum_on_open` | `verifyChecksumOnOpen` | `bool` | `true` | `true \| false` | Run full-bundle IEEE-802.3 CRC32 verification inside `CookBundleView::open()` |

### 3.2 `CookBundleView::open()` Validation Pipeline & Error Codes

`CookBundleView::open(std::span<const uint8_t> bytes, const AssetCookerConfig& cfg)` executes eight sequential zero-allocation verification gates before returning a valid `CookBundleView`:

```mermaid
flowchart TD
    S0["CookBundleView::open(bytes, cfg)"] --> G1{"bytes.size() >= 144?"}
    G1 -- No --> E1["CookError::TruncatedHeader"]
    G1 -- Yes --> G2{"(uintptr_t(data) & 7) == 0?"}
    G2 -- No --> E2["CookError::UnalignedBuffer"]
    G2 -- Yes --> G3{"magic == ORCK and version == 1 and totalBytes == size?"}
    G3 -- Bad magic --> E3["CookError::BadMagic"]
    G3 -- Bad version --> E4["CookError::UnsupportedVersion"]
    G3 -- Size mismatch --> E5["CookError::SizeMismatch"]
    G3 -- Pass --> G4{"verifyChecksumOnOpen and CRC32 matches?"}
    G4 -- Mismatch --> E6["CookError::CorruptChecksum"]
    G4 -- Pass --> G5{"All non-zero bundle caps satisfied?"}
    G5 -- Exceeded --> E7["CookError::LimitExceeded"]
    G5 -- Pass --> G6{"All 12 sections aligned and in bounds?"}
    G6 -- Out of bounds --> E8["CookError::OutOfBoundsSection"]
    G6 -- Pass --> G7["Validate every Meshlet (caps, bounds, indices, finite sphere/cone)"]
    G7 -- Bad counts/indices --> E9["CookError::InvalidMeshlet"]
    G7 -- NaN/Inf/neg radius --> E10["CookError::NonFiniteBounds"]
    G7 -- Pass --> G8["Validate every Mesh slice/AABB and every Texture mip slice"]
    G8 -- Bad mesh slice --> E11["CookError::InvalidMesh"]
    G8 -- Bad mip slice --> E12["CookError::InvalidTextureMip"]
    G8 -- Pass --> OK["fx::Result::success(CookBundleView)"]
```

#### Complete `CookError` Enum (`uint8_t`)

| Enumerator | Trigger Condition |
|---|---|
| `TruncatedHeader` | `bytes.size() < 144` (`sizeof(CookBundleHeader)`) |
| `UnalignedBuffer` | Base pointer is not 8-byte aligned (`(uintptr_t(data) & 7u) != 0`) |
| `BadMagic` | `hdr.magic != 0x4B43524Fu` (`"ORCK"`) |
| `UnsupportedVersion` | `hdr.version != 1u` |
| `SizeMismatch` | `hdr.totalBytes != bytes.size()` |
| `CorruptChecksum` | `cfg.verifyChecksumOnOpen` is `true` and `computeBundleCrc32(bytes) != hdr.crc32` |
| `OutOfBoundsSection` | Any of the 12 sections fails overflow-safe `rangeFits(offset, count, elemSize, elemAlign, totalSize)` |
| `InvalidMeshlet` | `vertexCount == 0` or `> min(maxVerts, 256)`, `triangleCount == 0` or `> maxTris`, index slice out of bounds, global vertex index `>= hdr.vertexCount`, or local primitive index `>= ml.vertexCount` |
| `InvalidMesh` | `firstMeshlet + meshletCount > hdr.meshletCount` or `firstVertex + vertexCount > hdr.vertexCount` |
| `InvalidTextureMip` | Texture `width/height/mipCount == 0`, `firstMip + mipCount > hdr.mipLevelCount`, or mip `width/height == 0` or `dataOffset + byteSize > hdr.texelDataBytes` |
| `NonFiniteBounds` | Any `NaN`/`Inf` in meshlet `boundCenter`/`boundRadius`/`coneApex`/`coneAxis`/`coneCutoff`, negative `boundRadius`, or `NaN`/`Inf` in mesh `boundsMin`/`boundsMax` |
| `AssetNotFound` | Returned by `findAsset(const Uuid&)` when no `CookAssetRecord` matches `uuid` |
| `LimitExceeded` | Any configured non-zero bundle ceiling (`maxAssets`, `maxMeshlets`, `maxDependencies`, `maxMipLevels`, `maxMaterials`, `maxTextures`, `maxVerticesPerBundle`) is exceeded |

### 3.3 `CookBundleView` Public API Table

| Method | Signature | Allocation / Complexity | Notes |
|---|---|---|---|
| `computeBundleCrc32` | `static uint32_t computeBundleCrc32(std::span<const uint8_t> bytes) noexcept` | Zero-alloc, $O(N)$ | Hardware CRC32 via `engine::core::resources::checksumUpdate` |
| `open` | `static fx::Result<CookBundleView, CookError> open(std::span<const uint8_t> bytes, const AssetCookerConfig& cfg) noexcept` | Zero-alloc, $O(N + V + T)$ | Full structural, CRC32, and config-cap validation |
| `open` (default) | `static fx::Result<CookBundleView, CookError> open(std::span<const uint8_t> bytes) noexcept` | Zero-alloc | Delegates to `open(bytes, AssetCookerConfig{})` |
| `header` / `byteSize` | `const CookBundleHeader& header() const noexcept` / `size_t byteSize() const noexcept` | $O(1)$ | Returns validated header copy and mapped byte size |
| Table spans | `assets()`, `dependencies()`, `meshes()`, `meshlets()`, `vertices()`, `vertexIndices()`, `primitiveIndices()`, `textures()`, `mipLevels()`, `materials()` | Zero-alloc, $O(1)$ | Direct `std::span<const T>` views into `base + offset` |
| `meshletsOf` | `std::span<const CookMeshletDesc> meshletsOf(size_t meshIndex) const noexcept` | $O(1)$ | Bounds-checked subspan for a single mesh |
| `mipsOf` | `std::span<const CookMipDesc> mipsOf(size_t textureIndex) const noexcept` | $O(1)$ | Bounds-checked mip chain subspan for a single texture |
| `mipPixels` | `std::span<const uint8_t> mipPixels(const CookMipDesc& mip) const noexcept` | $O(1)$ | Returns raw RGBA8 bytes at `base + texelDataOffset + mip.dataOffset` |
| `stringAt` | `std::string_view stringAt(uint32_t offset) const noexcept` | $O(L)$ | Safe NUL-bounded scan inside `stringTableBytes` |
| `findAsset` | `fx::Result<CookAssetRecord, CookError> findAsset(const Uuid& uuid) const noexcept` | $O(A)$ linear scan | Returns `AssetNotFound` on miss |
| `makeVisibilityInstance` | `static engine::render::visibility::QueryInstance makeVisibilityInstance(const CookMeshletDesc& ml, simd_int3 worldCellM, simd_float3 localOffsetCm, uint32_t setupIndex, uint32_t objectIndex, uint32_t filterMask = kVisFilterMain) noexcept` | Zero-alloc, $O(1)$ | Direct zero-overhead bridge into GPU Visibility |

### 3.4 Direct `GpuVisibility::QueryInstance` Bridge Mapping

`CookBundleView::makeVisibilityInstance()` (`AssetCooker.hpp:544-561`) populates `engine::render::visibility::QueryInstance` (from `Engine/Render/Visibility/GpuVisibility.h`) with zero intermediate conversion or allocation:

| `QueryInstance` Field | Source Expression | Purpose in GPU Frustum/HZB/Cone Culling |
|---|---|---|
| `worldCellM` | `worldCellM` (`simd_int3`) | Large-world integer meter cell origin |
| `localOffsetCm` | `localOffsetCm` (`simd_float3`) | Centimeter offset inside the world cell |
| `localBoundsCenterRadius` | `simd_make_float4(ml.boundCenter[0], ml.boundCenter[1], ml.boundCenter[2], ml.boundRadius)` | Tight Ritter bounding sphere for frustum + HZB sphere projection |
| `localBoundsExtent` | `simd_make_float3(ml.boundRadius, ml.boundRadius, ml.boundRadius)` | Conservative sphere-inscribed AABB half-extents |
| `normalConeAxisCutoff` | `simd_make_float4(ml.coneAxis[0], ml.coneAxis[1], ml.coneAxis[2], ml.coneCutoff)` | Meshlet backface normal-cone culling (`coneCutoff = sin(half_angle)`) |
| `setupIndex` | `setupIndex` | Indirect draw / material setup slot |
| `objectIndex` | `objectIndex` | Instance transform / object table slot |
| `filterMask` | `filterMask` (default `kVisFilterMain`) | Render pass visibility bitmask (main, shadow, reflection) |
| `parentInstanceId` | `engine::render::visibility::kVisNoParent` | Standalone meshlet query (unlinked to a parent cluster) |

### 3.5 `CookBundleBuilder` C++20 Programmatic Emitter

`CookBundleBuilder` (`AssetCooker.hpp:567-792`) mirrors `Tools/cook_assets.py` in C++20 for procedural tests, runtime baking, and tool pipelines:

| Method | Signature | Behavior |
|---|---|---|
| Constructor | `explicit CookBundleBuilder(Uuid id, const AssetCookerConfig& cfg = {})` | Initializes empty bundle with `stringTable = { 0 }` |
| `setConfig` / `config` | `void setConfig(const AssetCookerConfig& cfg) noexcept` / `const AssetCookerConfig& config() const noexcept` | Controls `sectionAlignmentBytes` (power-of-two `>= 16`, falls back to `16` if invalid) |
| `addMesh` | `uint32_t addMesh(std::string_view name, Uuid id, std::span<const CookVertex> meshVerts, std::span<const CookMeshletDesc> localMeshlets, std::span<const uint32_t> localVertIndices, std::span<const uint8_t> localPrimBytes, uint32_t materialIdx = 0)` | Re-bases `localVertIndices` by `firstVertex`, shifts `ml.vertexOffset` and `ml.primitiveOffset`, computes tight AABB `boundsMin`/`boundsMax`, appends `CookMeshDesc` + `CookAssetRecord` |
| `addTexture` | `uint32_t addTexture(std::string_view name, Uuid id, uint32_t width, uint32_t height, CookTextureFormat format, CookMipFilter filter, std::span<const std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>> mips)` | Aligns each mip inside `texelData` to `sectionAlignment()`, emits `CookMipDesc` (`rowPitchBytes = width * 4`), `CookTextureDesc`, and `CookAssetRecord` |
| `addMaterial` | `uint32_t addMaterial(std::string_view name, Uuid id, Uuid albedoTex, Uuid normalTex, const std::array<float, 4>& baseColor, float roughness, float metallic, uint32_t flags = 0u)` | Appends `CookMaterialDesc` + `CookAssetRecord` |
| `addDependency` | `void addDependency(Uuid from, Uuid to, CookDependencyKind kind = CookDependencyKind::Hard)` | Appends directed edge into `depEdges` |
| `build` | `std::vector<uint8_t> build() const` | Lays out all 12 sections at `sectionAlignment()` boundaries, computes `totalBytes`, copies payload, and writes IEEE-802.3 CRC32 at offset `136` |

---

## 4. Offline Incremental Content Pipeline (`Tools/cook_assets.py`)

`Tools/cook_assets.py` is a **pure Python 3 standard-library** offline asset cooker requiring zero third-party pip packages (no Pillow, NumPy, or Assimp), ensuring deterministic builds on fresh macOS/CI machines.

### 4.1 Source Format Parsers

| Category | Extensions | Parser Function | Capabilities & Guarantees |
|---|---|---|---|
| **glTF 2.0 / GLB** | `.gltf`, `.glb` | `parse_gltf_or_glb()` | Parses GLB binary containers (`glTF` v2 header, JSON chunk `0x4E4F534A`, BIN chunk `0x004E4942`), external `.bin` buffers, and RFC 2397 `data:` Base64 URIs; all 6 component types (`5120..5126`: `i8/u8/i16/u16/u32/f32`) and 5 accessor types (`SCALAR/VEC2/VEC3/VEC4/MAT4`) with `byteStride`; full scene-graph TRS/matrix hierarchy evaluation; inverse-transpose **cofactor normal matrix** (`mat4_transform_normal`) so non-uniform scales preserve perpendicular normals; extracts PBR `baseColorFactor`, `roughnessFactor`, `metallicFactor`, `doubleSided`, `alphaMode == "MASK"`, and external albedo/normal texture dependencies; triangle-list primitives (`mode == 4`). |
| **Wavefront OBJ** | `.obj` | `parse_obj()` | Parses `v`, `vt`, `vn`, and arbitrary $N$-gon `f` faces (`v`, `v/vt`, `v//vn`, `v/vt/vn`), resolves negative relative OBJ indices, deduplicates `(vi, ti, ni)` tuples, and performs convex fan triangulation (`(0, k, k+1)`). |
| **Material Manifests** | `.mat.json`, `.material.json` | `cook_directory()` | Reads `name`, `baseColor`, `roughness`, `metallic`, `doubleSided`, `alphaCutout`, `conductive`, `albedoTexture`, `normalTexture`; resolves relative texture paths into `DEP_KIND_TEXTURE` edges and tracks them in the incremental content hash. |
| **PNG Images** | `.png` | `decode_png_rgba()` / `encode_png_rgba()` | Pure-Python chunk parser verifying every chunk's IEEE-802.3 CRC32; supports 8-bit non-interlaced grayscale (`0`), RGB (`2`), grayscale+alpha (`4`), and RGBA (`6`); reconstructs all 5 PNG scanline filters (`0=None`, `1=Sub`, `2=Up`, `3=Average`, `4=Paeth`). |
| **Netpbm PPM** | `.ppm` | `decode_ppm_rgba()` | Supports both binary `P6` and ASCII `P3` with `#` comment skipping and `maxval <= 255`. |
| **Raw RGBA8** | `.raw`, `.rgba` | `decode_texture_file()` | Uses explicit `(width, height)` hint or infers square side $\sqrt{\text{len}/4}$. |

Missing vertex normals and MikkTSpace-style tangents (including bitangent sign $w = \text{sign}((\mathbf{n} \times \mathbf{t}) \cdot \mathbf{b})$) are automatically synthesized in `compute_normals_and_tangents()` whenever an OBJ or glTF mesh omits them.

### 4.2 sRGB-Aware Mipmap Pyramid Generator (Box vs. Kaiser-Windowed Sinc)

`generate_mip_pyramid()` (`Tools/cook_assets.py:876-974`) converts the base mip (`mip 0`) once into an IEEE-754 **linear floating-point working buffer** and downsamples strictly in linear light across the entire chain down to $1 \times 1$ to prevent sRGB gamma darkening and cumulative 8-bit quantization drift:

- **Automatic sRGB vs. Linear Detection:** In `cook_directory()` (`line 1855`), any texture whose stem contains `"normal"`, `"rough"`, `"metal"`, `"mask"`, or `"orm"` (case-insensitive) is cooked as `TEX_FORMAT_RGBA8_UNORM` (linear); all other textures default to `TEX_FORMAT_RGBA8_SRGB` (IEC 61966-2-1 transfer curve on RGB; linear alpha).
- **Kaiser-Windowed Sinc Filter (`--mip-filter kaiser`, default):** Uses a precomputed 6-tap separable kernel (`radius = 3`, `beta = 4.0`, evaluated at half-texel offsets $t = k + 0.5$ for $k \in \{-3, -2, -1, 0, 1, 2\}$):
  $$w_k = \operatorname{sinc}\!\left(\frac{t}{2}\right) \cdot \frac{I_0\!\left(\beta \sqrt{1 - (t / R)^2}\right)}{I_0(\beta)}, \qquad \hat{w}_k = \frac{w_k}{\sum_j w_j}$$
  where $I_0(x)$ is computed via its modified Bessel power series (`_bessel_i0`) to $10^{-12}$ relative convergence. Horizontal then vertical passes run with clamp-to-edge boundaries whenever `cur_w >= 4` and `cur_h >= 4`, automatically falling back to exact 2×2 Box downsampling for the final $2 \times 2 \to 1 \times 1$ tail levels.
- **Energy-Preserving Box Filter (`--mip-filter box`):** Exact linear 2×2 average at every level.

### 4.3 Deterministic Spatial Meshlet Partitioner

Both `Tools/cook_assets.py` (`build_meshlets`) and `Tools/BlenderBridge/orra_blender_bridge.py` (`_build_meshlets_for_orck`) execute the same deterministic spatial greedy algorithm:

1. **Seed Ordering:** Compute triangle centroids and sort all triangles deterministically by `(cx, cy, cz, tri_index)` so output is invariant to hash-table iteration order.
2. **Vertex-Shared Frontier Growth:** Starting from the next unused seed triangle, maintain an active adjacency frontier of triangles sharing at least one vertex with the current meshlet. At each step (while `m_tris < max_tris`), pick the frontier candidate that does not exceed `max_verts` and minimizes the tuple `(added_new_vertices, squared_dist_to_meshlet_centroid, triangle_index)`.
3. **Tight Ritter Bounding Sphere + Refinement:** Compute initial diameter across the maximum axis-aligned extremal pair, expand iteratively for outlying vertices, then run a final containment pass guaranteeing `max_r >= dist(p, center)` for every vertex `p` in the meshlet (zero false positives in `AssetValidator`'s `MeshletBoundsContainmentFailed` check).
4. **Back-Projected Normal Cone:** Average unit face normals to form `cone_axis`, find `min_dot = min(dot(fn, cone_axis))`. If `min_dot <= 0.01`, emit conservative non-cullable cone `(bound_center, axis, 1.0)`. Otherwise set `cone_cutoff = min(1.0, sin(acos(min_dot)))` and back-project `cone_apex = bound_center - cone_axis * max_t` across all triangle vertices using `t = dot(bound_center - v, fn) / dot(fn, axis)`.

### 4.4 Two-Tier Content-Addressed `IncrementalCache` (`< 5 ms` Warm Skip)

```mermaid
flowchart TD
    START["For each asset in input_dir (Textures -> Materials -> Meshes)"] --> FAST{"try_fast_digest(rel, path, opts): mtime_ns and size match ALL tracked files?"}
    FAST -- Hit --> LOAD1["load_object(fast_dig) from .orracache/objects/<sha256>.json+.bin"]
    LOAD1 -- Present --> HIT1["cache_hits += 1 (Zero I/O read of source bytes!)"]
    FAST -- Miss --> HASH["compute_content_hash(): SHA-256(version + schema + opts + primary + transitive deps)"]
    LOAD1 -- Missing --> HASH
    HASH --> LOAD2{"load_object(digest_hex) in content-addressed store?"}
    LOAD2 -- Hit (e.g. touched mtime or reverted edit) --> HIT2["cache_hits += 1"]
    LOAD2 -- Miss --> COOK["Decode / Mipmap / Meshletize -> store_object() + cooked_count += 1"]
    HIT1 --> AGG["Compute bundle_sig = SHA-256(all mesh/tex/mat content hashes)"]
    HIT2 --> AGG
    COOK --> AGG
    AGG --> SKIP{"cooked_count == 0 and output.orracook exists and <bundle>.sig == bundle_sig?"}
    SKIP -- Yes --> REUSE["reused_bundle = True (< 5 ms warm skip; byte-identical bundle preserved!)"]
    SKIP -- No --> EMIT["validate_dependency_dag() -> emit_bundle() -> write .orracook + <bundle>.sig"]
    REUSE --> VAL["validate_bundle(bundle_bytes) -> Write JSON build manifest"]
    EMIT --> VAL
```

Cache layout on disk (default `<output_dir>/.orracache/`):
- `cache_index.json`: Maps relative asset path $\rightarrow$ `{ "digest": "<sha256>", "options": {...}, "files": { "<abs_path>": [mtime_ns, size] } }`, gated by `"schema_version": 1`.
- `objects/<sha256>.json` + `objects/<sha256>.bin`: Content-addressed serialized cooked metadata and binary vertex/index/mip payloads.
- `<output_bundle.name>.sig`: Whole-bundle SHA-256 signature enabling full bundle emission bypass when `cooked_count == 0`.

### 4.5 `Tools/cook_assets.py` CLI Reference

| Flag | Type / Choices | Default | Description |
|---|---|---|---|
| `--input`, `-i` | `Path` | *(required for cook)* | Source directory recursively scanned for `.png/.ppm/.raw/.rgba`, `.mat.json/.material.json`, `.gltf/.glb/.obj` (dot-prefixed files ignored) |
| `--output`, `-o` | `Path` | *(required for cook)* | Output `.orracook` / `.orrapak` binary bundle path |
| `--cache-dir` | `Path` | `<output_dir>/.orracache` | Content-addressed incremental cache directory |
| `--manifest` | `Path` | `None` | Optional JSON build report output path |
| `--mip-filter` | `box \| kaiser` | `kaiser` | Mipmap downsampling kernel |
| `--validate` | `Path` | `None` | Standalone binary validation mode (header, size, IEEE-802.3 CRC32) |
| `--self-test` | flag | `False` | Synthesizes glTF + OBJ (16×16 grid, 512 tris) + PNG + PPM + GLB scene and verifies cold cook, `< 25 ms` warm incremental skip, 1/4 partial invalidation, CRC32 corruption rejection, and cyclic DAG rejection |

---

## 5. Production DCC Live-Bridges (Blender 4.x+ & Autodesk Maya)

OrraMetal ships unified pure-C++20 DCC bridge core + generated thin DCC host plugins built on **one shared canonical interchange + `ORCK` binary emission core** (`Tools/orra bridge`):
- **Core C++20 DCC Bridge Engine & C ABI (`liborra_bridge.dylib`):** [DccBridgeEngine.hpp](../../Bridge/DccBridgeEngine.hpp) and [OrraDccBridgeCapi.cpp](../../Bridge/OrraDccBridgeCapi.cpp) — drives both Blender `4.0.0+` and Autodesk Maya (`maya.cmds`/`OpenMaya` v2) thin host plugins installed via `Tools/orra bridge install blender|maya`, plus headless CLI cooking/import/OSL checks via `Tools/orra bridge <import|cook|check-osl|live-sync>`.

Because `orra_maya_bridge.py` imports `build_orck_bundle_from_interchange`, `normalize_skin_weights`, `LiveSyncPublisher`, `load_asset_validator_config`, `finalize_canonical_asset`, `export_canonical_asset`, `derive_uuid_bytes`, and `FORBIDDEN_OSL_NODE_TYPES` directly from `orra_blender_bridge.py`, there is **zero schema drift** between Blender and Maya exports.

### 5.1 Canonical Coordinate System & Exact Right-Handed Y-Up $\to$ Z-Up Parity Math

OrraMetal's canonical asset interchange space is:
- **Up Axis:** `+Z`
- **Forward Axis:** `+X`
- **Handedness:** Right-handed
- **Linear Unit:** Centimeters (`cm`) by default (Maya bridge also permits `--target-unit m`)

#### Blender (Z-up, meters) $\to$ Orra Canonical (Z-up, cm)
Blender natively uses right-handed Z-up meters. `extract_blender_scene()` multiplies positions, bone `bind_pos`, sparse shape-key deltas, groom curve control points, socket `local_pos`, and collider bounding boxes by `unit_scale_to_cm = 100.0`, transforms normals and tangents by the world normal matrix $(M_{\text{world}}^{3 \times 3})^{-T}$, and keeps right-handed triangle winding and quaternion `(x, y, z, w)` intact.

#### Autodesk Maya (Y-up or Z-up, arbitrary linear units) $\to$ Orra Canonical (Z-up, cm/m)
Maya defaults to right-handed **Y-up** and allows artists to author in any of six linear units (`MAYA_LINEAR_UNIT_TO_CM` in `orra_maya_bridge.py:70-83`):

| Maya Linear Unit Key(s) | Scale Factor to `cm` | Scale Factor to `m` | Example (`1.0` Maya $+Y$ $\to$ Orra $+Z$ `cm`) |
|---|---:|---:|---|
| `"mm"`, `"millimeter"` | `0.1` | `0.001` | `[0.0, 0.0, 0.1]` |
| `"cm"`, `"centimeter"` | `1.0` | `0.01` | `[0.0, 0.0, 1.0]` |
| `"m"`, `"meter"` | `100.0` | `1.0` | `[0.0, 0.0, 100.0]` |
| `"in"`, `"inch"` | `2.54` | `0.0254` | `[0.0, 0.0, 2.54]` |
| `"ft"`, `"foot"` | `30.48` | `0.3048` | `[0.0, 0.0, 30.48]` |
| `"yd"`, `"yard"` | `91.44` | `0.9144` | `[0.0, 0.0, 91.44]` |

When `source_up_axis == "y"`, `orra_maya_bridge.py` applies the exact proper orthogonal rotation $R_x(+90^\circ)$:

$$R_x(+90^\circ) = \begin{bmatrix} 1 & 0 & 0 \\ 0 & 0 & -1 \\ 0 & 1 & 0 \end{bmatrix}, \qquad \det\!\left(R_x(+90^\circ)\right) = +1$$

Because $\det(R_x(+90^\circ)) = +1$ (a pure proper rotation, **never** a mirror reflection):
1. **Points & Sparse BlendShape Deltas (`convert_maya_point`):** $(x, y, z)_{\text{Maya}} \cdot s \longmapsto (s x,\; -s z,\; s y)_{\text{Orra}}$.
2. **Normals (`convert_maya_direction`):** $(n_x, n_y, n_z) \longmapsto \operatorname{normalize}(n_x,\; -n_z,\; n_y)$.
3. **Tangents (`convert_maya_tangent`):** $(t_x, t_y, t_z, t_w) \longmapsto (\hat{t}_x,\; -\hat{t}_z,\; \hat{t}_y,\; t_w)$ — bitangent sign $t_w$ is **unchanged** because handedness is preserved!
4. **Triangle Winding (`indices`):** Outward CCW winding and positive signed volume are **preserved verbatim without swapping triangle indices**.
5. **Quaternions (`convert_maya_quat`):** Basis conjugation $q' = q_{R_x(+90^\circ)} \, q \, q_{R_x(+90^\circ)}^{-1}$ transforms the rotation axis by $R_x(+90^\circ)$ while leaving scalar $q_w$ unchanged:
   $$(q_x, q_y, q_z, q_w)_{\text{Maya}} \longmapsto \operatorname{normalize}(q_x,\; -q_z,\; q_y,\; q_w)_{\text{Orra}}$$
   Verified in `test_dcc_bridges.py:115-125`: a $90^\circ$ rotation about Maya $+Z$ (`[0, 0, sqrt(0.5), sqrt(0.5)]`) maps exactly to $90^\circ$ about Orra $-Y$ (`[0, -sqrt(0.5), 0, sqrt(0.5)]`), and `test_blender_and_maya_canonical_parity` asserts $\le 10^{-4}$ parity across positions, normals, tangents, skin weights, skeleton `bind_pos`/`bind_rot`, RBF pose `driver_rots`, sparse blendshape deltas, groom strands, sockets, and capsule colliders!

---

### 5.2 End-to-End Configurable `max_bone_influences` (4 / 8 / 12 / 16+ up to 65,535 Bones)

Hero characters (such as Nell's high-density anatomical facial, hand, clavicle, and garment rigs) routinely require **8 to 12+ bone influences per vertex** and **400+ joints** (well beyond legacy 4-weight / 255-bone engine limits). OrraMetal removes both bottlenecks end-to-end:
- **Bone Index Width:** `uint16_t` in C++ (`EditableMesh` / `AssetValidator.hpp:416`), supporting up to **65,535 bones** (verified in `test_dcc_bridges.py:267-398` with 400-bone rigs referencing bone index `399`).
- **Config-Driven Influence Ceiling:** `max_bone_influences` defaults to **`8`** in [asset_validator_config.json](../../Config/Cooker/asset_validator_config.json) and accepts any integer in **`[1, 65535]`** (4, 8, 12, 16, etc.).

#### Configuration Precedence Order (Highest $\to$ Lowest)
1. **Explicit CLI flag / Python argument:** `--max-influences N` (or `max_influences=N` argument; in Blender/Maya GUI panels, `Max Bone Influences > 0`).
2. **Raw scene metadata override** (Maya `convert_maya_raw_scene_to_canonical` only, when `max_influences is None` and `raw_maya_scene["max_bone_influences"]` is set).
3. **Explicit `--config <path>` JSON override** (or `config_path=...`).
4. **Environment variable:** `ORRA_ASSET_VALIDATOR_CONFIG=/path/to/custom_validator_config.json`.
5. **Default repository config:** `OrraMetal/Engine/Config/Cooker/asset_validator_config.json` (`max_bone_influences = 8`, with backwards-compatible fallback key `max_skin_influences` if `max_bone_influences` is omitted).
6. **Hardcoded module fallback (`DEFAULT_VALIDATOR_CONFIG`):** `max_bone_influences = 8` if the default JSON file is absent on disk.

#### `normalize_skin_weights()` Exact Algorithm (`orra_blender_bridge.py:229-260`)
1. **Merge & Sanitize:** Discard negative bone indices, `NaN`/`Inf`, and weights $\le 0.0$; sum duplicate weights targeting the same bone index.
2. **Deterministic Top-$N$ Prune:** Sort remaining `(bone_idx, weight)` pairs by `(-weight, bone_idx)` (strictly deterministic tie-break on lowest bone index) and slice `top = clean[:limit]`.
3. **Slot Count Padding:** Allocate `slot_count = max(min(4, limit), len(top))` — preserving classic 4-slot packing for lightweight 1–4 influence meshes while expanding cleanly to exact `len(top)` slots (e.g., 8 or 12 slots) whenever a vertex carries more than 4 influences.
4. **Degenerate Fallback:** If `sum(top) <= 1e-8`, emit root bone `[0, ...]` with `[1.0, 0.0, ...]`.
5. **Exact Residual Compensation:** Scale `weights[idx] = w / total`, then execute `weights[0] += 1.0 - sum(weights)` so IEEE-754 float sum equals `1.0` to $< 10^{-6}$ (well inside `skin_weight_sum_tolerance = 0.005`).

> Note: `normalize_skin_weights_top4()` is retained strictly as a backwards-compatible forwarding wrapper to `normalize_skin_weights()` (`orra_blender_bridge.py:263-269`) and respects the full config-driven `max_bone_influences` ceiling rather than truncating to 4.

---

### 5.3 Recursive Nested OSL Shader Node Rejection

Metal shaders on Apple Silicon cannot execute Blender/Arnold Open Shading Language (OSL) `ShaderNodeScript` nodes without silently forcing CPU fallback or breaking look-dev parity. Both bridges and validators enforce hard failure (`BridgeValidationError` / `ValidationErrorCode::ForbiddenOslShaderNode`) across arbitrary node-group nesting depths:

| Tool / Runtime | Traversal Mechanism | Rejected Node Types (`type` / `bl_idname` / `nodeType`) |
|---|---|---|
| **Blender Bridge** (`orra_blender_bridge.py:207, 872`) | `_collect_blender_shader_nodes_recursive()` walks `mat.node_tree.nodes` and recurses into every `ShaderNodeGroup` (`nd.node_tree`), recording full slash-delimited `group_path` (e.g., `"SkinGroup/NestedSubGroup"`). Checked in `finalize_canonical_asset()` and `build_orck_bundle_from_interchange()`. | `FORBIDDEN_OSL_NODE_TYPES = {"ShaderNodeScript", "OSL", "OslScriptNode"}` |
| **Maya Bridge** (`orra_maya_bridge.py:67, 324`) | `_collect_maya_upstream_shader_nodes()` performs visited-set DFS over `cmds.listConnections(node, source=True, destination=False)` from every `shadingEngine.surfaceShader` root. Checked in `convert_maya_raw_scene_to_canonical()`. | `MAYA_FORBIDDEN_OSL_TYPES = {"ShaderNodeScript", "OSL", "OslScriptNode", "aiOslShader", "OSLShader", "oslShader"}` |
| **CLI Validator** (`validate-cooked-assets.py:63, 167-184`) | Unconditionally audits every `shader_nodes` entry in every material (`reject_osl` cannot disable the guard per `AGENTS.md`). | `ALL_FORBIDDEN_OSL` (all 6 types above) |
| **C++ `AssetValidator`** (`AssetValidator.hpp:397-414`) | Audits `MaterialAuditRecord::nodes` when `cfg_.rejectOslShaderNodes == true`. | `{"ShaderNodeScript", "OSL", "OslScriptNode"}` *(see Discrepancy #5 in Section 9)* |

---

### 5.4 Canonical `.orra_asset.json` Interchange Schema & DCC Mapping

Every exported `.orra_asset.json` contains top-level provenance (`schema_version: 1`, `asset_name`, `asset_uuid`, `source_dcc`, `source_file`, `max_bone_influences`, `coordinate_system`, `channel_hashes`, `content_sha256`) plus the **7 hashed `SYNC_CHANNELS`**:

| Channel (`SYNC_CHANNELS`) | Blender 4.x+ Extraction Source | Autodesk Maya Extraction Source | Key Schema Fields |
|---|---|---|---|
| `materials` | `obj.data.materials[0]`, `ShaderNodeBsdfPrincipled` (`Base Color`, `Roughness`, `Metallic`), recursive `ShaderNodeGroup` audit | `shadingEngine.surfaceShader`, attrs `baseColor`/`color`, `specularRoughness`/`roughness`, `metalness`, upstream graph walk | `name`, `uuid`, `base_color[4]`, `roughness`, `metallic`, `flags`, `shader_nodes[{name, type, group_path}]` |
| `meshes` | Evaluated depsgraph `to_mesh()`, `calc_loop_triangles()`, `calc_tangents()`, vertex groups $\to$ bones, `shape_keys` (`> 1e-5 cm` sparse deltas), custom prop `orra_closed_mesh` | `MFnMesh` (`kWorld` points/normals/tangents, `getUVs`, `getTriangles`), `MFnSkinCluster.getWeights` (`> 1e-6`), `blendShape` `inputPointsTarget` / `inputComponentsTarget` | `name`, `uuid`, `material_slot`, `closed`, `positions`, `normals`, `tangents`, `uvs`, `indices`, `skin_weights[{bones, weights}]`, `blendshapes[{name, sparse_deltas}]` |
| `skeleton` | Topological DFS over `ARMATURE` `data.bones`; custom props `orra_joint_kind`, `orra_swing_{y,z}_rad`, `orra_twist_{min,max}_rad`, `orra_hinge_{min,max}_rad` | Topological DFS over `cmds.ls(type="joint")`; `MFnTransform` local T/R/S; `transformLimits(rx/ry/rz)` (deg $\to$ rad); custom attr `orraJointKind` | `bones[{name, parent, bind_pos, bind_rot, bind_scale, joint_kind, limits}]` |
| `rbf_correctives` | Custom JSON property `armature_obj["orra_rbf_solvers_json"]` | `cmds.ls(type="poseInterpolator")` `.driver`, `.pose[i].poseName`, `.pose[i].poseRotation` | `[{name, kernel, radius, driver_bones, poses[{name, driver_rots, targets}]}]` |
| `groom` | Evaluated `CURVES` (`ev.data.curves`) and `CURVE` (`ev.data.splines`, Bézier & NURBS) with `>= 2` control points | `cmds.ls(type="nurbsCurve", noIntermediate=True)` `spans + degree` CVs in world space | `{expected_strand_count, strands[{points, widths}]}` |
| `sockets` | `EMPTY` objects named `SOCKET_*` or custom prop `orra_socket == True` (`matrix_local.decompose()`) | `locator` transforms named `SOCKET_*` or custom attr `orraSocket == True` (note: live Maya emits identity `local_rot`, see Section 9) | `[{name, parent_bone, local_pos, local_rot}]` |
| `colliders` | `MESH` objects named `COL_*` or custom prop `orra_collider == True` (world-space OBB center & half-extents) | `mesh` transforms named `COL_*` or custom attr `orraCollider == True` (`exactWorldBoundingBox` OBB, or `capsule` in raw/standalone) | `[{name, bone, shape ("obb"|"capsule"), ...}]` |

---

### 5.5 `LiveSyncPublisher` Atomic Manifest & `AF_UNIX` Hot-Reload Protocol

`LiveSyncPublisher` (`orra_blender_bridge.py:754-833`) enables sub-second incremental artist iteration without stalling or exposing partial writes to a running OrraMetal engine:

1. **Per-Channel SHA-256 Diffing:** `compute_channel_hashes()` serializes each of the 7 `SYNC_CHANNELS` with canonical JSON (`sort_keys=True, separators=(",", ":"), allow_nan=False`) and hashes with SHA-256. `overall content_sha256` is the SHA-256 of the sorted `channel_hashes` dictionary.
2. **Zero-Noise Skip:** If `changed == []` and `self._sequence > 0`, `publish()` returns immediately with `skipped_unchanged: True` without incrementing `sequence`, touching disk, or pinging the socket.
3. **Crash-Safe Atomic Manifest Write:** Writes `orra_live_sync.json` via `tempfile.mkstemp(prefix=".orra_sync_", suffix=".tmp", dir=sync_dir)` $\to$ `json.dump(...)` $\to$ `fh.flush()` $\to$ `os.fsync(fh.fileno())` $\to$ `os.replace(tmp_name, manifest_path)`, cleaning up the temp file on any exception.
4. **Low-Latency `AF_UNIX` Push:** If `socket_path` is provided and exists, connects via `socket.AF_UNIX` / `socket.SOCK_STREAM` (`settimeout(0.5)`) and transmits one newline-delimited compact JSON manifest line (`OSError` is swallowed cleanly so offline DCC saves never fail when the engine is closed).

```mermaid
sequenceDiagram
    participant Artist as Artist (Blender / Maya)
    participant Bridge as DCC Bridge (depsgraph / scriptJob)
    participant Norm as Finalizer (OSL Guard + Skin Norm + ORCK)
    participant Pub as LiveSyncPublisher
    participant Disk as Filesystem (sync_dir)
    participant Sock as OrraMetal Engine (AF_UNIX Listener)

    Artist->>Bridge: Move weapon_r socket (+5 cm Z)
    Bridge->>Bridge: Throttle check (Blender 0.25 s) / scriptJob event
    Bridge->>Norm: extract scene -> finalize_canonical_asset()
    Norm->>Norm: Reject nested OSL / compute 7 channel SHA-256 hashes
    Norm->>Disk: Write <stem>.orra_asset.json + <stem>.orracook
    Norm->>Pub: publish(canonical, interchange_path, bundle_path)
    Pub->>Pub: Diff 7 channel_hashes -> changed_channels = ["sockets"]
    alt No channel changed (sequence > 0)
        Pub-->>Bridge: {skipped_unchanged: true, sequence: N}
    else One or more channels changed
        Pub->>Disk: mkstemp(.orra_sync_*.tmp) + json.dump + flush + os.fsync
        Pub->>Disk: os.replace(tmp, orra_live_sync.json) [atomic rename]
        Pub->>Sock: AF_UNIX SOCK_STREAM connect (0.5 s timeout) + JSON line
        Sock->>Sock: Parse changed_channels -> reload ONLY sockets channel!
        Pub-->>Bridge: {sequence: N+1, changed_channels: ["sockets"], skipped_unchanged: false}
    end
```

#### Interactive Live-Sync Lifecycles (Blender N-Panel & Maya `scriptJob`)

```mermaid
stateDiagram-v2
    [*] --> Registered: Blender register() / Maya initializePlugin()
    Registered --> Idle: UI Panel Ready (ORRA_PT_bridge_panel / OrraMetalMayaBridgeWin)
    Idle --> OneShotExport: Click Export to OrraMetal
    OneShotExport --> Idle: Export OK (INFO / inViewMessage) or OSL Error (CANCELLED)
    Idle --> LiveSyncArmed: Toggle Live-Sync ON
    state LiveSyncArmed {
        [*] --> Watching
        Watching --> Throttled: Blender depsgraph_update_post (< 0.25 s since last push)
        Throttled --> Watching: Drop burst event
        Watching --> Extracting: Blender (>= 0.25 s) or Maya scriptJob (DagObjectCreated / SelectionChanged / NameChanged)
        Extracting --> Hashing: Valid scene (no OSL nodes)
        Extracting --> Watching: Validation / extraction warning logged
        Hashing --> Watching: All 7 SHA-256 hashes unchanged (skipped_unchanged = true)
        Hashing --> Publishing: >= 1 channel changed -> atomic orra_live_sync.json + AF_UNIX push
        Publishing --> Watching: sequence incremented
    }
    LiveSyncArmed --> Idle: Toggle Live-Sync OFF (remove handler / kill scriptJobs)
    Idle --> [*]: unregister() / uninitializePlugin()
```

---

### 5.6 Blender & Maya Bridge CLI Flag Reference

#### Blender Bridge (`Tools/BlenderBridge/orra_blender_bridge.py`)
Arguments after `--` when launched via `blender --background <file.blend> --python ... -- <args>` (or directly via `python3`):

| Flag | Type | Default | Description |
|---|---|---|---|
| `--asset-name` | `str` | `"character_asset"` | Canonical asset name and UUIDv5 seed |
| `--output` | `Path` | *(required)* | Output stem: emits `<stem>.orra_asset.json` and `<stem>.orracook` |
| `--live-sync-dir` | `Path` | `""` | Optional directory for atomic `orra_live_sync.json` manifest |
| `--socket-path` | `Path` | `""` | Optional `AF_UNIX` `SOCK_STREAM` path for instant hot-reload notifications |
| `--config` | `Path` | `""` | Optional `asset_validator_config.json` override path |
| `--max-influences` | `int` | `None` | Override `max_bone_influences` (takes precedence over `--config`) |
| `--selected-only` | flag | `False` | Export only currently selected Blender objects |
| `--standalone-demo` | flag | `False` | Synthesize standalone closed skinned character without `bpy` (also auto-selected if `bpy` is absent) |

#### Autodesk Maya Bridge (`Tools/MayaBridge/orra_maya_bridge.py`)
Launched via `mayapy Tools/MayaBridge/orra_maya_bridge.py ...` or standalone `python3`:

| Flag | Type / Choices | Default | Description |
|---|---|---|---|
| `--scene` | `Path` | `""` | Maya `.ma`/`.mb` scene to open in `mayapy` batch mode (`cmds.file(..., open=True, force=True)`) |
| `--asset-name` | `str` | `"character_asset"` | Canonical asset name and UUIDv5 seed |
| `--output` | `Path` | *(required)* | Output stem: emits `<stem>.orra_asset.json` and `<stem>.orracook` |
| `--target-unit` | `cm \| m` | `"cm"` | Output canonical linear unit |
| `--maya-unit` | `cm \| m \| mm \| in \| ft` | `"cm"` | Simulated Maya linear unit for `--standalone-demo` *(see Section 9 regarding `"yd"`)* |
| `--live-sync-dir` | `Path` | `""` | Optional live-sync manifest directory |
| `--socket-path` | `Path` | `""` | Optional `AF_UNIX` hot-reload socket path |
| `--config` | `Path` | `""` | Optional `asset_validator_config.json` override path |
| `--max-influences` | `int` | `None` | Override `max_bone_influences` per vertex |
| `--selected-only` | flag | `False` | Export only selected Maya DAG nodes |
| `--standalone-demo` | flag | `False` | Emit standalone Y-up Maya fixture without Maya runtime |

---

## 6. Automated Asset Integrity Auditor (`AssetValidator.hpp` & `Tools/validate-cooked-assets.py`)

OrraMetal enforces identical **zero-silent-drop validation** in two synchronized implementations:
- **C++20 Runtime/Cook-Time Auditor:** `engine::cooker::AssetValidator` in [AssetValidator.hpp](../../Cooker/AssetValidator.hpp) (audits `AssetPackage` containing `MaterialAuditRecord`, `MeshAuditRecord`, `SkeletonData`, `JointConstraint`, `CorrectiveTargetRecord`, `GroomStrandRecord`, and binary `ORCK` bytes).
- **Native CLI & Artist Frontend (`Tools/orra validate`):** [AssetCookerFrontends.hpp](../../Cooker/AssetCookerFrontends.hpp) invoked via [OrraCli.mm](../../CLI/OrraCli.mm) and [Tools/orra](../../../../Tools/orra) (audits `.orra_asset.json` interchange files, `.orracook`/`.orck` binary bundles, and all 18 deliberate-omission canaries with zero Python).

### 6.1 `AssetValidatorConfig` Reference (`OrraMetal/Engine/Config/Cooker/asset_validator_config.json`)

Loaded in C++ via `AssetValidatorConfig::loadDefaultConfig(registry)` (`"Cooker/AssetValidator"`) and in Python via `load_asset_validator_config(config_path)`:

| JSON Key | C++ Field | Type | Default | C++ Valid Range | Semantics |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | Must equal `1` | Strict schema version check |
| `max_meshlet_vertices` | `maxMeshletVertices` | `uint32_t` | `64` | `[3, 256]` | Max vertices per meshlet (`MeshletVertexCapExceeded`) |
| `max_meshlet_triangles` | `maxMeshletTriangles` | `uint32_t` | `124` | `[1, 65535]` | Max triangles per meshlet (`MeshletTriangleCapExceeded`, aligned with `AssetCookerConfig`) |
| `max_bone_influences` *(legacy alias: `max_skin_influences`)* | `maxBoneInfluences` | `uint32_t` | `8` | `[1, 65535]` | Max active non-zero bone influences per vertex (`SkinInfluenceOverflow`) |
| `skin_weight_sum_tolerance` | `skinWeightSumTolerance` | `float` | `0.005` | `[1e-6, 0.5]` | Max allowed `abs(sum(weights) - 1.0)` (`SkinWeightUnnormalized`) |
| `normal_length_tolerance` | `normalLengthTolerance` | `float` | `0.02` | `[1e-5, 1.0]` | Max allowed `abs(length(normal) - 1.0)` (`ZeroLengthNormal`) |
| `min_triangle_area_cm2` | `minTriangleAreaCm2` | `float` | `1e-6` | `[0.0, 100.0]` | Minimum non-degenerate triangle area in $\text{cm}^2$ (`DegenerateTriangle`) |
| `min_bone_length_cm` | `minBoneLengthCm` | `float` | `0.05` | `[0.0, 1000.0]` | Minimum non-root bone local `bind_pos` magnitude in cm (`ZeroLengthBone`) |
| `meshlet_bounds_tolerance_cm` | `meshletBoundsToleranceCm` | `float` | `0.01` | `[0.0, 100.0]` | Slack added to `boundRadius` for containment check (`MeshletBoundsContainmentFailed`) |
| `reject_open_edges_on_closed_meshes` | `rejectOpenEdgesOnClosedMeshes` | `bool` | `true` | `true \| false` | Fail with `OpenBoundaryEdge` if a mesh marked `closed` has edges shared by only 1 triangle |
| `reject_non_manifold_edges` | `rejectNonManifoldEdges` | `bool` | `true` | `true \| false` | Fail with `NonManifoldEdge` if any undirected edge is shared by $> 2$ triangles |
| `reject_orphan_bundle_assets` | `rejectOrphanBundleAssets` | `bool` | `true` | `true \| false` | Fail with `BundleOrphanAsset` for bundle assets unreachable from root UUIDs |
| `reject_osl_shader_nodes` | `rejectOslShaderNodes` | `bool` | `true` | `true \| false` | Fail with `ForbiddenOslShaderNode` if any material node graph contains an OSL node |

---

### 6.2 Exhaustive 33-Code `ValidationErrorCode` Reference Catalog

Every issue recorded in `ValidationReport::issues` carries `{code, severity (Warning=0 | Error=1), assetName, detail, elementIndex}` and exports cleanly via `ValidationReport::toJson()` / `to_dict()`.

| Numeric ID | Enumerator / JSON Name | Domain | Exact Trigger Condition | C++ | Python CLI |
|---:|---|---|---|:---:|:---:|
| `0` | `None` | Sentinel | No error | Yes | — |
| `100` | `EmptyMesh` | Mesh | `vertices.empty()`, `indices.size() < 3`, or `indices.size() % 3 != 0` | Yes | Yes |
| `101` | `NonFinitePosition` | Mesh | Any `NaN` or `Inf` in vertex position `(x, y, z)` | Yes | Yes |
| `102` | `NonFiniteNormal` | Mesh | Missing or `NaN`/`Inf` in vertex normal | Yes | Yes |
| `103` | `ZeroLengthNormal` | Mesh | `len(normal) < 1e-5` or `abs(len(normal) - 1.0) > normalLengthTolerance` | Yes | Yes |
| `104` | `NonFiniteUv` | Mesh | `NaN`/`Inf` (or `< 2` floats in JSON) in vertex UV | Yes | Yes |
| `105` | `IndexOutOfRange` | Mesh / ORCK | Triangle vertex index `>= vertexCount`, or meshlet `vertexOffset`/`primitiveOffset` out of range | Yes | Yes |
| `106` | `DegenerateTriangle` | Mesh | Repeated triangle vertices (`i0==i1` etc.) or `0.5 * length(cross(p1-p0, p2-p0)) < minTriangleAreaCm2` | Yes | Yes |
| `107` | `InvertedWinding` | Mesh | Mesh marked closed with `openEdges == 0` and $6 V = \sum p_0 \cdot (p_1 \times p_2) < -10^{-4}$ | Yes | Yes |
| `108` | `NonManifoldEdge` | Mesh | Undirected edge `(min(a,b), max(a,b))` appears in $> 2$ triangles (`rejectNonManifoldEdges`) | Yes | Yes |
| `109` | `OpenBoundaryEdge` | Mesh | Closed mesh has $\ge 1$ undirected edge appearing in exactly $1$ triangle (`rejectOpenEdgesOnClosedMeshes`) | Yes | Yes |
| `110` | `UnboundMaterialSlot` | Mesh / ORCK | Vertex, triangle, mesh, or meshlet `materialSlot >= materialSlotCount` (when `materialSlotCount > 0`) | Yes | Yes |
| `111` | `MeshletVertexCapExceeded` | Meshlet | `ml.vertexCount == 0` or `ml.vertexCount > maxMeshletVertices` | Yes | Yes |
| `112` | `MeshletTriangleCapExceeded` | Meshlet | `ml.triangleCount == 0` or `ml.triangleCount > maxMeshletTriangles` | Yes | Yes |
| `113` | `MeshletBoundsContainmentFailed` | Meshlet | Non-finite/negative `boundRadius`, or any meshlet vertex has `dist(v, boundCenter) > boundRadius + meshletBoundsToleranceCm` | Yes | Yes |
| `114` | `ForbiddenOslShaderNode` | Material | Any shader node matches forbidden OSL set (including nested groups) when `rejectOslShaderNodes` is `true` | Yes (3 types) | Yes (6 types) |
| `200` | `EmptySkeleton` | Rig | `boneCount == 0` (or in C++, `bindPos`/`bindRot`/`bindScale` size mismatch) | Yes | Yes |
| `201` | `BoneHierarchyCycle` | Rig | Self-parented bone (`p == i`) or parent pointer chain revisits `i` within `<= boneCount` hops | Yes | Yes |
| `202` | `InvalidBoneParent` | Rig | Root bone (`i == 0`) has `parent != -1`, non-root bone has `parent < 0 || parent >= boneCount`, or C++ constraint `boneIndex >= boneCount` | Yes | Yes |
| `203` | `ZeroLengthBone` | Rig | Non-root bone (`i > 0`) has `length(bind_pos) < minBoneLengthCm` | Yes | Yes |
| `204` | `JointLimitInverted` | Rig | Hinge `hingeMinRad > hingeMaxRad`, `twistMinRad > twistMaxRad`, or `swingLimitYRad < 0 \|\| swingLimitZRad < 0` | Yes | Yes |
| `205` | `SkinWeightUnnormalized` | Skinning | Missing weight record, mismatched `bones`/`weights` lengths, negative/`NaN` weight, or `abs(sum - 1.0) > skinWeightSumTolerance` | Yes | Yes |
| `206` | `SkinInfluenceOverflow` | Skinning | `max(activeCount, raw_influence_count) > maxBoneInfluences` | Yes | Yes |
| `207` | `SkinBoneIndexOutOfRange` | Skinning | Any positive-weight influence references `boneIdx < 0` or `boneIdx >= skeletonBoneCount` | Yes | Yes |
| `208` | `MissingCorrectiveTarget` | Correctives | Referenced RBF target name absent from exported blendshape table | Yes | Yes |
| `209` | `CorrectiveVertexCountMismatch` | Correctives | C++ `CorrectiveTargetRecord::baseVertexCount != pkg.meshes[targetMeshIndex].mesh.vertices.size()` | Yes | *(sparse JSON)* |
| `210` | `DroppedGroomStrands` | Groom | `expectedGroomStrandCount > 0` and `actualStrands < expectedGroomStrandCount` | Yes | Yes |
| `211` | `EmptyGroomStrand` | Groom | Any groom strand contains `< 2` control points | Yes | Yes |
| `300` | `BundleHeaderCorrupt` | ORCK | Truncated header, unaligned buffer, bad magic, wrong version, size mismatch, invalid section/mesh/mip in `CookBundleView::open` | Yes | Yes |
| `301` | `BundleCrcMismatch` | ORCK | IEEE-802.3 CRC32 mismatch (`CookError::CorruptChecksum`) | Yes | Yes |
| `302` | `BundleDependencyCycle` | ORCK | 3-color DFS detects back-edge cycle in Section 1 dependency graph | Yes | Yes |
| `303` | `BundleMissingDependency` | ORCK | Dependency edge `fromUuid`/`toUuid`, or declared root asset UUID, missing from Section 0 `CookAssetRecord` table | Yes | Yes |
| `304` | `BundleOrphanAsset` | ORCK | Asset in Section 0 unreachable via DFS from root assets (`rejectOrphanBundleAssets`; CLI defaults roots to all `ASSET_KIND_MESH` entries if omitted) | Yes | Yes |

---

### 6.3 Deliberate-Omission Canary Harness (11 C++ Canaries vs. 18 Python CLI Canaries)

Both validators include a self-proving **Deliberate-Omission Canary Suite** that first asserts `baselineValid == true` on a clean asset package, then applies one isolated corruption at a time and proves the validator rejects it with the **exact** expected `ValidationErrorCode` (`allCaught() == true`). Across C++ (`11/11 PASS`) and Python CLI (`18/18 PASS`), **19 unique single-channel defect injections** covering **16 distinct `ValidationErrorCode`s** are verified automatically:

| Canary Name | Mutated Channel & Exact Injection | Expected `ValidationErrorCode` | C++ (`AssetValidator.hpp`) | Python CLI (`validate-cooked-assets.py`) |
|---|---|---|:---:|:---:|
| `strip_skin_weights` | Clears vertex 0 skin weights to all `0.0` | `SkinWeightUnnormalized` (`205`) | Yes (#1) | Yes (#1) |
| `overflow_skin_influences` | Assigns `maxBoneInfluences + 1` equal normalized weights (`1 / (N+1)`) to vertex 0 | `SkinInfluenceOverflow` (`206`) | Yes (#2) | Yes (#2 / `1b`) |
| `corrupt_vertex_normal_nan` | Sets vertex 0 `normal.x = NaN` | `NonFiniteNormal` (`102`) | Yes (#3) | Yes (#5) |
| `invert_mesh_winding` | Swaps `(i1, i2)` on every triangle of closed mesh 0 | `InvertedWinding` (`107`) | Yes (#4) | Yes (#9) |
| `shrink_meshlet_bounding_sphere` | Shrinks `meshlets[0].boundRadius = 0.0001f` | `MeshletBoundsContainmentFailed` (`113`) | Yes (#5) | *(checked in `validate_orck_bundle`)* |
| `drop_rbf_corrective_target` | Pops last corrective target / clears `blendshapes` | `MissingCorrectiveTarget` (`208`) | Yes (#6) | Yes (#3) |
| `unbind_material_slot` | Sets `materialSlot` past `materials.size()` (`size + 3` in C++, `99` in CLI) | `UnboundMaterialSlot` (`110`) | Yes (#7) | Yes (#4) |
| `inject_nested_osl_shader_node` | Appends `ShaderNodeScript` inside `"Root/SkinGroup/SubGroup"` / `"SkinGroup/NestedSubGroup"` | `ForbiddenOslShaderNode` (`114`) | Yes (#8) | Yes (#8) |
| `invert_joint_limit` | Sets `hingeMin > hingeMax` or `twistMin > twistMax` (`1.2 > -1.2`) | `JointLimitInverted` (`204`) | Yes (#9) | Yes (#6) |
| `drop_groom_strands` | Pops one strand below `expectedGroomStrandCount` | `DroppedGroomStrands` (`210`) | Yes (#10) | Yes (#7) |
| `bone_hierarchy_cycle` | Sets bone 1 parent to bone 2 (`1 -> 2 -> 1` cycle) | `BoneHierarchyCycle` (`201`) | *(checked in `validateSkeleton`)* | Yes (#10) |
| `corrupt_orck_bundle_crc` | Flips last byte of `.orracook` (`^= 0x5A`) | `BundleCrcMismatch` (`301`) | Yes (#11) | Yes (#11) |
| `inject_orck_dependency_cycle` | Re-packs `.orracook` with valid CRC32 and 2-edge `mesh -> mat -> mesh` cycle | `BundleDependencyCycle` (`302`) | *(checked in `validateCookedBundle`)* | Yes (#12) |
| `strip_all_skin_weights` | Clears entire `skin_weights` array on rigged mesh 0 | `SkinWeightUnnormalized` (`205`) | *(checked in `validateMesh`)* | Yes (#13) |
| `strip_skeleton_from_skinned` | Removes `skeleton` block while mesh 0 carries `skin_weights` | `EmptySkeleton` (`200`) | *(checked in `validateMesh`)* | Yes (#14) |
| `strip_all_materials` | Clears `materials` table while mesh 0 references a `material_slot` | `UnboundMaterialSlot` (`110`) | *(checked in `validateMesh`)* | Yes (#15) |
| `corrupt_orck_assets_offset_oob` | Sets `assetsOffset = len(blob) + 4096` in ORCK header with recomputed valid CRC32 | `BundleHeaderCorrupt` (`300`) | *(checked in `validateCookedBundle`)* | Yes (#16) |
| `corrupt_orck_pidx_offset_oob` | Sets `primitiveIndicesOffset = len(blob) + 128` in ORCK header with recomputed valid CRC32 | `BundleHeaderCorrupt` (`300`) | *(checked in `validateCookedBundle`)* | Yes (#17) |
| `corrupt_orck_vertex_position_nan` | Injects `float("nan")` into vertex 0 X at `verticesOffset` inside CRC-valid ORCK bundle | `NonFinitePosition` (`101`) | *(checked in `validateMesh`)* | Yes (#18) |
| **Total Active Canaries** | **19 unique deliberate-omission checks (16 distinct error codes) across C++ + CLI combined** | **100% catch rate required (`11/11` C++, `18/18` CLI)** | **11** | **18** |

---

### 6.4 Cook Validator Failure Triage Decision Tree

```mermaid
flowchart TD
    FAIL["Validator Failed (returncode != 0 or report.passed == false)"] --> CAT{"Check ValidationErrorCode Range"}

    CAT -- "100..114 (Mesh / Material)" --> M1{"Code == 114 ForbiddenOslShaderNode?"}
    M1 -- Yes --> FIX_OSL["Open DCC shader graph -> inspect group_path -> replace ShaderNodeScript / aiOslShader with native PBR nodes"]
    M1 -- No --> M2{"Code 107..109 (Winding / Manifold / Open Edge)?"}
    M2 -- Yes --> FIX_TOPO["Recalculate outward normals, weld open seams, remove >2-face edges, or set orra_closed_mesh=false on open cloth/cards"]
    M2 -- No --> M3{"Code 111..113 (Meshlet Caps / Bounds)?"}
    M3 -- Yes --> FIX_ML["Verify asset_cooker_config.json vs asset_validator_config.json limits (<=256v ABI) and rebuild meshlets via Ritter refinement"]
    M3 -- No --> FIX_ATTR["Inspect vertex index elementIndex: fix NaN/Inf pos/norm/UV, degenerate tris, or missing material slot"]

    CAT -- "200..211 (Rig / Skin / Corrective / Groom)" --> R1{"Code 205..207 (Skinning)?"}
    R1 -- "206 SkinInfluenceOverflow" --> FIX_INF["Check max_bone_influences in asset_validator_config.json (default 8) or pass --config / --max-influences N if hero rig uses 12+"]
    R1 -- "205 / 207" --> FIX_WT["Re-export via normalize_skin_weights() and verify skeleton bone ordering matches vertex group / skinCluster indices"]
    R1 -- No --> R2{"Code 208..209 (RBF Correctives)?"}
    R2 -- Yes --> FIX_RBF["Export missing shape key / blendShape target and verify modifier stack preserves base vertex count"]
    R2 -- No --> R3{"Code 210..211 (Groom)?"}
    R3 -- Yes --> FIX_GRM["Check evaluated CURVES / nurbsCurve visibility, prune <2-point stubs, verify expected_strand_count"]
    R3 -- No --> FIX_RIG["Break bone parent cycle, eliminate <0.05 cm non-root zero-length bones, fix inverted hinge/twist/swing limits"]

    CAT -- "300..304 (Cooked ORCK Bundle)" --> B1{"Code == 301 BundleCrcMismatch?"}
    B1 -- Yes --> FIX_CRC["File truncated, modified post-cook, or non-atomic write raced reader -> re-cook and check storage/transfer integrity"]
    B1 -- No --> B2{"Code 302..303 (DAG Cycle / Missing Dep)?"}
    B2 -- Yes --> FIX_DAG["Break circular asset reference or ensure referenced texture/material UUID was emitted into Section 0"]
    B2 -- No --> B3{"Code == 304 BundleOrphanAsset?"}
    B3 -- Yes --> FIX_ORPH["Link unreferenced material/texture to a root mesh asset, or pass --allow-orphans for standalone library packs"]
    B3 -- No --> FIX_HDR["Code 300 BundleHeaderCorrupt: verify ORCK magic, v1 schema, 8-byte buffer alignment, and section bounds"]
```

---

### 6.5 `Tools/validate-cooked-assets.py` CLI Reference & Capability Scaling Chart

| Flag | Type | Default | Description |
|---|---|---|---|
| `--interchange` | `Path` | `""` | Validate a `.orra_asset.json` file exported by Blender or Maya |
| `--bundle` | `Path` | `""` | Validate a `.orracook` binary `ORCK` bundle |
| `--config` | `Path` | `""` | Override `asset_validator_config.json` path |
| `--max-influences` | `int` | `None` | Override `max_bone_influences` (supersedes `--config`) |
| `--run-canaries` | flag | `False` | Execute the built-in 18-canary deliberate-omission suite (uses `--interchange` as baseline if provided, else synthesizes `"canary_rig"`) |
| `--json-report` | `Path` | `""` | Write structured JSON report (`validation` and/or `canaries`) to disk |
| `--allow-orphans` | flag | `False` | Override `reject_orphan_bundle_assets = false` for standalone material/texture library bundles |

> If neither `--interchange`, `--bundle`, nor `--run-canaries` is provided, the CLI defaults to running the full 18-canary self-check suite (`18/18 PASS`) and returns exit code `0` iff `all_caught == true`.

```mermaid
xychart-beta
    title "OrraMetal Cooker & Validator Verified Defaults, Canaries & Test Fixtures"
    x-axis ["Def Meshlet V", "ABI Max V", "Def Meshlet T", "C++ Canaries", "Py Canaries", "12w Hero Rig", "Test Rig Bones"]
    y-axis "Count (Verified Live Disk Limits & Test Fixtures)" 0 --> 420
    bar [64, 256, 124, 11, 18, 12, 400]
```

*(Note: Both `AssetCookerConfig::max_meshlet_triangles` and `AssetValidatorConfig::max_meshlet_triangles` allow up to `65,535`, `AssetValidatorConfig::max_bone_influences` allows up to `65,535`, and bundle-wide counts `max_assets`/`max_meshlets`/`max_vertices_per_bundle` are `0 = unbounded`; the chart above plots the interactive default, canary-suite, and test-fixture band `0..420` to keep all seven bars legible.)*

---

## 7. Production Recipes (C++20 Runtime, Studio Artist Workflows & CI Gating)

### Recipe 1: Zero-Copy C++20 `ORCK` Bundle Open & Direct `GpuVisibility::QueryInstance` Submission

```cpp
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Core/Config.hpp"

#include <cstdio>
#include <span>
#include <vector>

bool ingestCookedBundleIntoVisibility(
    engine::core::ConfigRegistry& registry,
    std::span<const uint8_t> mappedOrckBytes, // MUST be 8-byte aligned (e.g. mmap / aligned buffer)
    simd_int3 objectWorldCellM,
    simd_float3 objectLocalOffsetCm,
    uint32_t objectIndex,
    std::vector<engine::render::visibility::QueryInstance>& outVisibilityQueue )
{
    using namespace engine::cooker;

    // 1. Load config-backed ceilings from Engine/Config/Cooker/asset_cooker_config.json.
    auto cfgRes = AssetCookerConfig::loadDefaultConfig( registry );
    if ( !cfgRes ) {
        std::fprintf( stderr, "Failed to load AssetCookerConfig\n" );
        return false;
    }

    // 2. Zero-copy, zero-allocation open + IEEE-802.3 CRC32 + meshlet/mip verification.
    auto viewRes = CookBundleView::open( mappedOrckBytes, *cfgRes.value() );
    if ( !viewRes ) {
        std::fprintf( stderr, "CookBundleView::open rejected bundle (CookError=%u)\n",
                      static_cast<unsigned>( viewRes.error() ) );
        return false;
    }

    const CookBundleView& bundle = viewRes.value();
    const auto meshes = bundle.meshes();
    outVisibilityQueue.reserve( outVisibilityQueue.size() + bundle.header().meshletCount );

    // 3. Emit one GPU-visibility QueryInstance per meshlet (sphere + normal cone, zero heap allocs).
    for ( size_t meshIdx = 0; meshIdx < meshes.size(); ++meshIdx ) {
        const auto meshlets = bundle.meshletsOf( meshIdx );
        for ( const CookMeshletDesc& ml : meshlets ) {
            outVisibilityQueue.push_back( CookBundleView::makeVisibilityInstance(
                ml,
                objectWorldCellM,
                objectLocalOffsetCm,
                /*setupIndex=*/ml.materialIndex,
                /*objectIndex=*/objectIndex,
                engine::render::visibility::kVisFilterMain ) );
        }
    }
    return true;
}
```

### Recipe 2: C++20 `AssetValidator` + Built-In 11-Canary CI Regression Gate

```cpp
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/Config.hpp"

#include <cstdio>

bool runStrictAssetAuditAndCanaries(
    engine::core::ConfigRegistry& registry,
    const engine::cooker::AssetPackage& package )
{
    using namespace engine::cooker;

    auto cfgRes = AssetValidatorConfig::loadDefaultConfig( registry );
    if ( !cfgRes )
        return false;

    AssetValidator validator( *cfgRes.value() );

    // 1. Audit the actual production package (materials/OSL, skeleton, meshes, correctives, groom, ORCK).
    ValidationReport report = validator.validatePackage( package );
    if ( !report.passed ) {
        std::fprintf( stderr, "Asset validation failed (%u errors):\n%s\n",
                      report.errorCount, report.toJson().c_str() );
        return false;
    }

    // 2. Prove the validator itself catches every single deliberate single-channel omission (11 canaries).
    CanarySuiteReport canaries = validator.runOmissionCanarySuite( package );
    if ( !canaries.allCaught() ) {
        std::fprintf( stderr, "Canary regression: caught %u / %u\n",
                      canaries.caughtCanaries, canaries.totalCanaries );
        return false;
    }
    return true;
}
```

### Recipe 3: Headless Blender & `mayapy` 12-Weight / 400-Bone Hero Export + Strict CI Validation

```bash
# 1. Create a project/hero validator override JSON allowing 12 skin influences per vertex
cat > Saved/Config/hero_12w_validator_config.json <<'EOF'
{
  "schema_version": 1,
  "max_meshlet_vertices": 64,
  "max_meshlet_triangles": 124,
  "max_bone_influences": 12,
  "skin_weight_sum_tolerance": 0.005,
  "normal_length_tolerance": 0.02,
  "min_triangle_area_cm2": 1e-6,
  "min_bone_length_cm": 0.05,
  "meshlet_bounds_tolerance_cm": 0.01,
  "reject_open_edges_on_closed_meshes": true,
  "reject_non_manifold_edges": true,
  "reject_orphan_bundle_assets": true,
  "reject_osl_shader_nodes": true
}
EOF

# 2A. Export from headless Blender 4.x+
blender --background Art/Characters/Nell.blend \
  --python Tools/BlenderBridge/orra_blender_bridge.py -- \
  --asset-name nell_hero \
  --output Saved/Exports/nell_hero \
  --config Saved/Config/hero_12w_validator_config.json \
  --live-sync-dir Saved/LiveSync

# 2B. Or export the equivalent asset from headless Autodesk Maya (mayapy)
mayapy Tools/MayaBridge/orra_maya_bridge.py \
  --scene Art/Characters/Nell.mb \
  --asset-name nell_hero \
  --target-unit cm \
  --output Saved/Exports/nell_hero_maya \
  --config Saved/Config/hero_12w_validator_config.json \
  --live-sync-dir Saved/LiveSync

# 3. Run strict interchange + ORCK binary validation AND all 18 deliberate-omission canaries (`18/18 PASS`)
Tools/orra validate \
  --interchange Saved/Exports/nell_hero.orra_asset.json \
  --bundle Saved/Exports/nell_hero.orracook \
  --config Saved/Config/hero_12w_validator_config.json \
  --run-canaries \
  --json-report Saved/Reports/nell_validation.json

# 4. Run full cross-DCC parity & C++ CookBundleView round-trip test suite
python3 -m unittest OrraMetal/tests/test_dcc_bridges.py -v
```

### Recipe 4: Offline Incremental Scene Cooking (`Tools/cook_assets.py`) & Self-Test

```bash
# Cold or warm incremental cook of glTF/GLB/OBJ/PNG/PPM/RAW/.mat.json directory with Kaiser-Sinc mips
Tools/orra cook \
  --input Content/YardProps \
  --output Saved/Cooked/yard_props.orracook \
  --cache-dir Saved/Cooked/.orracache \
  --manifest Saved/Cooked/yard_props.manifest.json \
  --mip-filter kaiser

# Standalone IEEE-802.3 CRC32 & header sanity verification on an existing bundle
Tools/orra validate --input Saved/Cooked/yard_props.orracook

# Execute built-in synthetic glTF + 512-tri OBJ + PNG + PPM + GLB + DAG-cycle + CRC32 self-test
Tools/orra cook --self-test
```

### Recipe 5: Programmatic C++20 `CookBundleBuilder` Emission & Round-Trip Validation

```cpp
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

bool buildAndValidateProceduralBundle(
    const engine::core::Uuid& bundleId,
    const engine::core::Uuid& meshId,
    const engine::core::Uuid& matId,
    const engine::core::Uuid& texId,
    std::span<const engine::cooker::CookVertex> verts,
    std::span<const engine::cooker::CookMeshletDesc> meshlets,
    std::span<const uint32_t> localVertIndices,
    std::span<const uint8_t> localPrimIndices,
    std::span<const uint8_t> mip0Rgba,
    std::span<const uint8_t> mip1Rgba )
{
    using namespace engine::cooker;

    // Custom 64-byte section alignment for cache-line-aligned Apple Silicon DMA staging
    AssetCookerConfig cookerCfg{};
    cookerCfg.sectionAlignmentBytes = 64u;
    cookerCfg.verifyChecksumOnOpen = true;

    CookBundleBuilder builder( bundleId, cookerCfg );

    // 1. Add 2-level RGBA8 sRGB texture pyramid (each mip aligned to 64 B inside texelData)
    std::array<std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>, 2> mips{{
        { { 4u, 4u }, mip0Rgba },
        { { 2u, 2u }, mip1Rgba },
    }};
    builder.addTexture( "procedural_albedo", texId, 4u, 4u,
                        CookTextureFormat::Rgba8Srgb, CookMipFilter::Kaiser, mips );

    // 2. Add PBR material and wire Material -> Texture dependency edge
    const uint32_t matIdx = builder.addMaterial(
        "procedural_mat", matId, texId, engine::core::Uuid{},
        { 0.85f, 0.72f, 0.60f, 1.0f }, /*roughness=*/0.42f, /*metallic=*/0.0f, /*flags=*/0u );
    builder.addDependency( matId, texId, CookDependencyKind::Texture );

    // 3. Add mesh and wire Mesh -> Material dependency edge
    builder.addMesh( "procedural_mesh", meshId, verts, meshlets,
                     localVertIndices, localPrimIndices, matIdx );
    builder.addDependency( meshId, matId, CookDependencyKind::Material );

    // 4. Emit aligned ORCK v1 binary blob with hardware IEEE-802.3 CRC32 at offset 136
    std::vector<uint8_t> orckBytes = builder.build();

    // 5. Verify via CookBundleView::open() and AssetValidator::validateCookedBundle()
    auto viewRes = CookBundleView::open( orckBytes, cookerCfg );
    if ( !viewRes )
        return false;

    AssetValidator validator{};
    ValidationReport rep{};
    const std::array<engine::core::Uuid, 1> roots{ meshId };
    validator.validateCookedBundle( orckBytes, roots, "procedural_bundle", rep );
    return rep.passed;
}
```

### Recipe 6: Cross-Language Python $\to$ C++ `ORCK` & `ControlRig` Graph Round-Trip Verification

As exercised in [DccBridgeEngineNativeTest.mm](../../../tests/DccBridgeEngineNativeTest.mm) and [NativeCookerAndBuildPackagerTest.mm](../../../tests/NativeCookerAndBuildPackagerTest.mm), CI verifies canonical Blender/Maya parity, `ORCK` binary ABI integrity, and `ControlRig` graph ingestion purely in native C++20 via `Tools/orra`:

```bash
# 1. Run canonical DCC bridge import/cook and recursive OSL check via Tools/orra bridge
Tools/orra bridge cook <interchange.orra_asset.json> --out Saved/Roundtrip/asset.orck
Tools/orra bridge check-osl <interchange.orra_asset.json>

# 2. Validate cooked .orck bundles and run all 18 deliberate-omission canaries
Tools/orra validate --input Saved/Roundtrip/asset.orck --run-canaries
./Saved/OrraMetal/RiggingGeometryPipelineTest --validate-orck Saved/Roundtrip/asset.orck

# 3. Export C++ ControlRig graph JSON and verify native C++20 NodeGraph compiler ingestion
./Saved/OrraMetal/RiggingGeometryPipelineTest --export-control-rig-graph Saved/Roundtrip/HeroSecondaryRig.json
Tools/orra graph check Saved/Roundtrip/HeroSecondaryRig.json
```

---

## 8. Complete Programmatic C++20 & Python Library Reference + Canonical JSON Schemas

### 8.1 C++20 `AssetValidator` Data Model & Method Reference (`AssetValidator.hpp`)

#### Audit Model Structures

| Struct | Fields & Defaults | Purpose |
|---|---|---|
| `ValidationIssue` | `ValidationErrorCode code = None`, `ValidationSeverity severity = Error`, `std::string assetName{}`, `std::string detail{}`, `uint32_t elementIndex = 0u` | Single structured diagnostic entry emitted by any validator pass |
| `ValidationReport` | `bool passed = true`, `uint32_t errorCount = 0u`, `uint32_t warningCount = 0u`, `std::vector<ValidationIssue> issues` | Aggregated audit outcome; methods: `addIssue(...)`, `hasError(code)`, `toJson()` |
| `ShaderNodeAuditRecord` | `std::string nodeName{}`, `std::string nodeType{}`, `std::string groupPath{}` | Flattened shader node record capturing nested `ShaderNodeGroup` paths |
| `MaterialAuditRecord` | `std::string name{}`, `std::vector<ShaderNodeAuditRecord> nodes` | Complete shader-node list for one material |
| `MeshAuditRecord` | `std::string name{}`, `EditableMesh mesh`, `bool expectClosedManifold = true`, `bool skinned = true`, `std::vector<uint32_t> extraInfluenceCounts`, `std::vector<CookMeshletDesc> meshlets`, `std::vector<uint32_t> meshletVertexIndices`, `std::vector<uint8_t> meshletPrimitiveIndices` | Complete geometry, skinning, and meshlet package. `extraInfluenceCounts[vi]` lets DCC bridges report pre-pruning raw influence counts so silent weight truncation is caught as `SkinInfluenceOverflow`! |
| `CorrectiveTargetRecord` | `std::string name{}`, `uint32_t targetMeshIndex = 0u`, `uint32_t baseVertexCount = 0u`, `uint32_t nonZeroDeltaCount = 0u` | Blendshape corrective target cross-checked against `pkg.meshes[targetMeshIndex].mesh.vertices.size()` |
| `GroomStrandRecord` | `std::vector<V3> controlPoints` | Single hair/groom curve; must hold `>= 2` control points |
| `AssetPackage` | `packageName`, `materials`, `meshes`, `bool hasSkeleton = false`, `SkeletonData skeleton`, `jointConstraints`, `requiredCorrectiveTargets`, `correctiveTargets`, `expectedGroomStrandCount`, `groomStrands`, `cookedBundleBytes`, `rootBundleAssetUuids` | Top-level end-to-end audit container passed to `validatePackage()` and `runOmissionCanarySuite()` |
| `CanaryCheckResult` | `std::string canaryName{}`, `ValidationErrorCode expectedCode = None`, `bool caught = false`, `uint32_t totalErrorsReported = 0u` | Per-canary outcome in `CanarySuiteReport::results` |
| `CanarySuiteReport` | `bool baselineValid = false`, `uint32_t totalCanaries = 0u`, `uint32_t caughtCanaries = 0u`, `std::vector<CanaryCheckResult> results` | Suite summary; `allCaught()` returns `baselineValid && totalCanaries > 0 && caughtCanaries == totalCanaries` |

#### `AssetValidator` Methods

| Method | Signature | Audited Invariants |
|---|---|---|
| Constructor | `AssetValidator() = default;` / `explicit AssetValidator(AssetValidatorConfig cfg) noexcept` | Stores config snapshot (inspectable via `config()`) |
| `validateMaterials` | `void validateMaterials(std::span<const MaterialAuditRecord> materials, ValidationReport& report) const` | Rejects `ShaderNodeScript`, `OSL`, `OslScriptNode` across all `groupPath` values when `cfg_.rejectOslShaderNodes` is true |
| `validateMesh` | `void validateMesh(const MeshAuditRecord& rec, uint32_t materialSlotCount, uint32_t skeletonBoneCount, ValidationReport& report) const` | Audits (1) positions/normals/UVs/materialSlot/skinning weights & influence counts, (2) triangle bounds/area/signed volume/manifold & boundary edge counts, (3) meshlet caps, material slots, and strict Ritter bounding-sphere containment |
| `validateSkeleton` | `void validateSkeleton(const SkeletonData& skel, std::span<const JointConstraint> constraints, std::string_view name, ValidationReport& report) const` | Audits non-empty bind arrays, root `parent == -1`, valid parent indices, `<= n`-hop cycle detection, non-root `length(bindPos) >= minBoneLengthCm`, and `JointConstraint` hinge/twist/swing limit ordering |
| `validateCorrectivesAndGroom` | `void validateCorrectivesAndGroom(const AssetPackage& pkg, ValidationReport& report) const` | Audits `baseVertexCount` match, all `requiredCorrectiveTargets` present, `groomStrands.size() >= expectedGroomStrandCount`, and `controlPoints.size() >= 2` |
| `validateCookedBundle` | `void validateCookedBundle(std::span<const uint8_t> bundleBytes, std::span<const Uuid> rootAssets, std::string_view name, ValidationReport& report) const` | Opens via `CookBundleView::open`, checks missing dependency UUIDs, runs 3-color DFS DAG cycle check, and verifies strict reachability from `rootAssets` when `rejectOrphanBundleAssets` is enabled |
| `validatePackage` | `ValidationReport validatePackage(const AssetPackage& pkg) const` | Runs all five validators above in deterministic order and returns aggregated `ValidationReport` |
| `runOmissionCanarySuite` | `CanarySuiteReport runOmissionCanarySuite(const AssetPackage& validBaseline) const` | Clones `validBaseline` per enabled channel, injects one isolated defect at a time (up to 11 canaries), and asserts exact `ValidationErrorCode` detection |

---

### 8.2 Python Bridge, Cooker & Validator Programmatic API Reference

| Module | Function / Class | Key Parameters | Return Value / Behavior |
|---|---|---|---|
| `orra_blender_bridge` | `load_asset_validator_config(config_path=None)` | Optional JSON path override | Returns validated config `dict`; checks `ORRA_ASSET_VALIDATOR_CONFIG` env var, then repo `asset_validator_config.json`; enforces `max_bone_influences` in `[1, 65535]` |
| `orra_blender_bridge` | `default_max_bone_influences(config_path=None)` | Optional JSON path | Returns resolved `int` (default `8`) |
| `orra_blender_bridge` | `audit_shader_nodes_list(material_name, nodes)` | Material name + node dicts | Returns list of error strings for `FORBIDDEN_OSL_NODE_TYPES` |
| `orra_blender_bridge` | `validate_no_osl_in_interchange(asset)` | Canonical asset `dict` | Raises `BridgeValidationError` if any material contains an OSL node |
| `orra_blender_bridge` | `normalize_skin_weights(influences, max_influences=None, config_path=None)` | `Sequence[(bone_idx, weight)]` | Merges duplicates, sorts by `(-weight, bone_idx)`, prunes to `limit`, pads to `max(min(4, limit), len(top))`, residual-compensates `weights[0]` |
| `orra_blender_bridge` | `build_orck_bundle_from_interchange(asset, *, max_meshlet_vertices=None, max_meshlet_triangles=None, config_path=None)` | Canonical asset `dict` | Validates no OSL, builds spatial meshlets, packs byte-exact `ORCK` v1 `bytes` with offset-136 CRC32 |
| `orra_blender_bridge` | `finalize_canonical_asset(asset)` | Asset `dict` | Rejects OSL, attaches `schema_version=1`, `coordinate_system`, `asset_uuid`, 7 `channel_hashes`, and `content_sha256` |
| `orra_blender_bridge` | `LiveSyncPublisher(sync_dir, socket_path=None)` | Directory + optional `AF_UNIX` path | `.publish(asset, interchange_path, cooked_bundle_path)` diffs 7 SHA-256 channels, skips if unchanged, atomically replaces `orra_live_sync.json`, notifies socket |
| `orra_blender_bridge` | `export_canonical_asset(asset_dict, output_stem, live_sync_publisher=None, config_path=None)` | Asset + output stem | Writes `<stem>.orra_asset.json`, `<stem>.orracook`, publishes live-sync, returns paths + byte count + `content_sha256` |
| `orra_blender_bridge` | `extract_blender_scene(asset_name, unit_scale_to_cm=100.0, selected_only=False, max_influences=None, config_path=None)` | Requires `bpy` | Evaluates depsgraph meshes, recursive shader groups, topological armature, shape keys, curves, `SOCKET_*`, `COL_*` |
| `orra_blender_bridge` | `build_standalone_character_asset(asset_name="demo_character", unit_scale_from_meters=100.0, *, max_influences=None, config_path=None, bone_count=3, influences_per_vertex=2)` | Zero-`bpy` fixture generator | Synthesizes watertight closed outward-wound skinned character (supports arbitrary `bone_count`, e.g. `400`, and `influences_per_vertex`, e.g. `8`/`12`) |
| `orra_maya_bridge` | `maya_unit_scale(source_unit, target_unit="cm")` | Unit strings | Exact conversion factor across `mm/cm/m/in/ft/yd` |
| `orra_maya_bridge` | `convert_maya_point`, `convert_maya_direction`, `convert_maya_tangent`, `convert_maya_quat` | Vector/quat + `source_up_axis` | Applies proper right-handed $R_x(+90^\circ)$ when `source_up_axis == "y"` |
| `orra_maya_bridge` | `convert_maya_raw_scene_to_canonical(raw_maya_scene, target_unit="cm", max_influences=None, config_path=None)` | Raw Maya scene `dict` | Rejects `MAYA_FORBIDDEN_OSL_TYPES`, transforms all 7 channels into canonical Z-up interchange |
| `orra_maya_bridge` | `extract_maya_scene(asset_name, target_unit="cm", selected_only=False, max_influences=None, config_path=None)` | Requires Maya `cmds`/`om2`/`oma2` | Extracts live Maya joints, `MFnMesh`, `MFnSkinCluster`, `blendShape`, `poseInterpolator`, `nurbsCurve`, locators, colliders |
| `orra_maya_bridge` | `start_maya_live_sync(...)` / `stop_maya_live_sync()` | Asset, dirs, config | Registers/kills `scriptJob` watchers on `DagObjectCreated`, `SelectionChanged`, `NameChanged` |
| `validate-cooked-assets` | `validate_interchange(asset, report=None, *, config_path=None, max_influences=None, ...)` | Interchange `dict` + optional overrides | Returns `ValidationReport` checking all interchange error codes |
| `validate-cooked-assets` | `validate_orck_bundle(blob, report=None, *, config_path=None, strict_orphans=None, root_asset_uuids=None, ...)` | Raw `.orracook` `bytes` | Returns `ValidationReport` checking header, CRC32, DAG cycles, orphans, meshlet caps & bounds |
| `validate-cooked-assets` | `run_omission_canary_suite(base_asset=None, *, config_path=None, max_influences=None)` | Optional baseline asset | Executes all **18** single-channel omission canaries (`18/18 PASS`) and returns summary `dict` |
| `cook_assets` | `cook_directory(input_dir, output_bundle, cache_dir=None, manifest_out=None, mip_filter="kaiser")` | Source dir + output bundle | Runs full two-tier `IncrementalCache` pipeline, emits `.orracook`, writes JSON manifest |
| `cook_assets` | `emit_bundle(bundle_name, meshes, textures, materials, dep_edges)` / `validate_bundle(blob)` | Cooked records / `bytes` | Validates DAG acyclicity, packs 16-byte-aligned `ORCK` v1 blob, computes/verifies CRC32 |

---

### 8.3 Annotated Wire JSON Schemas (`.orra_asset.json` & `orra_live_sync.json`)

#### Atomic Live-Sync Manifest (`orra_live_sync.json` & `AF_UNIX` Line Payload)

```json
{
  "asset_name": "live_hero",
  "asset_uuid": "9c2e8a41-...",
  "changed_channels": ["sockets"],
  "channel_hashes": {
    "colliders": "7b21...",
    "groom": "3f9a...",
    "materials": "81c4...",
    "meshes": "e410...",
    "rbf_correctives": "a18c...",
    "skeleton": "49fd...",
    "sockets": "d90e..."
  },
  "content_sha256": "5c17...",
  "cooked_bundle_path": "/abs/path/Saved/Exports/live_hero.orracook",
  "interchange_path": "/abs/path/Saved/Exports/live_hero.orra_asset.json",
  "schema_version": 1,
  "sequence": 2,
  "skipped_unchanged": false,
  "source_dcc": "blender",
  "timestamp_utc": "2026-12-16T21:15:00.123456+00:00"
}
```

#### Canonical Interchange Top-Level Skeleton (`.orra_asset.json`)

```json
{
  "schema_version": 1,
  "asset_name": "rig400_12w",
  "asset_uuid": "<uuid5('asset:rig400_12w')>",
  "source_dcc": "blender",
  "source_file": "rig400_12w.blend",
  "max_bone_influences": 12,
  "coordinate_system": { "up_axis": "Z", "forward_axis": "+X", "handedness": "right", "unit": "cm" },
  "channel_hashes": { "materials": "...", "meshes": "...", "skeleton": "...", "rbf_correctives": "...", "groom": "...", "sockets": "...", "colliders": "..." },
  "content_sha256": "<sha256(sorted_channel_hashes)>",
  "materials": [
    {
      "name": "skin_pbr",
      "uuid": "<uuid5>",
      "base_color": [0.78, 0.62, 0.54, 1.0],
      "roughness": 0.42,
      "metallic": 0.0,
      "flags": 0,
      "shader_nodes": [
        { "name": "Principled BSDF", "type": "ShaderNodeBsdfPrincipled", "group_path": "" },
        { "name": "SubsurfaceMix", "type": "ShaderNodeMix", "group_path": "SkinGroup" }
      ]
    }
  ],
  "meshes": [
    {
      "name": "body_torso",
      "uuid": "<uuid5>",
      "material_slot": 0,
      "closed": true,
      "positions": [[ -18.0, -14.0, 70.0 ]],
      "normals": [[ -0.5, -0.39, -0.77 ]],
      "tangents": [[ 1.0, 0.0, 0.0, 1.0 ]],
      "uvs": [[ 0.0, 0.0 ]],
      "indices": [ 0, 2, 1 ],
      "skin_weights": [ { "bones": [0, 36, 72, 108, 144, 180, 216, 252, 288, 324, 360, 399], "weights": [0.15, "...sum==1.0"] } ],
      "blendshapes": [ { "name": "shoulder_l_up_90", "sparse_deltas": [[6, 0.0, 0.8, 1.2]] } ]
    }
  ],
  "skeleton": {
    "bones": [
      {
        "name": "pelvis", "parent": -1,
        "bind_pos": [0.0, 0.0, 90.0], "bind_rot": [0.0, 0.0, 0.0, 1.0], "bind_scale": [1.0, 1.0, 1.0],
        "joint_kind": "free",
        "limits": { "swing_y_rad": 1.5, "swing_z_rad": 1.5, "twist_min_rad": -1.5, "twist_max_rad": 1.5, "hinge_min_rad": -1.5, "hinge_max_rad": 1.5 }
      }
    ]
  },
  "rbf_correctives": [
    {
      "name": "shoulder_l_rbf", "kernel": "wendland_c2", "radius": 1.25, "driver_bones": ["shoulder_l"],
      "poses": [ { "name": "arm_up_90", "driver_rots": [[0.70710678, 0.0, 0.0, 0.70710678]], "targets": { "shoulder_l_up_90": 1.0 } } ]
    }
  ],
  "groom": { "expected_strand_count": 2, "strands": [ { "points": [[0.0, 0.0, 155.0], [-4.0, 1.0, 145.0]], "widths": [0.004, 0.0035] } ] },
  "sockets": [ { "name": "weapon_r", "parent_bone": "pelvis", "local_pos": [0.0, -18.0, 0.0], "local_rot": [0.0, 0.0, 0.0, 1.0] } ],
  "colliders": [ { "name": "col_pelvis", "bone": "pelvis", "shape": "capsule", "point_a": [0.0, 0.0, -10.0], "point_b": [0.0, 0.0, 15.0], "radius": 14.0 } ]
}
```

---

## 9. Audited Discrepancies & Troubleshooting Playbook

### 9.1 Live Code-vs-Config & Cross-Tool Discrepancies Audited on Disk

During verbatim inspection of every file in this domain, the following **9 concrete discrepancies** were identified between headers, JSON configs, docstrings, and Python tools. Engineers extending or overriding limits MUST account for these exact behaviors:

| # | Location | Live Disk Behavior vs. Expectation | Practical Impact & Workaround |
|---|---|---|---|
| **1** | `Tools/cook_assets.py:47-48, 98, 1973` vs `asset_cooker_config.json` | `Tools/cook_assets.py` hardcodes `MESHLET_MAX_VERTICES = 64`, `MESHLET_MAX_TRIANGLES = 124`, and `align_up(..., 16)`, and does **not** load `asset_cooker_config.json`. | Custom `max_meshlet_vertices` / `max_meshlet_triangles` / `section_alignment_bytes` overrides work in C++ `CookBundleView`/`CookBundleBuilder` and Blender/Maya bridges (via `asset_validator_config.json`), but `cook_assets.py` always cooks at `64v / 124t / 16 B`. |
| **2** | `AssetCooker.hpp` vs `AssetValidator.hpp:76` *(Resolved)* | Both `AssetCookerConfig::fromConfig` and `AssetValidatorConfig::fromConfig` now accept `max_meshlet_triangles` in `[1, 65535]` (aligned). `orra_blender_bridge.py:167` casts `max_meshlet_vertices`/`max_meshlet_triangles` directly to `int`. | Keep `max_meshlet_vertices <= 256` (hard `uint8_t` ABI ceiling) and `max_meshlet_triangles` in `[1, 65535]` in configs shared across C++ and Python bridges. |
| **3** | `AssetValidator.hpp:732-737` *(Resolved)* | `AssetValidator::validateCookedBundle()` now constructs `AssetCookerConfig cookerCfg{}` forwarding `cfg_.maxMeshletVertices` and `cfg_.maxMeshletTriangles` directly into `CookBundleView::open(bundleBytes, cookerCfg)`. | Custom meshlet ceilings in `AssetValidatorConfig` propagate cleanly through `validateCookedBundle()` without false `BundleHeaderCorrupt` errors. |
| **4** | `validate-cooked-assets.py:15, 600` & `AssetValidator.hpp:848-937` | `validate-cooked-assets.py` docstrings (`18-canary`) and implementation are synchronized at **18 active Python CLI canaries** (`#1`, `#1b`, `#2..#17`), while C++ `AssetValidator::runOmissionCanarySuite` runs **11 active C++ canaries** (C++ uniquely exercises `shrink_meshlet_bounding_sphere`; CLI adds `bone_hierarchy_cycle`, `inject_orck_dependency_cycle`, `strip_all_skin_weights`, `strip_skeleton_from_skinned`, `strip_all_materials`, `corrupt_orck_assets_offset_oob`, `corrupt_orck_pidx_offset_oob`, and `corrupt_orck_vertex_position_nan`). | Expect `total_canaries == 18` (`18/18 PASS`) from CLI `--run-canaries` and `totalCanaries == 11` (`11/11 PASS`) from C++ `runOmissionCanarySuite` on full packages (**19 unique checks combined**). |
| **5** | `AssetValidator.hpp:404` vs `orra_maya_bridge.py:67` & `validate-cooked-assets.py:63` | C++ `AssetValidator::validateMaterials()` checks 3 OSL types (`ShaderNodeScript`, `OSL`, `OslScriptNode`), whereas Maya bridge and Python CLI check 6 types (adding `aiOslShader`, `OSLShader`, `oslShader`) unconditionally. | Always run Maya exports through `convert_maya_raw_scene_to_canonical` or `validate-cooked-assets.py` so Arnold/Maya OSL types are caught before C++ ingestion. |
| **6** | `AssetValidator.hpp:77-80` & `orra_blender_bridge.py:117-118` | Both C++ and Python accept legacy JSON key `max_skin_influences` only as a fallback when `max_bone_influences` is absent; if both are present, `max_bone_influences` wins (and C++ `finishStrict()` would reject an unrecognized duplicate key). | Use `max_bone_influences` exclusively in new configs; never include both keys in the same JSON file. |
| **7** | `orra_blender_bridge.py:661-692` | `build_orck_bundle_from_interchange()` emits geometry, meshlets, materials, and mesh$\to$material dependency edges, leaving `textureCount = mipLevelCount = texelDataBytes = 0` and aligning strictly to `16` B using meshlet caps from `asset_validator_config.json`. | Use `Tools/cook_assets.py` (or `CookBundleBuilder::addTexture`) when baking RGBA8 Kaiser/Box texture pyramids into `.orracook` bundles. |
| **8** | `orra_maya_bridge.py:70-83, 624, 899` | (a) `MAYA_LINEAR_UNIT_TO_CM` supports `"yd"`/`"yard"`, but CLI `--maya-unit` `choices` lists only `("cm", "m", "mm", "in", "ft")`. (b) Live `extract_maya_scene()` exports locator `translate` as `local_pos` with constant identity `local_rot = [0, 0, 0, 1]` (unlike Blender's `matrix_local.decompose()` and standalone `convert_maya_raw_scene_to_canonical()`). | Author Maya sockets that require non-identity rotation via explicit bone orientation or extend `extract_maya_scene()` to query locator rotation quaternions. |
| **9** | `orra_blender_bridge.py:806-816` vs `848-853` | `LiveSyncPublisher.publish()` writes `orra_live_sync.json` via true `mkstemp` + `fsync` + `os.replace`, whereas `export_canonical_asset()` writes `.orra_asset.json` and `.orracook` via direct `write_text` / `write_bytes` before calling `publish()`. | Always trigger runtime hot-reloads from `orra_live_sync.json` (or `AF_UNIX` notifications) — never from directory watchers polling `.orracook` directly — to guarantee completed payload files. |

---

### 9.2 Troubleshooting Playbook

| Symptom / Error | Root Cause | Verification Command / Check | Resolution |
|---|---|---|---|
| `CookError::UnalignedBuffer` in `CookBundleView::open()` | Input `std::span<const uint8_t>` pointer is not 8-byte aligned (e.g., sub-slice inside an unaligned archive buffer or `std::string`). | Check `(reinterpret_cast<uintptr_t>(bytes.data()) & 7u) == 0`. | Allocate bundle backing storage with `alignas(16)` / `posix_memalign` / `mmap` or copy into an aligned `std::vector<uint64_t>` staging buffer. |
| `CookError::CorruptChecksum` / `BundleCrcMismatch` | Bundle truncated, modified without recomputing offset-136 CRC32, or read mid-write by polling `.orracook` instead of `orra_live_sync.json`. | Run `Tools/orra validate --input <file.orracook>` to print stored vs. computed CRC32. | Re-cook asset; ensure engine hot-reload watches atomic `orra_live_sync.json` or `AF_UNIX` socket. |
| `BridgeValidationError` / `ForbiddenOslShaderNode` | An artist placed a Blender `ShaderNodeScript` (even nested several levels deep inside a `ShaderNodeGroup`) or Maya `aiOslShader` / `OSLShader`. | Inspect `group_path` and node name in the error message or JSON report. | Replace OSL script nodes with native Blender Principled/Mix/Math nodes (see `AGENTS.md` Night shader rules) or native Maya/Arnold PBR nodes. |
| `SkinInfluenceOverflow` on valid hero character | Mesh uses 12 weights/vertex while validator loaded default `asset_validator_config.json` (`max_bone_influences = 8`). | Check `max_bone_influences` in `.orra_asset.json` and active config JSON. | Pass `--config <custom_config.json>` or `--max-influences 12` to both bridge export and `validate-cooked-assets.py`, or update project `asset_validator_config.json`. |
| `InvertedWinding` or `OpenBoundaryEdge` on cloth / hair cards | Non-watertight sheet mesh exported with default `closed = true` (`orra_closed_mesh` unset) or negatively scaled transform without applied scale. | Check `open_edges` count and `signed_vol6` sign in validator report. | Set custom property `orra_closed_mesh = False` on intentionally open garments/cards; apply negative mirror scales and recalculate outside normals on solid body meshes. |
| `LiveSyncPublisher` pushes never trigger engine reload | (a) All 7 `SYNC_CHANNELS` hashed identically (`skipped_unchanged: true`), (b) `AF_UNIX` socket path does not exist yet when DCC starts, or (c) Blender burst edits fell inside the `0.25 s` depsgraph throttle window. | Inspect `orra_live_sync.json` `sequence` and `changed_channels`. | Confirm modified property belongs to one of the 7 `SYNC_CHANNELS`; start engine socket listener or rely on atomic `orra_live_sync.json` polling; pause `> 0.25 s` or click one-shot Export. |
| `Tools/cook_assets.py` fails PNG decode (`Unsupported PNG format`) | Source PNG is 16-bit, palette-indexed (`color_type == 3`), or Adam7-interlaced (`interlace == 1`). | Check `IHDR` metadata (`file <image.png>`). | Re-save texture as 8-bit non-interlaced RGB/RGBA/Grayscale PNG (color types `0, 2, 4, 6`). |
| Incremental cook unexpectedly re-cooks all assets | `--mip-filter` changed (`box` $\leftrightarrow$ `kaiser`), cache directory moved/deleted, or source file bytes changed (note: touching `mtime` alone still hits Tier-2 SHA-256 cache!). | Inspect `.orracache/cache_index.json` `options` and `files` entries. | Keep consistent `--mip-filter` and persistent `--cache-dir` across CI/local invocations. |
