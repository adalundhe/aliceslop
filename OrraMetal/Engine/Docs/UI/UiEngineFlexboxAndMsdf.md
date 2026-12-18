# OrraMetal Retained Flexbox UI & MSDF Vector Text Reference Manual

> **Scope:** Authoritative studio reference for `Engine/UI/UiEngine.h` (shared CPU/Metal ABI), `Engine/UI/UiEngine.hpp` (`UiLayoutEngine`, `LocalizationTable`, `MsdfAtlasData`, `generateProceduralMsdfAtlas()`, `UiMetalRenderer`, `UiEngineConfig`), `Engine/UI/UiEngine.metal` (`uiQuadVertex`, `uiQuadFragment`), and the mirrored JSON configuration schema `Engine/Config/UI/ui_engine_config.json`.
>
> **Build & Include Contract:** Pure C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) with `-IOrraMetal` for CPU layout, localization, and MSDF generation (`UiEngine.hpp` compiles cleanly in standard `.cpp` files). Including `UiEngine.hpp` from Objective-C++ (`.mm` with `__OBJC__`) additionally unlocks `UiMetalRenderer` (`Foundation.h` + `Metal.h`). `UiEngine.metal` shares exact binary ABI constants and structs via `UiEngine.h` (`#ifdef __METAL_VERSION__`). Zero `Game/` dependencies; zero steady-state per-frame heap allocations on `solveLayout()` and `buildPrimitives()`.
>
> **Hardware & Memory Baseline:** Verified on Apple M5 Max (18 CPU cores, 128-byte cache lines, 128 GiB unified memory, Metal 3+ TBDR GPU). Layout target: `< 50 us` (typical `< 20 us`) for 526 retained widgets at 3840x2160. Memory footprint: strictly `< 1/10th` Unreal Engine 5.9 Slate + UMG (`24.0 MiB` CPU + `16.0 MiB` GPU baseline in `tests/EngineMemoryAuditTest.mm`).

---

## Table of Contents

1. [Architecture Overview & Ownership Matrix](#1-architecture-overview--ownership-matrix)
2. [Design Philosophy: Native 4K Post-TAA UI vs. Slate/UMG & Decision Tree](#2-design-philosophy-native-4k-post-taa-ui-vs-slateumg--decision-tree)
3. [Retained Node Pool & 2-Pass Deterministic Flexbox Layout Solver](#3-retained-node-pool--2-pass-deterministic-flexbox-layout-solver)
4. [Clipped & Scrolled Hierarchies, Localization & Gamepad Focus Graph](#4-clipped--scrolled-hierarchies-localization--gamepad-focus-graph)
5. [Procedural Multi-Channel Signed Distance Field (MSDF) Typography](#5-procedural-multi-channel-signed-distance-field-msdf-typography)
6. [Single-Draw Instanced Metal Renderer & Post-TAA Compositing Pipeline](#6-single-draw-instanced-metal-renderer--post-taa-compositing-pipeline)
7. [Compiler-Verified Binary ABI & Byte-Offset Memory Layouts](#7-compiler-verified-binary-abi--byte-offset-memory-layouts)
8. [Complete API Reference Catalog](#8-complete-api-reference-catalog)
9. [Mirrored JSON Configuration Schema & Override Recipes](#9-mirrored-json-configuration-schema--override-recipes)
10. [Production C++20 & Metal Engineering Recipes](#10-production-c20--metal-engineering-recipes)
11. [Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9](#11-apple-m5-max-performance-memory-budgets--comparison-vs-ue-59)
12. [Concurrency Contract, Verified Code Nuances & Troubleshooting Playbook](#12-concurrency-contract-verified-code-nuances--troubleshooting-playbook)

---

## 1. Architecture Overview & Ownership Matrix

Traditional retained UI frameworks (Unreal Slate/UMG, Qt Quick, HTML/DOM engines) construct deep heap-allocated polymorphic widget trees with virtual dispatch per paint/layout node, generate hundreds of draw calls separated by hardware scissor state changes, and bake multiple rasterized bitmap font caches per DPI/point-size combination. On a 4K/5K 60–120 Hz action game with Dynamic Resolution Scaling (DRS) and temporal anti-aliasing (TAA), pointer-chasing UI hierarchies fragment CPU L1/L2 caches and saturate main-thread frame budgets before gameplay code executes.

`Engine/UI/` eliminates every one of those bottlenecks by collapsing the entire UI stack into **three compact files** with a flat contiguous node pool, a deterministic 2-pass Flexbox layout solver, an analytical multi-channel signed distance field (MSDF) glyph atlas, and a **single-draw instanced Metal compositing pass**:

| File | Language / Guard | Primary Namespace | Core Symbols | Architectural Responsibility |
|---|---|---|---|---|
| `Engine/UI/UiEngine.h` | Shared C++20 / MSL (`__METAL_VERSION__`) | `engine::ui` | `kUiMaxPrimitives`, `kUiMsdfAtlasWidth`, `kUiMsdfAtlasHeight`, `kUiMsdfCellPx`, `kUiMsdfPxRange`, `UiPrimitiveKind`, `UiPrimitive` (128 B), `UiFrameUniforms` (32 B) | Compile-time `static_assert`-enforced CPU/GPU binary ABI for instanced UI primitives and frame uniforms |
| `Engine/UI/UiEngine.hpp` | C++20 + optional ObjC++ (`__OBJC__`) | `engine::ui` | `UiNodeId`, `FlexDirection`, `FlexAlign`, `FlexJustify`, `SizeMode`, `FocusDir`, `UiRect`, `FlexStyle`, `UiAppearance`, `UiEngineConfig`, `LocalizationTable`, `MsdfAtlasData`, `generateProceduralMsdfAtlas()`, `UiLayoutEngine`, `UiMetalRenderer` | Flat retained node pool, 2-pass Flexbox layout solver, hierarchical analytical scissor clipping, O(1) localization, gamepad spatial focus graph, procedural MSDF atlas generator, and Metal single-draw encoder |
| `Engine/UI/UiEngine.metal` | Metal Shading Language (MSL) | `engine::ui`, `ui_detail` | `uiQuadVertex`, `uiQuadFragment`, `median3()`, `sdRoundedBox()`, `scissorAlpha()` | 6-vertex-per-instance quad expansion with drop-shadow halo padding, 1-px analytical AA scissor clip, Inigo Quilez rounded SDF boxes/borders/shadows, Chlumsky MSDF vector glyphs, and rounded textured quads |
| `Engine/Config/UI/ui_engine_config.json` | JSON Schema v1 | Config key `"UI/UiEngine"` | `max_primitives`, `initial_node_reserve`, `msdf_*`, `default_locale`, `accessibility_scale_*`, `default_appearance` | Strict validated configuration defaults and project/asset override surface loaded via `ConfigRegistry` |
| `tests/RenderTier2Test.mm` (`testUiEngine`) | ObjC++ / Metal Test | — | 526-widget 25x20 Flexbox stress test (`< 50 us`, zero overlap), gamepad focus, localization, MSDF GPU render readback | Hardware-verified correctness and latency gate |
| `tests/EngineMemoryAuditTest.mm` (`auditUiEngine`) | ObjC++ / Metal Audit | — | 526-widget CPU + GPU VRAM audit vs. UE 5.9 Slate/UMG (`24 MiB` CPU + `16 MiB` GPU) | Enforces strict `< 1/10th` UE 5.9 memory budget |

### Subsystem Ownership & Data Relationship Graph

```mermaid
erDiagram
    UI_ENGINE_CONFIG ||--o{ UI_LAYOUT_ENGINE : "configures caps, scale bounds, locale"
    UI_ENGINE_CONFIG ||--|| MSDF_ATLAS_DATA : "controls atlas dims, cellPx, pxRange"
    UI_LAYOUT_ENGINE ||--o{ UI_NODE : "owns flat contiguous vector (352 B/node)"
    UI_NODE ||--|| FLEX_STYLE : "embeds layout rules (84 B)"
    UI_NODE ||--|| UI_APPEARANCE : "embeds SDF/MSDF visual style (112 B)"
    UI_LAYOUT_ENGINE ||--|| LOCALIZATION_TABLE : "owns FlatHashMap + entries chain"
    UI_LAYOUT_ENGINE ||--o{ UI_PRIMITIVE : "emits flat 128 B GPU draw span"
    UI_METAL_RENDERER ||--|| MSDF_ATLAS_DATA : "retains dims (releases CPU RGBA8)"
    UI_METAL_RENDERER ||--|| MTL_TEXTURE_MSDF : "uploads 512x256 RGBA8Unorm once"
    UI_METAL_RENDERER ||--|| MTL_BUFFER_PRIMS : "copies UiPrimitive[] into Shared buffer"
    UI_METAL_RENDERER ||--|| MTL_PSO_UI : "binds uiQuadVertex + uiQuadFragment"
```

---

## 2. Design Philosophy: Native 4K Post-TAA UI vs. Slate/UMG & Decision Tree

### 2.1 Why UI Composites at Native 4K/5K Strictly Post-TAA

OrraMetal renders the 3D scene through a decoupled temporal resolution pipeline (`CheckerboardRenderer` at 2x checkerboard + dynamic internal resolution scaling, followed by `PostProcessPipeline` froxel fog, Dual-Kawase bloom, and AgX filmic tonemapping into the native 3840x2160 or 5120x2880 `MTLTexture` swapchain target). `UiMetalRenderer::encodeRenderPass()` runs **strictly after** tonemapping and temporal resolve directly onto the full-resolution display surface:

1. **Zero Temporal Ghosting or Smearing:** HUD reticles, damage numbers, stamina/exertion gauges, and subtitles move discontinuously across frames without 3D motion vectors. Rendering UI pre-TAA causes catastrophic smearing and disocclusion shimmer. Post-TAA native compositing keeps every pixel razor sharp even during rapid camera pans or DRS resolution drops (e.g., 1440p internal 3D scene + crisp native 4K/5K UI).
2. **Zero Post-Process Contamination:** AgX tonemapping desaturates high-luminance highlights and bloom bleeds bright text into dark panels. By writing `UiMetalRenderer` after `PostProcessPipeline::encodeComposite()` with `clearTarget = false` (`MTLLoadActionLoad`), UI colors stay colorimetrically exact and legible in dark alleyways or bright rain flashes.
3. **One Instanced Draw Call for the Entire HUD & Menu:** Rather than breaking batches every time a scroll container changes `MTLScissorRect` or switching shaders between boxes, borders, shadows, and text, every visual element serializes to a uniform 128-byte `UiPrimitive` carrying its own `clipRectPx` and `msdfParams.x` (`UiPrimitiveKind`). A single `[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:count]` draws an entire 500+ widget interface in exact painter's order (topological BFS order).
4. **Resolution-Independent Vector Math:** Rounded corners, 1-pixel focus borders, drop shadows, and MSDF text glyphs are evaluated analytically per display pixel using hardware `fwidth()` screen-space derivatives. Switching from 1080p to 4K or scaling accessibility from `1.0x` to `2.5x` requires **zero** texture re-rasterization and **zero** extra GPU memory.

### 2.2 Architectural Decision Tree: Layout Modes, Clipping & Primitive Types

```mermaid
flowchart TD
    Start["Authoring a UI Widget or HUD Element"] --> Q1{"Does element size depend on\nchildren, text, or siblings?"}
    Q1 -- "Yes (Responsive HUD / Menu)" --> Flex["Use FlexDirection Row or Column\nwith SizeMode Auto or Percent\nand flexGrow / flexShrink"]
    Q1 -- "No (Exact pixel panel or icon)" --> Fixed["Use SizeMode FixedPx\nwidth and height in logical px\n(auto-scaled by accessibilityScale)"]

    Flex --> Q2{"Can children overflow parent\n(scroll list, clipped bar, ticker)?"}
    Fixed --> Q2

    Q2 -- "Yes" --> Clip["Set style.clipChildren = true\nAnalytical 1-px AA scissor\npropagates down subtree"]
    Q2 -- "No" --> NoClip["Keep style.clipChildren = false\nInherits parent clipRectPx\n(zero extra draw calls either way)"]

    Clip --> Q3{"What visual content\ndoes the node render?"}
    NoClip --> Q3

    Q3 -- "Panel, Button, Progress Bar" --> Box["Configure UiAppearance\nfillColor, borderColor, shadowColor\ncornerRadiusPx -> kUiPrimRoundedBox"]
    Q3 -- "Text Label / Localized Key" --> Text["Call setText(id, str, isLocKey)\nMax 63 bytes in textBuf\n-> kUiPrimMsdfGlyph per non-space char"]
    Q3 -- "Both Panel + Label" --> Both["Set fill/border AND setText()\nbuildPrimitives emits 1 box +\nN glyph instances in painter order"]
    Q3 -- "Custom Icon / Portrait / Minimap" --> Quad["Emit custom UiPrimitive with\nkind = kUiPrimTexturedQuad\n(note: samples texture slot 0!)"]

    Text --> Q4{"Does string exceed 63 bytes\nor require non-ASCII Unicode?"}
    Q4 -- "No (ASCII 32..126, <=63 B)" --> ProcAtlas["Use built-in 512x256\ngenerateProceduralMsdfAtlas()\n(uppercases a-z; check glyph set)"]
    Q4 -- "Yes (CJK, lowercase, rich font)" --> ExtAtlas["Bake offline MSDF atlas (msdfgen)\nUpload to msdfAtlasTex_ or extend\nLocalizationTable value length"]
```

---

## 3. Retained Node Pool & 2-Pass Deterministic Flexbox Layout Solver

### 3.1 Lifecycle State Machine (`UiLayoutEngine` + `UiMetalRenderer`)

```mermaid
stateDiagram-v2
    [*] --> Uninitialized
    Uninitialized --> Configured : "applyConfig(cfg) / reserve(N)"
    Configured --> RetainedTree : "createNode() + appendChild() + setText()"
    RetainedTree --> RetainedTree : "Mutate style, appearance, text, focus, scale"
    RetainedTree --> BfsTopoOrder : "solveLayout(rootId, viewportW, viewportH)"

    state "2-Pass Flexbox Solver (0 allocs)" as Solver {
        BfsTopoOrder --> Pass1Measure : "BFS visible subtree into topoOrder_"
        Pass1Measure --> Pass2Arrange : "Reverse topoOrder bottom-up intrinsicW/H"
        Pass2Arrange --> ClipPropagate : "Top-down flexGrow/flexShrink + Justify/Align"
        ClipPropagate --> [*] : "Intersect clipRectPx when clipChildren=true"
    }

    Solver --> LayoutResolved
    LayoutResolved --> PrimitiveBatch : "buildPrimitives(atlas) -> span<UiPrimitive>"
    PrimitiveBatch --> GpuUpload : "encodeRenderPass() memcpy to primBuf_"
    GpuUpload --> SingleDrawComposite : "1x drawPrimitives(6 verts x count instances)"
    SingleDrawComposite --> RetainedTree : "Next frame (update only changed nodes)"
    RetainedTree --> Configured : "clear() resets pool without freeing capacity"
```

> **Important Architectural Distinction:** Unlike DOM or Slate dirty-flag invalidation graphs, `UiLayoutEngine` intentionally keeps **no** per-node dirty bits. Because a full 2-pass Flexbox solve over 526 widgets executes in **< 20–50 us** with zero heap allocations (`topoOrder_`, `childScratch_`, and `primitives_` reuse pre-reserved contiguous memory), calling `solveLayout()` unconditionally on frames where the UI changes—or even every frame—avoids stale-dirty-flag bugs while remaining under `0.3%` of a 60 Hz frame budget.

### 3.2 Intrusive Flat Node Pool (`std::vector<UiNode>`)

Every widget lives in a single contiguous `std::vector<UiNode> nodes_` (`352 bytes/node`, `16-byte` aligned for `simd_float4` fields). Hierarchy relationships use 32-bit pool indices (`kInvalidUiNode = UINT32_MAX`) rather than heap pointers:

- `parent` — parent node index (or `kInvalidUiNode` for root).
- `firstChild` / `lastChild` — O(1) tail insertion in `appendChild(parentId, childId)` without scanning sibling chains.
- `nextSibling` — singly-linked intrusive sibling chain traversed sequentially during BFS and Passes 1–2.

**Safety Guards in `appendChild()` (`UiEngine.hpp:603-619`):**
- Rejects invalid IDs, out-of-range indices, and self-parenting (`parentId.index == childId.index`).
- Note: `appendChild()` does **not** detach a child from a previous parent; moving a node between parents requires rebuilding the tree via `clear()` or manually updating sibling pointers.

### 3.3 Exact 2-Pass Flexbox Layout Algorithm (`solveLayout()`)

Calling `layout.solveLayout(rootId, viewportW, viewportH)` executes three deterministic linear stages using the active `accessibilityScale_` (denoted $s$ below):

#### Stage 0 — Visible Subtree Topological BFS (`UiEngine.hpp:680-692`)
1. Clears `topoOrder_` (retaining capacity) and pushes `rootId.index`.
2. Expands children in `firstChild -> nextSibling` order, skipping any node with `style.visible == false`.
3. Invisible subtrees are pruned immediately: they incur zero measurement, zero placement, and zero primitive emission.
4. Result: `topoOrder_` is strictly parent-before-child; reversing it is strictly child-before-parent (post-order).

#### Stage 1 — Bottom-Up Intrinsic Measurement (`UiEngine.hpp:695-750`)
Iterates `topoOrder_` in **reverse** (`ri = topoOrder_.size()` down to `1`):

1. Scales node padding by $s$:
   $$\text{padH} = (\text{padding}_L + \text{padding}_R) \cdot s, \qquad \text{padV} = (\text{padding}_T + \text{padding}_B) \cdot s$$
2. Accumulates visible children's intrinsic extents plus their scaled margins:
   - For `FlexDirection::Row`: `contentW += cw`, `contentH = max(contentH, chH)`.
   - For `FlexDirection::Column`: `contentW = max(contentW, cw)`, `contentH += chH`.
3. If `visChildren > 1`, adds inter-item gap `(visChildren - 1) * style.gap * s` along the main axis.
4. If `textLen > 0`, resolves text via `resolvedText()` (O(1) lookup when `isLocalizationKey == true`) and computes monospace MSDF text bounds:
   $$\text{glyphAdvance} = \text{fontSizePx} \cdot s \cdot 0.60, \qquad \text{textW} = |\text{txt}| \cdot \text{glyphAdvance}, \qquad \text{textH} = \text{fontSizePx} \cdot s \cdot 1.25$$
   Takes `max(contentW, textW)` and `max(contentH, textH)`.
5. Computes final clamped intrinsic dimensions:
   $$\text{intrinsicW} = \text{clamp}\big((\text{widthMode} == \text{FixedPx}) \ ? \ \text{width}\cdot s : \text{contentW} + \text{padH},\ \text{minWidth}\cdot s,\ \text{maxWidth}\big)$$
   $$\text{intrinsicH} = \text{clamp}\big((\text{heightMode} == \text{FixedPx}) \ ? \ \text{height}\cdot s : \text{contentH} + \text{padV},\ \text{minHeight}\cdot s,\ \text{maxHeight}\big)$$

#### Stage 2 — Root Initialization & Top-Down Flexbox Arrangement (`UiEngine.hpp:753-928`)
1. **Root Rect & Clip:** Root starts at `(0, 0)` with size `FixedPx ? (width * s) : viewportW` (and similarly for height). Root `clipRectPx = {0, 0, viewportW, viewportH}`.
2. **Forward Traversal (`topoOrder_`):** For each parent `p` with children:
   - Computes inner content box `(innerX, innerY, innerW, innerH)` by subtracting scaled padding (`padL, padT, padR, padB`) and clamping inner dimensions $\ge 0$.
   - Computes `childClip`: starts as `p.clipRectPx`; if `p.style.clipChildren` is `true`, intersects with `p.rect`:
     $$\text{childClip} = \big(\max(c_x, r_x),\ \max(c_y, r_y),\ \min(c_z, r_{\text{right}}),\ \min(c_w, r_{\text{bottom}})\big)$$
   - Populates `childScratch_` (36-byte `ChildCalc` entries, zero allocs) for every visible child `c`:
     - **Base Main Size Precedence:**
       1. `c.style.flexBasis >= 0.0f` $\rightarrow$ `flexBasis * s`
       2. `mainMode == SizeMode::FixedPx` $\rightarrow$ `mainVal * s`
       3. `mainMode == SizeMode::Percent` $\rightarrow$ `mainAvail * (mainVal * 0.01f)`
       4. `SizeMode::Auto` $\rightarrow$ `isRow ? c.intrinsicW : c.intrinsicH`
       Then clamped to `[mainMin * s, mainMax]`.
     - **Base Cross Size Precedence:**
       1. `crossMode == SizeMode::FixedPx` $\rightarrow$ `crossVal * s`
       2. `crossMode == SizeMode::Percent` $\rightarrow$ `crossAvail * (crossVal * 0.01f)`
       3. `p.style.alignItems == FlexAlign::Stretch` $\rightarrow$ `max(0, crossAvail - cStart - cEnd)`
       4. Otherwise $\rightarrow$ `isRow ? c.intrinsicH : c.intrinsicW`
       Then clamped to `[crossMin * s, crossMax]`.
   - **Free Space & Flex Grow / Shrink Resolution:**
     $$\text{freeSpace} = \text{mainAvail} - \big(\sum (\text{baseMain}_i + m_{\text{start},i} + m_{\text{end},i}) + (N - 1) \cdot \text{gapPx}\big)$$
     - If `freeSpace > 0` and `totalGrow > 0`: each growing child receives `freeSpace * (flexGrow / totalGrow)`, clamped to `[mainMin, mainMax]`; actual `used` space is subtracted from `freeSpace`.
     - Else if `freeSpace < 0` and `totalShrinkWeighted > 0`: let $\text{deficit} = -\text{freeSpace}$ and $W_{\text{shrink}} = \sum \max(\text{flexShrink}_i, 0) \cdot \max(\text{baseMain}_i, 1.0)$. Each shrinking child loses $\text{deficit} \cdot (\text{flexShrink}_i \cdot \max(\text{baseMain}_i, 1.0) / W_{\text{shrink}})$, clamped to $\ge \text{mainMin}$, and `freeSpace` becomes `0`.
   - **Justify Content (`p.style.justifyContent`)** over remaining `rem = max(freeSpace, 0)`:

| `FlexJustify` | Initial `cursor` Offset | Effective `stepGap` Between Items | Use Case |
|---|---|---|---|
| `Start` | `0` | `gapPx` | Standard left/top-aligned lists, HUD stacks |
| `Center` | `0.5f * rem` | `gapPx` | Centered button rows, modal dialogs |
| `End` | `rem` | `gapPx` | Right-aligned action prompts, footer buttons |
| `SpaceBetween` | `0` | `gapPx + rem / (N - 1)` (if $N > 1$) | Header bars (left title, right status) |
| `SpaceAround` | `0.5f * (rem / N)` | `gapPx + rem / N` | Evenly spaced tab strips / radial bars |

   - **Cross-Axis Alignment (`p.style.alignItems`)**:
     - `Start` / `Stretch`: `crossOffset = cStart`
     - `Center`: `crossOffset = 0.5f * (crossAvail - cc.cross)` (note: centers ignoring asymmetric margins)
     - `End`: `crossOffset = crossAvail - cc.cross - cEnd`
   - Writes `c.rect` and `c.clipRectPx = childClip`, advancing `cursor += mStart + main + mEnd + stepGap`.

### 3.4 Worked Numerical Trace: 2-Pass Flexbox Solver at `accessibilityScale = 1.25`

To make every equation in `UiEngine.hpp:695-928` concrete and auditable, trace a 1,000 × 120 px header bar (`FlexDirection::Row`, `padding = {16, 12, 16, 12}`, `gap = 8`, `alignItems = FlexAlign::Center`, `justifyContent = FlexJustify::Start`) running at `accessibilityScale_ = 1.25f` with three children:

| Child | `widthMode` | `width` | `flexGrow` | `flexShrink` | `margin` (L,T,R,B) | `text` / `fontSizePx` |
|---|---|---|---|---|---|---|
| `C0` (Badge) | `FixedPx` | `80.0` | `0.0` | `0.0` | `{0, 0, 0, 0}` | none (`height = 40` `FixedPx`) |
| `C1` (Title) | `Auto` | `0.0` | `1.0` | `1.0` | `{4, 0, 4, 0}` | `"ORRA 4K"` (7 chars, `fontSizePx = 24`) |
| `C2` (Status) | `Percent` | `20.0` | `0.0` | `1.0` | `{0, 0, 0, 0}` | `"60 FPS"` (6 chars, `fontSizePx = 20`) |

**Pass 1 — Bottom-Up Intrinsic Measurement ($s = 1.25$):**
1. **`C0`**: `FixedPx` $\rightarrow$ `intrinsicW = 80 * 1.25 = 100.0 px`, `intrinsicH = 40 * 1.25 = 50.0 px`.
2. **`C1`**: `Auto` with 7-char text $\rightarrow$ `glyphAdvance = 24 * 1.25 * 0.60 = 18.0 px`, `textW = 7 * 18.0 = 126.0 px`, `textH = 24 * 1.25 * 1.25 = 37.5 px`. `intrinsicW = 126.0 px`, `intrinsicH = 37.5 px`.
3. **`C2`**: `Percent` falls into `autoW` during Pass 1 (only `FixedPx` overrides `autoW` in Pass 1!) $\rightarrow$ `glyphAdvance = 20 * 1.25 * 0.60 = 15.0 px`, `textW = 6 * 15.0 = 90.0 px`, `textH = 20 * 1.25 * 1.25 = 31.25 px`. `intrinsicW = 90.0 px`, `intrinsicH = 31.25 px`.
4. **Header Parent**: `padH = (16 + 16) * 1.25 = 40.0 px`, `padV = (12 + 12) * 1.25 = 30.0 px`, `totalGap = 2 * (8 * 1.25) = 20.0 px`. `contentW = 100 + (126 + 10) + 90 + 20 = 346.0 px`, `contentH = max(50, 37.5, 31.25) = 50.0 px`. Because header has `FixedPx` `1000 × 120`, its intrinsic size clamps to `1250.0 × 150.0 px`.

**Pass 2 — Top-Down Flexbox Placement (Parent `rect = {0, 0, 1250, 150}`):**
1. Inner box: `innerX = 20.0`, `innerY = 15.0`, `innerW = 1250 - 40 = 1210.0 px`, `innerH = 150 - 30 = 120.0 px`, `gapPx = 10.0 px`.
2. Base main sizes:
   - `C0`: `FixedPx` $\rightarrow$ `baseMain = 100.0 px`, `mStart = mEnd = 0`.
   - `C1`: `Auto` $\rightarrow$ `baseMain = 126.0 px`, `mStart = 4 * 1.25 = 5.0 px`, `mEnd = 5.0 px`.
   - `C2`: `Percent (20%)` $\rightarrow$ `baseMain = 1210.0 * 0.20 = 242.0 px`, `mStart = mEnd = 0`.
3. `totalBaseMain = 100 + (126 + 5 + 5) + 242 = 478.0 px`. `totalGap = 2 * 10 = 20.0 px`.
4. `freeSpace = 1210.0 - (478.0 + 20.0) = 712.0 px`. Only `C1` has `flexGrow = 1.0`, so `C1.main` expands from `126.0` to `126.0 + 712.0 = 838.0 px`, leaving `rem = 0.0 px`.
5. Final rects (`alignItems = Center` $\rightarrow$ `crossPos = 15.0 + 0.5 * (120.0 - cross)`):
   - `C0`: `{x = 20.0, y = 50.0, w = 100.0, h = 50.0}`
   - `C1`: `{x = 135.0, y = 56.25, w = 838.0, h = 37.5}` (note `120 + 10 gap + 5 mStart = 135.0`)
   - `C2`: `{x = 988.0, y = 59.375, w = 242.0, h = 31.25}` (`988 + 242 = 1230 == innerX + innerW`)
6. Total verification: `C0.right() + 10 + 5 = 135 = C1.x`; `C1.right() + 5 + 10 = 988 = C2.x`; zero overlap, exact pixel closure, 0 heap allocations.

### 3.5 Class & Type Hierarchy (`classDiagram`)

```mermaid
classDiagram
    class UiEngineConfig {
        +uint32_t maxPrimitives
        +size_t initialNodeReserve
        +uint32_t msdfAtlasWidth
        +uint32_t msdfAtlasHeight
        +uint32_t msdfCellPx
        +float msdfPxRange
        +string defaultLocale
        +float accessibilityScaleMin
        +float accessibilityScaleMax
        +float defaultAccessibilityScale
        +UiAppearance defaultAppearance
        +fromConfig(obj, path)$ ConfigResult
        +loadDefaultConfig(registry)$ ConfigResult
    }
    class LocalizationTable {
        -string activeLocale_
        -FlatHashMap buckets_
        -vector entries_
        +setLocale(locale) void
        +setString(key, value) void
        +resolve(key) string_view
    }
    class MsdfAtlasData {
        +uint32_t width
        +uint32_t height
        +uint32_t cellPx
        +vector rgba8
        +glyphUvRect(ch) simd_float4
    }
    class UiLayoutEngine {
        -vector nodes_
        -vector topoOrder_
        -vector childScratch_
        -vector primitives_
        -LocalizationTable locTable_
        -uint32_t focusedNode_
        +applyConfig(cfg) void
        +reserve(maxNodes) void
        +createNode(style, appearance) UiNodeId
        +appendChild(parent, child) void
        +setText(id, text, isLocKey) void
        +solveLayout(root, w, h) void
        +moveFocus(dir) UiNodeId
        +buildPrimitives(atlas) span
    }
    class UiMetalRenderer {
        -id~MTLRenderPipelineState~ pso_
        -id~MTLBuffer~ primBuf_
        -id~MTLTexture~ msdfAtlasTex_
        -MsdfAtlasData atlasCpu_
        +initialize(dev, lib, cfg, fmt, err) bool
        +encodeRenderPass(cmd, target, prims, scale, t, clear) void
        +atlasData() MsdfAtlasData
        +msdfAtlasTexture() id~MTLTexture~
    }
    UiEngineConfig ..> UiLayoutEngine : configures
    UiEngineConfig ..> UiMetalRenderer : configures
    UiLayoutEngine *-- LocalizationTable : owns
    UiMetalRenderer *-- MsdfAtlasData : owns dims
    UiLayoutEngine ..> MsdfAtlasData : reads UV rects
```

---

## 4. Clipped & Scrolled Hierarchies, Localization & Gamepad Focus Graph

### 4.1 Analytical Hierarchical Scissor Clipping & Scrollable Containers

Every `UiNode` carries a resolved `simd_float4 clipRectPx = {xMin, yMin, xMax, yMax}` in native display pixels. When any ancestor sets `style.clipChildren = true`, its bounding rectangle is intersected with the inherited parent clip box and copied to every descendant. In `uiQuadFragment`, `ui_detail::scissorAlpha()` computes the signed distance to all four clip edges:

```metal
inline float scissorAlpha( float2 px, float4 clipRect ) {
    const float dLeft   = px.x - clipRect.x;
    const float dRight  = clipRect.z - px.x;
    const float dTop    = px.y - clipRect.y;
    const float dBottom = clipRect.w - px.y;
    const float minDist = min( min( dLeft, dRight ), min( dTop, dBottom ) );
    return smoothstep( -0.5f, 0.5f, minDist );
}
```

**Why this outperforms hardware `MTLScissorRect`:**
- **Zero Batch Breaks:** Different sibling widgets can have completely distinct clip boxes inside the same single instanced draw call.
- **Sub-Pixel Anti-Aliased Clip Edges:** Partially scrolled text glyphs or rounded cards fade cleanly over a 1-pixel edge (`smoothstep(-0.5, 0.5, minDist)`) instead of snapping with harsh staircase aliasing.
- **Early Fragment Discard:** Fragments completely outside `clipRectPx` (`clipA <= 1e-4f`) execute `discard_fragment()` before sampling the MSDF atlas or evaluating `sdRoundedBox()`.

**Implementing Smooth Scrolled Views:** `UiLayoutEngine` does not embed a mutable `scrollOffsetY` field inside `FlexStyle`; instead, scrollable containers compose cleanly on top of `clipChildren = true` via two zero-allocation patterns:
1. **Negative Top-Margin Content Wrapper:** Place a viewport container (`clipChildren = true`, fixed height) containing a single `Column` content wrapper whose `style.margin[1] = -scrollOffsetPx`. Because Pass 2 applies `mStart = margin[1] * s` directly to the content wrapper's `mainPos`, all children shift upward smoothly while strictly clipped to the viewport container's `clipRectPx`.
2. **Virtualized Row Pool (for 1,000+ item inventories):** Retain only `visibleRows + 2` `UiNode` widgets inside the clipped container, shift the first row's top margin by `-(scrollPx % rowPitchPx)`, and update each visible row's text/colors from `scrollPx / rowPitchPx`. This keeps `UiNode` count O(screen height) regardless of inventory size.

### 4.2 Zero-Allocation Localization (`LocalizationTable`)

`LocalizationTable` (`UiEngine.hpp:197-260`) stores localized UTF-8/ASCII strings indexed by 64-bit FNV-1a hash:

- **Lookup Structure:** `engine::core::FlatHashMap<uint64_t, uint32_t> buckets_` maps `hashKey64(key)` to the head index inside `std::vector<Entry> entries_`. Each `Entry` carries `{std::string key, std::string value, uint32_t nextInBucket}`.
- **Collision Safety:** `resolve(std::string_view key)` walks `nextInBucket` checking exact `entries_[idx].key == key`, eliminating silent hash collisions.
- **Zero-Allocation Hot Path:** `resolve(std::string_view)` performs **zero** heap allocations (`std::string_view` in, `std::string_view` out) — critical because `solveLayout()` and `buildPrimitives()` both call `resolvedText()` on every node with `isLocalizationKey == true`.
- **Safe Fallback:** Missing keys return the input `key` verbatim rather than empty strings or crashing, immediately surfacing untranslated keys during QA.
- **Locale Switching:** Call `layout.localization().setLocale("ja-JP")` and overwrite keys via `setString(key, value)` (in-place `.assign()` updates existing entries cleanly). Next `solveLayout()` automatically re-measures text widths for longer German/French strings without overlapping adjacent Flexbox widgets.

### 4.3 Gamepad / Keyboard Spatial Focus Graph (`moveFocus()`)

Console and controller UI navigation is built directly into `UiLayoutEngine` (`UiEngine.hpp:932-1000`):

1. **Initialization:** If no node is currently focused—or the focused node became invisible or non-focusable—`moveFocus(dir)` selects the first `i` in `nodes_` with `style.focusable && style.visible`.
2. **Explicit Directional Override (`setFocusOverride`):** Checks `nodes_[focusedNode_].explicitFocus[uint32_t(dir)]` first. If valid, focusable, and visible, focus jumps immediately (ideal for wrap-around carousel menus, tab-bar jumps, or non-rectangular HUD clusters).
3. **Directional Nearest-Neighbor Spatial Heuristic:** If no override applies, computes unit direction vector $(\text{dirX}, \text{dirY})$ from `FocusDir` (`Up = (0,-1)`, `Down = (0,+1)`, `Left = (-1,0)`, `Right = (+1,0)`). For every other visible focusable node $i$:
   $$\Delta x = c_{x,i} - c_{x,\text{cur}}, \qquad \Delta y = c_{y,i} - c_{y,\text{cur}}$$
   $$\text{primary} = \Delta x \cdot \text{dirX} + \Delta y \cdot \text{dirY}, \qquad \text{perp} = |\Delta x \cdot (-\text{dirY}) + \Delta y \cdot \text{dirX}|$$
   Rejects candidates with $\text{primary} \le 1.0\text{ px}$, then minimizes:
   $$\text{score} = \text{primary} + 2.5 \cdot \text{perp}$$
   The `2.5x` perpendicular penalty strongly prefers widgets aligned in the same row/column (exact grid navigation verified in `RenderTier2Test.mm:1233-1237`) while still seamlessly bridging ragged grids when no directly aligned widget exists.
4. **Automatic Visual Highlight:** In `buildPrimitives()`, the focused node (`idx == focusedNode_`) automatically swaps `borderColor` to `appearance.focusedBorderColor` and `borderWidthPx` to `appearance.focusedBorderWidthPx * s`, even if unfocused `fillColor.w` and `borderColor.w` were zero!

---

## 5. Procedural Multi-Channel Signed Distance Field (MSDF) Typography

### 5.1 Why MSDF Beats Single-Channel SDF & Bitmap Atlases

| Typography Technique | 4K / 5K Sharpness | Corner Preservation | Memory for 1 Font across 6 Sizes | Runtime Re-Raster on Scale Change |
|---|---|---|---|---|
| Raster Bitmap Atlas (UE Slate `FSlateFontCache`) | Soft under non-1:1 zoom | Exact at baked px size only | 4–16 MiB (multiple size pages) | Yes (stutters & page eviction) |
| Single-Channel SDF (Valve 2007) | Sharp edges | Rounds 90° corners into fillets | ~128–256 KiB | None |
| **OrraMetal MSDF (Chlumsky 2015)** | **Razor sharp at any zoom** | **Exact 90° corners via `median(R,G,B)`** | **512 KiB GPU (0 B CPU post-upload)** | **Zero** |

### 5.2 Exact Procedural MSDF Encoding (`generateProceduralMsdfAtlas()`)

`generateProceduralMsdfAtlas(const UiEngineConfig& cfg)` (`UiEngine.hpp:292-530`) synthesizes a zero-dependency RGBA8Unorm MSDF atlas at startup for ASCII `32..126` (95 printable characters):

- **Atlas Grid Geometry (Default Config):**
  - Dimensions: `512 × 256` pixels (`MTLPixelFormatRGBA8Unorm`, `524,288 bytes` = `512 KiB`).
  - Cell size: `32 × 32` pixels $\rightarrow$ `cols = 512 / 32 = 16`, `rows = 256 / 32 = 8` (`128` total cells; slots `0..94` hold ASCII `32..126`).
  - Normalized distance range: `rangeNorm = cfg.msdfPxRange / cellPx` (default `4.0 / 32.0 = 0.125` cell units = `±4` atlas texels).
- **Channel Semantics:** For each pixel center $(u, v) = \big((p_x + 0.5)/\text{cellPx},\ (p_y + 0.5)/\text{cellPx}\big)$ across up to 8 geometric `Box2D` strokes inside `[0.22..0.78] × [0.16..0.84]`:
  - `dx = min(u - b.x0, b.x1 - u)` (signed distance to vertical stroke edges, positive inside).
  - `dy = min(v - b.y0, b.y1 - v)` (signed distance to horizontal stroke edges, positive inside).
  - `sd = min(dx, dy)` (exact $L_\infty$ interior box signed distance).
  - Picks the winning stroke with maximal `sd`, then encodes:
    - **R channel:** `encodeChan(bestDx)` — vertical edge distance.
    - **G channel:** `encodeChan(bestDy)` — horizontal edge distance.
    - **B channel:** `encodeChan(bestSd)` — exact corner `min(R, G)` distance.
    - **A channel:** `255` (`1.0`).
    where `encodeChan(d) = lround(clamp(0.5 + d / (2.0 * rangeNorm), 0.0, 1.0) * 255.0)`.
  - Because `R` and `G` encode independent orthogonal edges while `B = min(R, G)`, bilinear hardware interpolation across a 90° corner produces `median3(R, G, B) = min(R, G)` without corner rounding!

- **Built-In Procedural Glyph Coverage Table (Verified from `UiEngine.hpp:304-462`):**
  - Lowercase ASCII `'a'..'z'` is automatically mapped to uppercase `'A'..'Z'`.
  - **Explicitly authored geometric glyphs:** `' '` (blank), `A`, `B`/`8`, `C`, `D`/`0`/`O`, `E`, `F`, `G`, `H`, `I`/`1`, `L`, `M`, `N`, `P`, `R`, `S`/`5`, `T`, `U`/`V`, `2`, `3`, `4`, `6`, `7`, `9`, `-`, `:`, `.`.
  - **Fallback geometric box glyph:** Remaining ASCII letters/symbols (`J`, `K`, `Q`, `W`, `X`, `Y`, `Z`, punctuation such as `/`, `%`, `!`, `?`, `(`, `)`) currently emit a crisp hollow rectangular frame (`L..R, T..B`). For full shipping typography (all Latin/Unicode/lowercase/kerning), replace `atlasCpu_` / `msdfAtlasTex_` with an offline-baked `msdfgen` RGBA8 atlas matching `MsdfAtlasData` dimensions and `msdfPxRange`.

- **Immediate CPU Memory Reclamation (`UiEngine.hpp:1163`):** Right after `[msdfAtlasTex_ replaceRegion:...]`, `UiMetalRenderer::initialize()` executes `std::vector<uint8_t>{}.swap(atlasCpu_.rgba8)`. Only the 12-byte metadata `{width, height, cellPx}` remains on CPU for `glyphUvRect()`, dropping steady-state CPU atlas overhead to **0 bytes**.

### 5.3 Fragment Shader Screen-Space Anti-Aliasing Math (`UiEngine.metal:150-163`)

In `uiQuadFragment` (`kind == kUiPrimMsdfGlyph`):

```metal
constexpr sampler msdfSampler( coord::normalized, address::clamp_to_edge, filter::linear );
const float3 sampleRgb = float3( msdfAtlas.sample( msdfSampler, in.uv ).rgb );
const float sd = ui_detail::median3( sampleRgb.r, sampleRgb.g, sampleRgb.b );

// Chlumsky (2015) screen-space distance range for razor-sharp 4K/5K vector edges
const float2 unitRange = float2( max( prim.msdfParams.y, 1.0f ) ) / max( frame.atlasSizePx, float2( 1.0f ) );
const float2 screenTexSize = float2( 1.0f ) / max( fwidth( in.uv ), float2( 1e-6f ) );
const float screenPxRange = max( 0.5f * dot( unitRange, screenTexSize ), 1.0f );
const float glyphAlpha = saturate( screenPxRange * ( sd - prim.msdfParams.z ) + 0.5f );
```

- `unitRange` converts `msdfPxRange` (texels) into normalized UV units (`4.0 / 512.0`, `4.0 / 256.0`).
- `screenTexSize = 1.0 / fwidth(in.uv)` measures how many screen pixels span the full atlas UV range along X and Y.
- `screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0)` equals the exact width of the MSDF distance ramp in **native display pixels** (clamped $\ge 1.0$ to prevent sub-pixel shimmer at very small point sizes).
- `sd - edgeThreshold` (default `0.5`) multiplied by `screenPxRange` produces a mathematically exact 1-pixel anti-aliased edge ramp regardless of whether a glyph is rendered at `12 px` on 1080p or `240 px` on a 5K monitor.

---

## 6. Single-Draw Instanced Metal Renderer & Post-TAA Compositing Pipeline

### 6.1 Post-TAA Native 4K Compositing Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    Scene3D["3D Scene Render\n(Internal DRS / 2x CB)"] --> TAA["CheckerboardTAA\nTemporal Resolve -> 4K HDR"]
    TAA --> PostFX["PostProcessPipeline\nFroxelFog + Bloom + AgX\n-> Native 4K RGBA16Float"]
    LayoutCPU["UiLayoutEngine CPU\nsolveLayout() + buildPrimitives()\n(< 20-50 us, 0 allocs)"] --> PrimBuf["MTLBuffer primBuf_\nMTLResourceStorageModeShared\n128 B x N UiPrimitive"]
    MsdfTex["MTLTexture msdfAtlasTex_\n512x256 RGBA8Unorm\n(Uploaded once at init)"] --> Frag["uiQuadFragment\nAnalytical Scissor + SDF Box\n+ Shadow + Chlumsky MSDF"]
    PrimBuf --> Vert["uiQuadVertex\n6 verts x N instances\nShadow Halo Pad + Pixel->NDC"]
    Vert --> Frag
    PostFX --> Blend["Hardware Blend\nLoadActionLoad\nSrcAlpha / 1-SrcAlpha"]
    Frag --> Blend
    Blend --> Swapchain["Native 4K/5K Swapchain\nPresent (60/120 Hz)"]
```

### 6.2 Frame Execution Sequence (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant Game as "Game / HUD Controller"
    participant Layout as "UiLayoutEngine (CPU)"
    participant Renderer as "UiMetalRenderer (ObjC++)"
    participant GPU as "Apple Silicon Metal GPU"

    Game->>Layout: Mutate text / bars / focus / accessibilityScale
    Game->>Layout: solveLayout(rootId, swapchainW, swapchainH)
    Note over Layout: BFS topoOrder_ -> Pass 1 Measure -> Pass 2 Flex & Clip (0 allocs)
    Game->>Layout: prims = buildPrimitives(renderer.atlasData())
    Note over Layout: Emits flat 128 B UiPrimitive span in painter order (0 allocs)
    Game->>Renderer: encodeRenderPass(cmd, swapchainTex, prims, scale, time, false)
    Renderer->>Renderer: Grow primBuf_ if count > capacity (rare), memcpy(prims)
    Renderer->>GPU: setVertexBytes(UiFrameUniforms, 0) + setVertexBuffer(primBuf_, 1)
    Renderer->>GPU: setFragmentBytes(UiFrameUniforms, 0) + setFragmentBuffer(primBuf_, 1) + setFragmentTexture(msdfAtlasTex_, 0)
    Renderer->>GPU: drawPrimitives(Triangle, 0, 6, count) [SINGLE DRAW CALL]
    GPU->>GPU: uiQuadVertex expands 6 verts/inst with shadow pad -> native pixel NDC
    GPU->>GPU: uiQuadFragment clips, evaluates SDF box/shadow/border OR MSDF glyph
    GPU->>GPU: Porter-Duff blend onto existing post-TAA swapchain pixels
```

### 6.3 Metal Resource Binding & Render Pipeline State Contract

| Stage | Slot | Metal Type / Qualifier | C++ / Host Binding | Size / Format |
|---|---|---|---|---|
| Vertex | `[[buffer(0)]]` | `constant UiFrameUniforms& frame` | `[enc setVertexBytes:&frame length:32 atIndex:0]` | 32 B inline constant |
| Vertex | `[[buffer(1)]]` | `device const UiPrimitive* prims` | `[enc setVertexBuffer:primBuf_ offset:0 atIndex:1]` | `128 B * primBufCapacity_` (`StorageModeShared`) |
| Fragment | `[[buffer(0)]]` | `constant UiFrameUniforms& frame` | `[enc setFragmentBytes:&frame length:32 atIndex:0]` | 32 B inline constant |
| Fragment | `[[buffer(1)]]` | `device const UiPrimitive* prims` | `[enc setFragmentBuffer:primBuf_ offset:0 atIndex:1]` | Same `primBuf_` |
| Fragment | `[[texture(0)]]` | `texture2d<half, access::sample> msdfAtlas` | `[enc setFragmentTexture:msdfAtlasTex_ atIndex:0]` | `512x256` `RGBA8Unorm` (default), `StorageModeShared`, `ShaderRead` |
| Fragment | Inline sampler | `constexpr sampler(normalized, clamp_to_edge, linear)` | Compiled into shader binary | No `MTLSamplerState` object needed |

**Blend State (`UiEngine.hpp:1121-1128`):**
- `pixelFormat`: Caller-specified `targetFormat` (default `MTLPixelFormatRGBA16Float`; pass `MTLPixelFormatBGRA8Unorm` or `MTLPixelFormatBGRA8Unorm_sRGB` for direct SDR swapchain compositing).
- `blendingEnabled = YES`
- `rgbBlendOperation = MTLBlendOperationAdd`, `sourceRGBBlendFactor = MTLBlendFactorSourceAlpha`, `destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha`
- `alphaBlendOperation = MTLBlendOperationAdd`, `sourceAlphaBlendFactor = MTLBlendFactorOne`, `destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha`
- **Important:** `uiQuadFragment` outputs **un-premultiplied** RGB (`outColor.rgb /= max(outColor.a, 1e-4f)`) specifically for `kUiPrimRoundedBox` (where shadow and foreground are composited internally in premultiplied space before un-premultiplying for the fixed-function blend unit) and saturates the final `half4` output to `[0, 1]`.

### 6.4 Shader Primitive Branch Details (`UiEngine.metal`)

1. **Vertex Expansion (`uiQuadVertex`, lines 50–91):**
   - For `kUiPrimRoundedBox` with `shadowColor.a > 1e-4f && styleParams.z > 0.0f`, expands the rasterized quad on all four sides by `pad = shadowBlur + abs(shadowOffY) + 2.0f` pixels so soft drop shadows never clip against the widget rect!
   - Generates two CCW triangles (`0=(0,0), 1=(1,0), 2=(1,1), 3=(0,0), 4=(1,1), 5=(0,1)`) using `vertexId % 6u` — zero vertex buffer needed!
   - Maps native top-left pixel coordinates `(px.x, px.y)` directly to Metal NDC:
     $$\text{ndc}_x = \frac{p_x}{\text{viewport}_x} \cdot 2 - 1, \qquad \text{ndc}_y = 1 - \frac{p_y}{\text{viewport}_y} \cdot 2$$
2. **Branch 0 — `kUiPrimRoundedBox` (lines 108–149):**
   - Evaluates drop shadow at `local - (0, shadowOffY)` with `shadowMask = 1 - smoothstep(-shadowBlur * 0.5, shadowBlur, dShadow)`.
   - Evaluates box interior with exact Inigo Quilez `sdRoundedBox(local, halfSize, radius)` and `aa = max(fwidth(d) * 0.5, 0.5)`.
   - Evaluates analytical inset border stroke (`innerD = d + borderW`, `borderMask = smoothstep(-aa, aa, innerD) * boxCoverage`) blended cleanly over `fillColor`.
   - Composites foreground over shadow using premultiplied Porter-Duff source-over, discards fully transparent pixels (`outColor.a <= 1e-4f`), un-premultiplies RGB, and multiplies alpha by `clipA * opacity`.
3. **Branch 1 — `kUiPrimMsdfGlyph` (lines 150–163):**
   - Samples `msdfAtlas` with bilinear filtering, evaluates `median3(r, g, b)` and Chlumsky `screenPxRange`, discards if `glyphAlpha <= 1e-4f`, outputs `(fillColor.rgb, fillColor.a * glyphAlpha * clipA * opacity)`.
4. **Branch 2 — `kUiPrimTexturedQuad` (lines 164–176):**
   - Samples `msdfAtlas` (texture slot 0) at `in.uv`, applies rounded-box SDF mask using `styleParams.x` (`cornerRadius`), modulates by `fillColor`, `clipA`, and `opacity`.

### 6.5 Metal Shader Compilation, Preprocessor Contract & Apple Silicon TBDR Tile Analysis

Because `Engine/UI/UiEngine.metal` includes `"UiEngine.h"` (`UiEngine.metal:11-13`) and relies on `#ifdef __METAL_VERSION__` to map `ORRA_UI_FLOAT2/4` and `ORRA_UI_CONST` to Metal `float2/4` and `constant`, you can compile it in two ways:

1. **Offline `.metallib` Build (Production Shipping):**
   ```bash
   xcrun -sdk macosx metal -std=metal3.1 -O2 -Werror \
     -IOrraMetal/Engine/UI -IOrraMetal \
     -c OrraMetal/Engine/UI/UiEngine.metal -o build/UiEngine.air
   xcrun -sdk macosx metallib build/UiEngine.air -o build/UiEngine.metallib
   ```
2. **Runtime Source Compilation (Unit Tests & Dev Tools, matching `tests/RenderTier2Test.mm`):**
   Inline `Engine/UI/UiEngine.h` before `Engine/UI/UiEngine.metal` (replacing `#include "UiEngine.h"`) and call `[device newLibraryWithSource:src options:compileOpts error:&err]`. Because `UiEngine.h` uses an include guard `ORRA_UI_UI_ENGINE_H_INCLUDED`, double inclusion is cleanly avoided.

#### Inter-Stage Vertex-to-Fragment Payload (`ui_detail::UiVertexOut`, 32 Bytes)

```text
struct ui_detail::UiVertexOut  (Metal interpolant footprint = 32 B/vertex)
+---------------+---------------------------------------------------------------+
| Byte Range    | Member & Qualifier                                            |
+---------------+---------------------------------------------------------------+
|   0 ..  15    | float4   clipPos     [[position]]  (NDC x,y, 0.0, 1.0)        |
|  16 ..  23    | float2   pixelPos                  (interpolated display px)  |
|  24 ..  31    | float2   uv                        (interpolated atlas UV)    |
|  32 ..  35    | uint32_t instanceId  [[flat]]      (no interpolation; 1 ALU)  |
+---------------+---------------------------------------------------------------+
```

**Apple Silicon TBDR Efficiency Notes:**
- **Minimal Tiler Parameter Buffer Traffic:** At 6 vertices per primitive, 1,000 UI primitives write only `6,000 × 36 B ≈ 216 KiB` into the Apple Silicon tile-memory parameter buffer (well inside L2/SLC).
- **Zero Per-Widget Render Pass Splits:** Because analytical `scissorAlpha()` runs in the fragment shader, the entire HUD + menu stays inside a single `MTLRenderCommandEncoder` pass (`UiEngine.SingleDrawInstanced`), avoiding TBDR tile store-and-reload round trips (`MTLLoadActionLoad` / `MTLStoreActionStore` happens **once** for the entire UI!).
- **Early Discard & Tile Occupancy:** Both transparent rounded-box corners, clipped scroll pixels (`clipA <= 1e-4f`), and transparent MSDF glyph interiors (`glyphAlpha <= 1e-4f`) call `discard_fragment()`, skipping color-blend ROP writes on unused pixels.
- **Overdraw Discipline:** Avoid stacking > 4 full-screen translucent backdrop panels (`fillColor.a > 0`) on 4K/5K targets. Set `fillColor.a = 0.0f` and `borderColor.a = 0.0f` on pure Flexbox layout wrapper containers (as shown in `RenderTier2Test.mm:1253-1256`) so `buildPrimitives()` omits them completely (`UiEngine.hpp:1014`).

### 6.6 Offline `msdfgen` Unicode Font Atlas Pipeline (Upgrading Beyond Procedural ASCII)

When transitioning from dev HUD labels to shipping multi-language typography (lowercase Latin, diacritics, Cyrillic, CJK, custom serif/sans typefaces), the shader math in `UiEngine.metal:150-163` requires **zero changes** as long as the external atlas follows the `MsdfAtlasData` RGBA8 grid contract:

```mermaid
flowchart LR
    TTF["Source Font\n(.ttf / .otf)"] --> MsdfGen["msdf-atlas-gen\n-type msdf -pxrange 4\n-dimensions 1024 512\n-format png (RGBA8)"]
    MsdfGen --> AtlasPng["Cooked RGBA8 MSDF\nTexture (512 KiB - 2 MiB)"]
    MsdfGen --> GlyphJson["Glyph UV + Advance\nMetrics Table (JSON / OCF1)"]
    AtlasPng --> Upload["replaceRegion ->\nMTLPixelFormatRGBA8Unorm"]
    GlyphJson --> Emit["Emit UiPrimitive\nkUiPrimMsdfGlyph\nwith per-glyph uvRect"]
    Upload --> Frag["Existing uiQuadFragment\nmedian3(R,G,B) +\nChlumsky screenPxRange"]
    Emit --> Frag
```

1. **Pixel Range Parity:** Bake the atlas with `-pxrange 4` (or `6` for ultra-bold display headers) and set `"msdf_px_range": 4.0` in `ui_engine_config.json` so `prim.msdfParams.y` matches the baked texel range exactly.
2. **Alpha Channel / MTSDF Option:** `uiQuadFragment` reads `.rgb` and computes `median3(r, g, b)`. If you bake an MTSDF atlas (putting true single-channel SDF in `A`), the shader remains 100% compatible without changes.
3. **Color Space Invariant:** Always upload MSDF atlases as **linear** `MTLPixelFormatRGBA8Unorm` (NEVER `RGBA8Unorm_sRGB`!) — sRGB gamma decoding warps the `0.5` zero-crossing distance threshold and bloats or erodes glyph strokes.

---

## 7. Compiler-Verified Binary ABI & Byte-Offset Memory Layouts

All offsets and sizes below are compiler-verified on Apple Silicon ARM64 (`LP64`, `clang++ -std=c++20`) and enforced via `static_assert` in `Engine/UI/UiEngine.h`.

### 7.1 `UiPrimitive` — Exact 128 Bytes (1 Apple Silicon Cache Line, 8 × 128-bit Loads)

```text
struct engine::ui::UiPrimitive  (sizeof = 128 B, alignof = 16 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field (simd_float4 / float4) & Component Semantics            |
+---------------+---------------------------------------------------------------+
|   0 ..  15    | rectPx       : [x, y, width, height] in native display pixels |
|  16 ..  31    | clipRectPx   : [xMin, yMin, xMax, yMax] analytical scissor px |
|  32 ..  47    | fillColor    : [r, g, b, a] box fill / glyph tint / quad tint |
|  48 ..  63    | borderColor  : [r, g, b, a] analytical inset stroke RGBA      |
|  64 ..  79    | shadowColor  : [r, g, b, a] analytical drop-shadow RGBA       |
|  80 ..  95    | uvRect       : [uMin, vMin, uMax, vMax] normalized atlas UV   |
|  96 .. 111    | styleParams  : [cornerRadius, borderW, shadowBlur, shadowOffY]|
| 112 .. 127    | msdfParams   : [kind, msdfPxRange, edgeThreshold(0.5), opacity|
+---------------+---------------------------------------------------------------+
Total: 128 bytes == 1x Apple Silicon L1/L2 cache line (0 bytes padding!)
```

### 7.2 `UiFrameUniforms` — Exact 32 Bytes

```text
struct engine::ui::UiFrameUniforms  (sizeof = 32 B, alignof = 8 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field & Semantics                                             |
+---------------+---------------------------------------------------------------+
|   0 ..   7    | viewportPx    : float2 (targetTex.width, targetTex.height)    |
|   8 ..  15    | invViewportPx : float2 (1/max(w,1), 1/max(h,1))               |
|  16 ..  23    | atlasSizePx   : float2 (atlas.width, atlas.height)            |
|  24 ..  27    | uiScale       : float  (accessibility / UI scale factor)      |
|  28 ..  31    | timeSec       : float  (monotonic animation time in seconds)  |
+---------------+---------------------------------------------------------------+
Total: 32 bytes (passed inline via setVertexBytes / setFragmentBytes at index 0)
```

### 7.3 `UiLayoutEngine::UiNode` — Exact 352 Bytes (CPU Retained Pool Entry)

```text
struct engine::ui::UiLayoutEngine::UiNode  (sizeof = 352 B, alignof = 16 B)
+---------------+---------------------------------------------------------------+
| Byte Range    | Field & Layout Breakdown                                      |
+---------------+---------------------------------------------------------------+
|   0 ..  15    | Tree links   : parent(0), firstChild(4), lastChild(8), next(12)|
|  16 ..  99    | style        : FlexStyle (84 B, alignof 4)                    |
|               |   [16..20] dir, align, justify, wMode, hMode + 3 B pad(21..23)|
|               |   [24..47] width, height, minW, minH, maxW, maxH (24 B)       |
|               |   [48..59] flexGrow, flexShrink, flexBasis (12 B)             |
|               |   [60..75] padding[4] L,T,R,B (16 B)                          |
|               |   [76..91] margin[4]  L,T,R,B (16 B)                          |
|               |   [92..95] gap (4 B)                                          |
|               |   [96..98] clipChildren, focusable, visible + 1 B pad (99)    |
| 100 .. 111    | Alignment padding (12 B) to align UiAppearance to 16 bytes    |
| 112 .. 223    | appearance   : UiAppearance (112 B, alignof 16)               |
|               |   [112..191] 5x simd_float4: fill, border, focusBdr, shad, txt|
|               |   [192..219] 7x float: cornerR, bdrW, focBdrW, shBlur, shOffY,|
|               |              fontSizePx, opacity                              |
|               |   [220..223] 4 B struct tail padding                          |
| 224 .. 239    | rect         : UiRect {x, y, w, h} (16 B)                     |
| 240 .. 255    | clipRectPx   : simd_float4 {xMin, yMin, xMax, yMax} (16 B)    |
| 256 .. 263    | intrinsicW (256..259), intrinsicH (260..263)                  |
| 264 .. 327    | textBuf      : std::array<char, 64> (max 63 chars + NUL)      |
| 328 .. 331    | textLen      : uint32_t                                       |
| 332           | isLocalizationKey : bool                                      |
| 333 .. 335    | 3 B padding                                                   |
| 336 .. 351    | explicitFocus: uint32_t[4] {Up, Down, Left, Right} (16 B)     |
+---------------+---------------------------------------------------------------+
Total: 352 bytes (2.75 Apple Silicon cache lines/node; 526 nodes = 185.15 KiB!)
```

### 7.4 MSDF Atlas Texel Layout (`MTLPixelFormatRGBA8Unorm`, 4 B/texel)

```text
1 Texel in msdfAtlasTex_ (512 x 256 x 4 B = 524,288 B = 512 KiB GPU, 0 B CPU post-init)
+-----------+-----------+-----------+-----------+
| Byte 0: R | Byte 1: G | Byte 2: B | Byte 3: A |
+-----------+-----------+-----------+-----------+
| Vertical  | Horizontal| Exact     | Constant  |
| edge dist | edge dist | corner SD | 255 (1.0) |
| (bestDx)  | (bestDy)  | min(R, G) |           |
+-----------+-----------+-----------+-----------+
Encoding: uint8 = lround(clamp(0.5 + dist / (2 * rangeNorm), 0, 1) * 255)
Grid: 16 cols x 8 rows of 32x32 px cells -> 128 slots (ASCII 32..126 in slots 0..94)
```

---

## 8. Complete API Reference Catalog

### 8.1 Constants & Enumerations (`Engine/UI/UiEngine.h` & `UiEngine.hpp`)

| Symbol | Underlying Type | Values / Default | Meaning |
|---|---|---|---|
| `kUiMaxPrimitives` | `uint32_t` | `8192u` | Default max `UiPrimitive` instances per frame (`8192 * 128 B = 1 MiB`) |
| `kUiMsdfAtlasWidth` | `uint32_t` | `512u` | Default procedural MSDF atlas width in texels |
| `kUiMsdfAtlasHeight` | `uint32_t` | `256u` | Default procedural MSDF atlas height in texels |
| `kUiMsdfCellPx` | `uint32_t` | `32u` | Default MSDF glyph cell width/height in texels |
| `kUiMsdfPxRange` | `float` | `4.0f` | Default MSDF signed distance half-range in atlas texels |
| `kInvalidUiNode` | `uint32_t` | `UINT32_MAX` | Sentinel index for null node / empty child / unset focus override |
| `UiPrimitiveKind` | `uint32_t` | `kUiPrimRoundedBox = 0`, `kUiPrimMsdfGlyph = 1`, `kUiPrimTexturedQuad = 2` | Fragment shader branch selector encoded in `msdfParams.x` |
| `FlexDirection` | `uint8_t` | `Row = 0`, `Column = 1` | Main axis orientation of Flexbox container |
| `FlexAlign` | `uint8_t` | `Start = 0`, `Center = 1`, `End = 2`, `Stretch = 3` | Cross-axis alignment of children (`alignItems`) |
| `FlexJustify` | `uint8_t` | `Start = 0`, `Center = 1`, `End = 2`, `SpaceBetween = 3`, `SpaceAround = 4` | Main-axis free-space distribution (`justifyContent`) |
| `SizeMode` | `uint8_t` | `Auto = 0`, `FixedPx = 1`, `Percent = 2` | Sizing strategy for `widthMode` and `heightMode` |
| `FocusDir` | `uint8_t` | `Up = 0`, `Down = 1`, `Left = 2`, `Right = 3` | Directional gamepad/keyboard focus movement & override slot index |

### 8.2 Data Structures (`UiNodeId`, `UiRect`, `FlexStyle`, `UiAppearance`, `MsdfAtlasData`)

| Type | Member / Method | Default / Return | Notes |
|---|---|---|---|
| `UiNodeId` | `index`, `valid()`, `operator==` | `kInvalidUiNode` | Lightweight 4-byte value handle into `UiLayoutEngine::nodes_` |
| `UiRect` | `x, y, w, h`, `right()`, `bottom()`, `centerX()`, `centerY()` | `0.0f` | Resolved native-pixel rectangle (top-left origin) |
| `FlexStyle` | `direction`, `alignItems`, `justifyContent`, `widthMode`, `heightMode`, `width`, `height`, `minWidth`, `minHeight`, `maxWidth` (`1e6f`), `maxHeight` (`1e6f`), `flexGrow` (`0`), `flexShrink` (`1`), `flexBasis` (`-1`), `padding[4]`, `margin[4]`, `gap`, `clipChildren`, `focusable`, `visible` (`true`) | 84 B | Padding & margin order is strictly `{left, top, right, bottom}` |
| `UiAppearance` | `fillColor`, `borderColor`, `focusedBorderColor`, `shadowColor`, `textColor`, `cornerRadiusPx` (`6`), `borderWidthPx` (`1.5`), `focusedBorderWidthPx` (`3`), `shadowBlurPx` (`8`), `shadowOffsetYPx` (`3`), `fontSizePx` (`22`), `opacity` (`1`) | 112 B | Colors are linear RGBA `[0..1]`; pixel sizes scale by `accessibilityScale_` |
| `MsdfAtlasData` | `width`, `height`, `cellPx`, `rgba8`, `glyphUvRect(char ch)` | `512, 256, 32` | `glyphUvRect` clamps non-`32..126` chars to slot `0` (space) |
| Free function | `generateProceduralMsdfAtlas(const UiEngineConfig& cfg = {})` | `MsdfAtlasData` | Allocates & populates RGBA8 MSDF atlas once at init |

### 8.3 `LocalizationTable` Methods (`UiEngine.hpp:197-260`)

| Method | Signature | Complexity / Alloc | Behavior |
|---|---|---|---|
| `setLocale` | `void setLocale(std::string_view locale)` | O(len) | Updates active locale tag (default `"en-US"`) |
| `locale` | `std::string_view locale() const noexcept` | O(1), 0 alloc | Returns active locale identifier |
| `setString` | `void setString(std::string_view key, std::string_view value)` | O(1) avg | Updates existing key in place or inserts into collision-chained bucket |
| `resolve` | `std::string_view resolve(std::string_view key) const noexcept` | **O(1) avg, 0 alloc** | Returns localized string view, or `key` itself if missing |

### 8.4 `UiLayoutEngine` Methods (`UiEngine.hpp:535-1090`)

| Method | Signature | Hot-Path Alloc | Behavior & Edge Cases |
|---|---|---|---|
| Constructors | `UiLayoutEngine()` / `explicit UiLayoutEngine(const UiEngineConfig& cfg)` | Init only | Default reserves 64 nodes; config ctor calls `applyConfig(cfg)` |
| `applyConfig` | `void applyConfig(const UiEngineConfig& cfg)` | Init only | Sets `maxPrimitives_`, scale clamp bounds, `msdfPxRange_`, default locale, and reserves `initialNodeReserve` |
| `setMaxPrimitives` / `maxPrimitives` | `void setMaxPrimitives(uint32_t maxPrims)` / `uint32_t maxPrimitives() const noexcept` | May grow `primitives_` | Enforces minimum of `64u` |
| `reserve` | `void reserve(size_t maxNodes)` | Init only | Pre-reserves `nodes_`, `topoOrder_`, `childScratch_` (128), `primitives_` (`min(maxNodes*8, maxPrimitives_)`) |
| `clear` | `void clear() noexcept` | **0 alloc** | Clears node/order/primitive vectors while retaining capacity; resets `focusedNode_` |
| `createNode` | `UiNodeId createNode(const FlexStyle& style = {}, const UiAppearance& appearance = {})` | 0 alloc if reserved | Appends `UiNode` to flat pool and returns its `UiNodeId` |
| `appendChild` | `void appendChild(UiNodeId parentId, UiNodeId childId) noexcept` | **0 alloc** | Links child at parent's tail in O(1); ignores invalid or self-parenting IDs |
| `setText` | `void setText(UiNodeId id, std::string_view text, bool isLocKey = false) noexcept` | **0 alloc** | Copies up to 63 bytes into `textBuf` + NUL terminator; marks `isLocalizationKey` |
| `setFocusOverride` | `void setFocusOverride(UiNodeId from, FocusDir dir, UiNodeId target) noexcept` | **0 alloc** | Overrides spatial neighbor lookup for direction `dir` |
| `setAccessibilityScale` / `accessibilityScale` | `void setAccessibilityScale(float scale) noexcept` / `float accessibilityScale() const noexcept` | **0 alloc** | Clamps `scale` to `[accessibilityScaleMin_, accessibilityScaleMax_]` |
| `localization` | `LocalizationTable& localization() noexcept` (const/non-const) | **0 alloc** | Direct access to owned localization table |
| `setFocused` / `focused` | `void setFocused(UiNodeId id) noexcept` / `UiNodeId focused() const noexcept` | **0 alloc** | Only updates focus if `id` is valid and `style.focusable == true` |
| `node` / `rect` / `nodeCount` | `UiNode& node(UiNodeId)` / `const UiRect& rect(UiNodeId)` / `uint32_t nodeCount()` | **0 alloc** | Direct O(1) indexed access (caller ensures `id.valid() && id.index < nodeCount()`) |
| `resolvedText` | `std::string_view resolvedText(UiNodeId id) const noexcept` | **0 alloc** | Resolves localization key if flagged, else raw `textBuf` view |
| `solveLayout` | `void solveLayout(UiNodeId rootId, float viewportW, float viewportH) noexcept` | **0 alloc** | Executes BFS + Pass 1 intrinsic measure + Pass 2 Flexbox placement & clip propagation |
| `moveFocus` | `UiNodeId moveFocus(FocusDir dir) noexcept` | **0 alloc** | Moves focus via explicit override or directional nearest-neighbor score |
| `buildPrimitives` | `std::span<const UiPrimitive> buildPrimitives(const MsdfAtlasData& atlas) noexcept` | **0 alloc** | Emits rounded boxes + MSDF glyphs in `topoOrder_` up to `maxPrimitives_` |

### 8.5 `UiMetalRenderer` Methods (`UiEngine.hpp:1097-1255`, `#ifdef __OBJC__`)

| Method | Signature | Behavior |
|---|---|---|
| `initialize` (config) | `bool initialize(id<MTLDevice> dev, id<MTLLibrary> lib, const UiEngineConfig& cfg, MTLPixelFormat targetFormat = MTLPixelFormatRGBA16Float, std::string* errorOut = nullptr)` | Compiles `uiQuadVertex`/`uiQuadFragment` render PSO, allocates initial `primBuf_` (`min(1024, maxPrimitives)`), generates & uploads MSDF `RGBA8Unorm` texture, frees CPU `rgba8` vector |
| `initialize` (default) | `bool initialize(id<MTLDevice> dev, id<MTLLibrary> lib, MTLPixelFormat targetFormat = MTLPixelFormatRGBA16Float, std::string* errorOut = nullptr)` | Convenience overload forwarding `UiEngineConfig{}` |
| `encodeRenderPass` | `void encodeRenderPass(id<MTLCommandBuffer> cmd, id<MTLTexture> targetTex, std::span<const UiPrimitive> primitives, float uiScale = 1.0f, float timeSec = 0.0f, bool clearTarget = false, MTLClearColor clearColor = ...)` | Clamps to `maxPrimitives_`, grows `primBuf_` geometrically up to `maxPrimitives_` if needed, copies `primitives`, opens render pass (`Load` or `Clear`), and issues **1** instanced draw call (`6` verts × `count` instances) |
| Accessors | `maxPrimitives()`, `atlasData()`, `msdfAtlasTexture()` | Returns configured primitive ceiling, CPU atlas dimension struct, and `id<MTLTexture>` |

---

## 9. Mirrored JSON Configuration Schema & Override Recipes

`UiEngineConfig::fromConfig()` (`UiEngine.hpp:143-191`) strictly validates `Engine/Config/UI/ui_engine_config.json` (registry key `"UI/UiEngine"`) using `ConfigReader::finishStrict()` (unknown keys or out-of-range values fail loudly with `ConfigErrorCode`).

### 9.1 Complete Configuration Schema Table

| JSON Key | C++ Field (`UiEngineConfig`) | Type | Default | Valid Range | Validation / Behavior Notes |
|---|---|---|---|---|---|
| `schema_version` | — | `uint32` | `1` | `== 1` | Required exact schema version |
| `max_primitives` | `maxPrimitives` | `uint32` | `8192` | `[64, 16777216]` | Hard cap on `UiPrimitive` instances per frame (`* 128 B` GPU buffer cap) |
| `initial_node_reserve` | `initialNodeReserve` | `int64 -> size_t` | `1024` | `[16, 1048576]` | Pre-reserved node pool capacity (`* 352 B` CPU) |
| `msdf_atlas_width` | `msdfAtlasWidth` | `uint32` | `512` | `[64, 16384]` | MSDF atlas texture width in pixels |
| `msdf_atlas_height` | `msdfAtlasHeight` | `uint32` | `256` | `[64, 16384]` | MSDF atlas texture height in pixels |
| `msdf_cell_px` | `msdfCellPx` | `uint32` | `32` | `[8, 512]` | Per-glyph square cell dimension (must fit 95 cells: `(W/cell)*(H/cell) >= 95`) |
| `msdf_px_range` | `msdfPxRange` | `float` | `4.0` | `[1.0, 32.0]` | Distance field half-range in atlas texels (`>= 4.0` recommended for clean 4K AA) |
| `default_locale` | `defaultLocale` | `string` | `"en-US"` | non-empty | Initial `LocalizationTable` locale tag |
| `accessibility_scale_min` | `accessibilityScaleMin` | `float` | `0.75` | `[0.25, 2.0]` | Lower clamp bound for `setAccessibilityScale()` |
| `accessibility_scale_max` | `accessibilityScaleMax` | `float` | `2.5` | `[0.5, 4.0]` | Upper clamp bound; cross-checked `min <= max` (`RangeViolation` if inverted) |
| `default_accessibility_scale` | `defaultAccessibilityScale` | `float` | `1.0` | `[0.25, 4.0]` | Initial UI scale, clamped to `[min, max]` in `applyConfig()` |
| `default_appearance.fill_color` | `defaultAppearance.fillColor` | `float[4]` | `[0.12, 0.14, 0.18, 0.92]` | `[0.0, 1.0]` each | Panel fill RGBA |
| `default_appearance.border_color` | `defaultAppearance.borderColor` | `float[4]` | `[0.35, 0.42, 0.52, 0.85]` | `[0.0, 1.0]` each | Unfocused border RGBA |
| `default_appearance.focused_border_color` | `defaultAppearance.focusedBorderColor` | `float[4]` | `[0.95, 0.78, 0.32, 1.0]` | `[0.0, 1.0]` each | Gamepad-focused highlight border RGBA |
| `default_appearance.shadow_color` | `defaultAppearance.shadowColor` | `float[4]` | `[0.0, 0.0, 0.0, 0.45]` | `[0.0, 1.0]` each | Analytical drop shadow RGBA |
| `default_appearance.text_color` | `defaultAppearance.textColor` | `float[4]` | `[0.95, 0.96, 0.98, 1.0]` | `[0.0, 1.0]` each | MSDF glyph foreground RGBA |
| `default_appearance.corner_radius_px` | `defaultAppearance.cornerRadiusPx` | `float` | `6.0` | `[0.0, 256.0]` | Rounded box corner radius in logical px |
| `default_appearance.border_width_px` | `defaultAppearance.borderWidthPx` | `float` | `1.5` | `[0.0, 64.0]` | Unfocused analytical border width in logical px |
| `default_appearance.focused_border_width_px` | `defaultAppearance.focusedBorderWidthPx` | `float` | `3.0` | `[0.0, 64.0]` | Focused analytical border width in logical px |
| `default_appearance.shadow_blur_px` | `defaultAppearance.shadowBlurPx` | `float` | `8.0` | `[0.0, 128.0]` | Drop-shadow blur radius in logical px |
| `default_appearance.shadow_offset_y_px` | `defaultAppearance.shadowOffsetYPx` | `float` | `3.0` | `[-128.0, 128.0]` | Vertical drop-shadow offset in logical px |
| `default_appearance.font_size_px` | `defaultAppearance.fontSizePx` | `float` | `22.0` | `[6.0, 256.0]` | MSDF glyph height in logical px |
| `default_appearance.opacity` | `defaultAppearance.opacity` | `float` | `1.0` | `[0.0, 1.0]` | Primitive-wide alpha multiplier |

### 9.2 Project Override Recipes

#### High-Contrast 4K Living-Room TV Accessibility Override (`Game/Config/Overrides/UI/ui_engine_config.json`)
```json
{
  "schema_version": 1,
  "max_primitives": 16384,
  "initial_node_reserve": 1024,
  "msdf_atlas_width": 512,
  "msdf_atlas_height": 256,
  "msdf_cell_px": 32,
  "msdf_px_range": 4.0,
  "default_locale": "en-US",
  "accessibility_scale_min": 1.0,
  "accessibility_scale_max": 2.5,
  "default_accessibility_scale": 1.5,
  "default_appearance": {
    "fill_color": [0.04, 0.05, 0.07, 0.96],
    "border_color": [0.75, 0.80, 0.88, 0.95],
    "focused_border_color": [1.0, 0.86, 0.18, 1.0],
    "shadow_color": [0.0, 0.0, 0.0, 0.72],
    "text_color": [1.0, 1.0, 1.0, 1.0],
    "corner_radius_px": 8.0,
    "border_width_px": 2.0,
    "focused_border_width_px": 4.0,
    "shadow_blur_px": 10.0,
    "shadow_offset_y_px": 4.0,
    "font_size_px": 26.0,
    "opacity": 1.0
  }
}
```

---

## 10. Production C++20 & Metal Engineering Recipes

### 10.1 Recipe 1: Zero-Allocation 4K Post-TAA Combat HUD (Health, Posture, Exertion & Boss Bar)

```objc
#import "Engine/UI/UiEngine.hpp"
#include "Engine/Core/Config.hpp"
#include <cstdio>

struct CombatHud {
    engine::ui::UiLayoutEngine layout;
    engine::ui::UiNodeId root{};
    engine::ui::UiNodeId healthFill{};
    engine::ui::UiNodeId postureFill{};
    engine::ui::UiNodeId bossBanner{};
    engine::ui::UiNodeId bossFill{};
    engine::ui::UiNodeId statusLabel{};

    bool initialize( engine::core::ConfigRegistry& cfgReg ) {
        auto cfgRes = engine::ui::UiEngineConfig::loadDefaultConfig( cfgReg );
        if ( !cfgRes ) return false;
        const auto& cfg = *cfgRes.value();
        layout.applyConfig( cfg );

        // Localization entries (zero-alloc resolution during layout & emit)
        layout.localization().setString( "hud.boss.kiln", "KILN WARDEN" );
        layout.localization().setString( "hud.parry.ready", "GUARD READY" );
        layout.localization().setString( "hud.parry.exhausted", "RECOVERY" );

        using namespace engine::ui;
        UiAppearance invisible{};
        invisible.fillColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
        invisible.borderColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
        invisible.shadowColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };

        // Full-viewport root: Column with SpaceBetween pushes Boss Bar to top & Player HUD to bottom
        FlexStyle rootS{};
        rootS.direction = FlexDirection::Column;
        rootS.justifyContent = FlexJustify::SpaceBetween;
        rootS.alignItems = FlexAlign::Stretch;
        rootS.padding = { 64.f, 48.f, 64.f, 56.f };
        root = layout.createNode( rootS, invisible );

        // --- Top Boss Bar ---
        FlexStyle bossRowS{};
        bossRowS.direction = FlexDirection::Column;
        bossRowS.alignItems = FlexAlign::Center;
        bossRowS.gap = 8.f;
        UiNodeId bossRow = layout.createNode( bossRowS, invisible );
        layout.appendChild( root, bossRow );

        UiAppearance titleApp = cfg.defaultAppearance;
        titleApp.fillColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
        titleApp.borderColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
        titleApp.fontSizePx = 28.f;
        bossBanner = layout.createNode( FlexStyle{}, titleApp );
        layout.setText( bossBanner, "hud.boss.kiln", true );
        layout.appendChild( bossRow, bossBanner );

        FlexStyle bossTrackS{};
        bossTrackS.direction = FlexDirection::Row;
        bossTrackS.widthMode = SizeMode::FixedPx;
        bossTrackS.heightMode = SizeMode::FixedPx;
        bossTrackS.width = 960.f;
        bossTrackS.height = 18.f;
        bossTrackS.padding = { 2.f, 2.f, 2.f, 2.f };
        bossTrackS.clipChildren = true;
        UiNodeId bossTrack = layout.createNode( bossTrackS, cfg.defaultAppearance );
        layout.appendChild( bossRow, bossTrack );

        FlexStyle fillS{};
        fillS.widthMode = SizeMode::Percent;
        fillS.heightMode = SizeMode::Percent;
        fillS.width = 100.f;
        fillS.height = 100.f;
        UiAppearance bossFillApp = cfg.defaultAppearance;
        bossFillApp.fillColor = simd_float4{ 0.78f, 0.14f, 0.16f, 1.0f };
        bossFillApp.borderWidthPx = 0.f;
        bossFillApp.shadowBlurPx = 0.f;
        bossFillApp.cornerRadiusPx = 3.f;
        bossFill = layout.createNode( fillS, bossFillApp );
        layout.appendChild( bossTrack, bossFill );

        // --- Bottom-Left Player Gauges ---
        FlexStyle playerColS{};
        playerColS.direction = FlexDirection::Column;
        playerColS.widthMode = SizeMode::FixedPx;
        playerColS.width = 520.f;
        playerColS.gap = 10.f;
        playerColS.padding = { 16.f, 14.f, 16.f, 14.f };
        UiNodeId playerPanel = layout.createNode( playerColS, cfg.defaultAppearance );
        layout.appendChild( root, playerPanel );

        FlexStyle barTrackS{};
        barTrackS.direction = FlexDirection::Row;
        barTrackS.widthMode = SizeMode::Percent;
        barTrackS.heightMode = SizeMode::FixedPx;
        barTrackS.width = 100.f;
        barTrackS.height = 16.f;
        barTrackS.clipChildren = true;

        UiAppearance trackApp = cfg.defaultAppearance;
        trackApp.fillColor = simd_float4{ 0.05f, 0.06f, 0.08f, 0.95f };
        trackApp.shadowBlurPx = 0.f;

        UiNodeId hpTrack = layout.createNode( barTrackS, trackApp );
        layout.appendChild( playerPanel, hpTrack );
        UiAppearance hpApp = bossFillApp;
        hpApp.fillColor = simd_float4{ 0.22f, 0.72f, 0.36f, 1.0f };
        healthFill = layout.createNode( fillS, hpApp );
        layout.appendChild( hpTrack, healthFill );

        UiNodeId posTrack = layout.createNode( barTrackS, trackApp );
        layout.appendChild( playerPanel, posTrack );
        UiAppearance posApp = bossFillApp;
        posApp.fillColor = simd_float4{ 0.92f, 0.74f, 0.24f, 1.0f };
        postureFill = layout.createNode( fillS, posApp );
        layout.appendChild( posTrack, postureFill );

        statusLabel = layout.createNode( FlexStyle{}, titleApp );
        layout.node( statusLabel ).appearance.fontSizePx = 18.f;
        layout.setText( statusLabel, "hud.parry.ready", true );
        layout.appendChild( playerPanel, statusLabel );
        return true;
    }

    // Zero heap allocations per frame!
    void updateAndEncode( id<MTLCommandBuffer> cmd, id<MTLTexture> swapchain4K,
                          engine::ui::UiMetalRenderer& renderer,
                          float hp01, float posture01, float boss01, bool exhausted, float timeSec ) {
        layout.node( healthFill ).style.width  = std::clamp( hp01, 0.f, 1.f ) * 100.f;
        layout.node( postureFill ).style.width = std::clamp( posture01, 0.f, 1.f ) * 100.f;
        layout.node( bossFill ).style.width    = std::clamp( boss01, 0.f, 1.f ) * 100.f;
        layout.setText( statusLabel, exhausted ? "hud.parry.exhausted" : "hud.parry.ready", true );

        layout.solveLayout( root, float( swapchain4K.width ), float( swapchain4K.height ) );
        const auto prims = layout.buildPrimitives( renderer.atlasData() );
        // clearTarget = false composites over existing post-TAA AgX-tonemapped 4K swapchain!
        renderer.encodeRenderPass( cmd, swapchain4K, prims, layout.accessibilityScale(), timeSec, false );
    }
};
```

### 10.2 Recipe 2: Clipped Scrollable Gamepad Menu with Explicit Focus Wrap-Around

```cpp
#include "Engine/UI/UiEngine.hpp"
#include <algorithm>
#include <vector>

struct ScrollableSettingsMenu {
    engine::ui::UiLayoutEngine ui;
    engine::ui::UiNodeId root{};
    engine::ui::UiNodeId viewport{};
    engine::ui::UiNodeId scrollContent{};
    std::vector<engine::ui::UiNodeId> items;
    float scrollOffsetPx = 0.f;
    static constexpr float kRowHeightPx = 64.f;
    static constexpr float kRowGapPx = 8.f;

    void build( uint32_t itemCount, const engine::ui::UiEngineConfig& cfg ) {
        using namespace engine::ui;
        ui.applyConfig( cfg );

        FlexStyle rootS{};
        rootS.direction = FlexDirection::Column;
        rootS.alignItems = FlexAlign::Center;
        rootS.justifyContent = FlexJustify::Center;
        UiAppearance scrim = cfg.defaultAppearance;
        scrim.fillColor = simd_float4{ 0.02f, 0.03f, 0.05f, 0.72f };
        scrim.borderWidthPx = 0.f;
        scrim.cornerRadiusPx = 0.f;
        root = ui.createNode( rootS, scrim );

        // Clipped scroll viewport (analytical 1-px AA scissor!)
        FlexStyle vpS{};
        vpS.direction = FlexDirection::Column;
        vpS.widthMode = SizeMode::FixedPx;
        vpS.heightMode = SizeMode::FixedPx;
        vpS.width = 760.f;
        vpS.height = 480.f;
        vpS.padding = { 16.f, 16.f, 16.f, 16.f };
        vpS.clipChildren = true;
        viewport = ui.createNode( vpS, cfg.defaultAppearance );
        ui.appendChild( root, viewport );

        // Scrollable inner column shifted via margin[1] = -scrollOffsetPx
        FlexStyle contentS{};
        contentS.direction = FlexDirection::Column;
        contentS.widthMode = SizeMode::Percent;
        contentS.width = 100.f;
        contentS.gap = kRowGapPx;
        UiAppearance none{};
        none.fillColor = none.borderColor = none.shadowColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
        scrollContent = ui.createNode( contentS, none );
        ui.appendChild( viewport, scrollContent );

        items.clear();
        items.reserve( itemCount );
        for ( uint32_t i = 0; i < itemCount; ++i ) {
            FlexStyle rowS{};
            rowS.widthMode = SizeMode::Percent;
            rowS.heightMode = SizeMode::FixedPx;
            rowS.width = 100.f;
            rowS.height = kRowHeightPx;
            rowS.padding = { 20.f, 0.f, 20.f, 0.f };
            rowS.focusable = true;
            UiNodeId row = ui.createNode( rowS, cfg.defaultAppearance );
            char buf[32];
            std::snprintf( buf, sizeof( buf ), "OPTION %02u", i + 1u );
            ui.setText( row, buf, false );
            ui.appendChild( scrollContent, row );
            items.push_back( row );
        }

        // Explicit cyclic wrap-around from last item -> first item and vice versa
        if ( items.size() >= 2u ) {
            ui.setFocusOverride( items.front(), FocusDir::Up, items.back() );
            ui.setFocusOverride( items.back(), FocusDir::Down, items.front() );
            ui.setFocused( items.front() );
        }
    }

    void navigate( engine::ui::FocusDir dir, float viewportW, float viewportH ) {
        const auto next = ui.moveFocus( dir );
        // Keep focused row comfortably inside the clipped viewport
        ui.solveLayout( root, viewportW, viewportH );
        const auto vpR = ui.rect( viewport );
        const auto itemR = ui.rect( next );
        const float s = ui.accessibilityScale();
        if ( itemR.bottom() > vpR.bottom() - 16.f * s ) {
            scrollOffsetPx += ( itemR.bottom() - ( vpR.bottom() - 16.f * s ) ) / s;
        } else if ( itemR.y < vpR.y + 16.f * s ) {
            scrollOffsetPx -= ( ( vpR.y + 16.f * s ) - itemR.y ) / s;
        }
        const float maxScroll =
            std::max( 0.f, float( items.size() ) * ( kRowHeightPx + kRowGapPx ) - 448.f );
        scrollOffsetPx = std::clamp( scrollOffsetPx, 0.f, maxScroll );
        ui.node( scrollContent ).style.margin[1] = -scrollOffsetPx;
        ui.solveLayout( root, viewportW, viewportH );
    }
};
```

### 10.3 Recipe 3: Emitting Custom `kUiPrimTexturedQuad` Primitives & Appending to a Batch

Because `UiMetalRenderer::encodeRenderPass()` accepts any `std::span<const UiPrimitive>`, you can combine `UiLayoutEngine::buildPrimitives()` with custom icon/portrait primitives (note that `UiEngine.metal` samples `[[texture(0)]]`, so custom textured quads share the bound atlas unless you bind a dedicated icon atlas on a second pass):

```cpp
std::vector<engine::ui::UiPrimitive> frameBatch;
frameBatch.reserve( 2048u ); // Pre-allocated once at startup

const auto layoutPrims = layout.buildPrimitives( renderer.atlasData() );
frameBatch.assign( layoutPrims.begin(), layoutPrims.end() );

// Append a custom rounded textured quad inside a resolved placeholder node rect
const engine::ui::UiRect iconRect = layout.rect( iconSlotNode );
engine::ui::UiPrimitive quad{};
quad.rectPx      = simd_float4{ iconRect.x, iconRect.y, iconRect.w, iconRect.h };
quad.clipRectPx  = layout.node( iconSlotNode ).clipRectPx;
quad.fillColor   = simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f };
quad.uvRect      = simd_float4{ 0.0f, 0.0f, 0.25f, 0.25f };
quad.styleParams = simd_float4{ 8.0f * layout.accessibilityScale(), 0.f, 0.f, 0.f };
quad.msdfParams  = simd_float4{ float( engine::ui::kUiPrimTexturedQuad ), 4.0f, 0.5f, 1.0f };
frameBatch.push_back( quad );
```

### 10.4 Recipe 4: Safe Triple-Buffered Frame Synchronization Around `UiMetalRenderer`

`UiMetalRenderer` holds a single `MTLResourceStorageModeShared` instance buffer (`primBuf_`) (`UiEngine.hpp:1138,1198`). In a triple-buffered swapchain with up to 3 frames in flight, writing `primBuf_.contents` on Frame `N+1` while the GPU is still reading Frame `N`'s UI pass causes a data race (visual flicker or torn rects). Guard submission cleanly with a 3-slot `UiMetalRenderer` ring or a `dispatch_semaphore_t` synchronized on `[cmd addCompletedHandler:]`:

```objc
// Pattern A: 3-slot per-frame-in-flight renderer instances sharing the same MTLLibrary
// Cost per extra slot: only 128 KiB initial primBuf_ (atlas can be shared or per-slot 512 KiB).
// Pattern B: Synchronize UI encoding after prior frame's UI completion or use 1 UiMetalRenderer per in-flight slot.
std::array<engine::ui::UiMetalRenderer, 3> uiRenderers;
uint32_t frameSlot = frameIndex % 3u;
// Wait on frame-in-flight semaphore before mutating uiRenderers[frameSlot]
uiRenderers[frameSlot].encodeRenderPass( cmd, drawable.texture, prims, scale, timeSec, false );
```

### 10.5 Recipe 5: World-Space Lock-On Reticle & Enemy Posture Bar Projected to Native 4K UI

Because `UiMetalRenderer::encodeRenderPass()` accepts any `std::span<const UiPrimitive>`, diegetic world-space HUD markers (lock-on reticles, enemy posture gauges, offscreen threat chevrons) project from 3D world coordinates (`cm`) through the camera's `viewProj` matrix straight into native display pixels and append to the **same single draw call** as the Flexbox HUD—preserving razor-sharp post-TAA legibility with zero extra render passes:

```cpp
#include "Engine/UI/UiEngine.hpp"
#include <algorithm>
#include <simd/simd.h>
#include <vector>

inline bool projectWorldToNativePx( simd_float3 worldPosCm, simd_float4x4 viewProj,
                                    float viewportW, float viewportH,
                                    simd_float2& outPx ) noexcept {
    const simd_float4 clip = simd_mul( viewProj, simd_make_float4( worldPosCm, 1.0f ) );
    if ( clip.w <= 1e-4f ) {
        return false; // Behind camera near plane
    }
    const simd_float3 ndc = simd_make_float3( clip.x, clip.y, clip.z ) / clip.w;
    if ( ndc.x < -1.05f || ndc.x > 1.05f || ndc.y < -1.05f || ndc.y > 1.05f ) {
        return false; // Outside frustum margin
    }
    // Inverse of UiEngine.metal uiQuadVertex NDC mapping:
    //   ndc.x = px.x * (2/W) - 1  => px.x = (ndc.x * 0.5 + 0.5) * W
    //   ndc.y = 1 - px.y * (2/H)  => px.y = (0.5 - ndc.y * 0.5) * H
    outPx = simd_float2{ ( ndc.x * 0.5f + 0.5f ) * viewportW,
                         ( 0.5f - ndc.y * 0.5f ) * viewportH };
    return true;
}

inline void appendEnemyPostureBar( std::vector<engine::ui::UiPrimitive>& batch,
                                   uint32_t maxPrims, simd_float3 headWorldCm,
                                   simd_float4x4 viewProj, float viewportW, float viewportH,
                                   float hp01, float posture01, float uiScale ) noexcept {
    if ( batch.size() + 3u > maxPrims ) return;
    simd_float2 anchor{};
    if ( !projectWorldToNativePx( headWorldCm, viewProj, viewportW, viewportH, anchor ) ) return;

    const float barW = 148.f * uiScale;
    const float barH = 10.f * uiScale;
    const float x0 = anchor.x - 0.5f * barW;
    const float y0 = anchor.y - 28.f * uiScale;
    const simd_float4 fullClip{ 0.f, 0.f, viewportW, viewportH };

    auto makeBox = [&]( float x, float y, float w, float h, simd_float4 fill,
                        simd_float4 border, float borderW, float radius ) {
        engine::ui::UiPrimitive p{};
        p.rectPx      = simd_float4{ x, y, w, h };
        p.clipRectPx  = fullClip;
        p.fillColor   = fill;
        p.borderColor = border;
        p.shadowColor = simd_float4{ 0.f, 0.f, 0.f, 0.5f };
        p.uvRect      = simd_float4{ 0.f, 0.f, 1.f, 1.f };
        p.styleParams = simd_float4{ radius * uiScale, borderW * uiScale, 4.f * uiScale, 2.f * uiScale };
        p.msdfParams  = simd_float4{ float( engine::ui::kUiPrimRoundedBox ), 4.f, 0.5f, 1.f };
        return p;
    };

    // 1. Dark translucent backing track
    batch.push_back( makeBox( x0, y0, barW, barH,
                              simd_float4{ 0.05f, 0.06f, 0.08f, 0.88f },
                              simd_float4{ 0.45f, 0.50f, 0.58f, 0.80f }, 1.25f, 3.f ) );
    // 2. Crimson health fill
    batch.push_back( makeBox( x0 + 2.f * uiScale, y0 + 2.f * uiScale,
                              std::max( 0.f, ( barW - 4.f * uiScale ) * std::clamp( hp01, 0.f, 1.f ) ),
                              barH - 4.f * uiScale,
                              simd_float4{ 0.82f, 0.16f, 0.18f, 1.0f },
                              simd_float4{ 0.f, 0.f, 0.f, 0.f }, 0.f, 2.f ) );
    // 3. Center-outward golden posture buildup bar directly below health
    const float posW = barW * std::clamp( posture01, 0.f, 1.f );
    batch.push_back( makeBox( anchor.x - 0.5f * posW, y0 + barH + 3.f * uiScale,
                              posW, 5.f * uiScale,
                              simd_float4{ 0.98f, 0.78f, 0.22f, 1.0f },
                              simd_float4{ 0.f, 0.f, 0.f, 0.f }, 0.f, 2.f ) );
}
```

### 10.6 Recipe 6: Validating Config Overrides & Negative-Control Rejection via `ConfigRegistry`

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/UI/UiEngine.hpp"
#include <cassert>

void verifyUiConfigContract( engine::core::ConfigRegistry& registry ) {
    // 1. Default config load from Engine/Config/UI/ui_engine_config.json
    auto def = engine::ui::UiEngineConfig::loadDefaultConfig( registry );
    assert( def && def.value()->maxPrimitives == engine::ui::kUiMaxPrimitives );
    assert( def.value()->defaultLocale == "en-US" );

    // 2. Negative control: inverted accessibility_scale_min > accessibility_scale_max MUST fail loudly!
    engine::core::ConfigObject badObj{}; // parsed from malformed JSON with min=2.5, max=0.75
    auto rejected = engine::ui::UiEngineConfig::fromConfig( badObj, "test_invalid_ui.json" );
    assert( !rejected ); // Produces ConfigErrorCode::RangeViolation or MissingKey
}
```

---

## 11. Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9

### 11.1 Exact Component Memory Breakdown (526-Widget 4K Stress Benchmark)

Exact figures derived from compiler-verified `sizeof` and `tests/EngineMemoryAuditTest.mm:1224-1291`:

| Component | OrraMetal Allocation | Exact Bytes (526 Widgets) | Scaling Formula |
|---|---|---|---|
| `UiLayoutEngine` object itself | Stack / inline | `224 B` | Constant |
| `nodes_` (`std::vector<UiNode>`) | 1024 reserved (or 526+) × `352 B` | `185.15 KiB` (live) / `352 KiB` (1024 reserve) | `352 B × capacity` |
| `topoOrder_` (`std::vector<uint32_t>`) | `uint32_t` × capacity | `2.05 KiB` (526) / `4 KiB` (1024) | `4 B × capacity` |
| `childScratch_` (`std::vector<ChildCalc>`) | `128 × 36 B` | `4.50 KiB` | `36 B × maxChildrenPerNode` |
| `primitives_` (CPU staging vector) | `min(N*8, 8192) × 128 B` | `512 KiB` (4096 cap) – `1.00 MiB` (8192 cap) | `128 B × maxPrimitives` |
| `LocalizationTable` (256 entries) | `FlatHashMap` + flat `Entry` vec | `~24 KiB` | `~96 B × entryCount` |
| `UiMetalRenderer::primBuf_` (GPU Shared) | Initial `1024 × 128 B` (grows up to `8192`) | **`128 KiB`** (initial) – **`1.00 MiB`** (max 8192) | `128 B × primBufCapacity_` |
| `UiMetalRenderer::msdfAtlasTex_` (GPU) | `512 × 256 × 4 B` (`RGBA8Unorm`) | **`512 KiB`** GPU (`0 B` CPU after upload!) | `W × H × 4 B` |
| **Total Steady-State (526 Widgets)** | **CPU + GPU** | **~0.75 MiB CPU + ~0.64 MiB GPU (`~1.39 MiB` total)** | **vs. UE 5.9 `24 MiB` CPU + `16 MiB` GPU (`40 MiB` total = ~28.8× smaller!)** |

### 11.2 Memory Footprint Comparison Chart vs. Unreal Engine 5.9 (`xychart-beta`)

```mermaid
xychart-beta
    title "526-Widget 4K UI Memory Footprint (MiB, Lower Is Better)"
    x-axis ["Orra CPU", "UE5.9 Slate CPU", "Orra GPU", "UE5.9 Slate GPU"]
    y-axis "Memory (MiB)" 0 --> 26
    bar [0.75, 24.0, 0.64, 16.0]
```

### 11.3 Execution Performance Targets on Apple M5 Max

| Operation | Workload | Target / Verified Gate | Memory Traffic / Hot Allocs |
|---|---|---|---|
| `UiLayoutEngine::solveLayout()` | 526 nested Flexbox widgets (25 rows × 20 cells, 3840×2160) | **`< 50 us`** (hard gate in `RenderTier2Test.mm:1230`; typical **`< 20 us`**) | Fits completely inside M5 Max 128 KiB L1D / 16 MiB L2; **0 heap allocs** |
| `UiLayoutEngine::buildPrimitives()` | 526 boxes + glyphs | `< 15 us` | Linear `topoOrder_` scan; **0 heap allocs** |
| `LocalizationTable::resolve()` | 100% key hits | `< 10 ns` per lookup | 1 `FlatHashMap` probe; **0 heap allocs** |
| `UiMetalRenderer::encodeRenderPass()` | Entire 4K HUD + menus | **1 Metal draw call** (`< 0.15 ms` GPU at 4K) | Single `128 B` coalesced read per quad instance |

### 11.4 Verification Gate Matrix & Writing a Zero-Alloc HUD Regression Test

Both automated verification suites in `OrraMetal/tests/` validate `Engine/UI/` directly on Apple Silicon hardware:

| Test Suite | Entrypoint | Verified Invariants |
|---|---|---|
| `tests/RenderTier2Test.mm` | `testUiEngine()` (lines 1151–1328) | 526-node nested 25×20 Flexbox grid (`FixedPx` + `Percent` + `flexGrow` + `clipChildren`), zero row/sibling overlap, zero parent-bounds escape, median 100-iter layout `< 50 us`, 4-way gamepad `moveFocus()`, `LocalizationTable` key resolution, `accessibilityScale = 1.25`, single-draw `UiMetalRenderer` Metal readback verifying interior box pixels (`> 10,000`), crisp MSDF glyph pixels (`> 800`), and zero bleed on exterior pixels (`< 1e-3`). |
| `tests/EngineMemoryAuditTest.mm` | `auditUiEngine()` (lines 1224–1291) | Measures live C++ heap + Metal `currentAllocatedSize` delta for 526-widget `UiLayoutEngine` + `UiMetalRenderer` + 512×256 MSDF atlas against UE 5.9 Slate/UMG baseline (`24.0 MiB` CPU, `16.0 MiB` GPU), asserting strict `< 1/10th` CPU, GPU, and combined memory ratios. |

**Zero-Allocation Regression Guard Pattern for Custom Game HUDs:**
Wrap steady-state per-frame HUD updates (`setText`, style mutation, `solveLayout`, `buildPrimitives`) inside a global `operator new` counter guard (the exact `ZeroAllocScope` pattern in `tests/ToolingGameplayTier3Test.cpp:25-113`) after initial `applyConfig()` / `createNode()` setup. Any unexpected `std::string` allocation, `nodes_` reallocation, or `primitives_` growth past `reserve()` will immediately trip `allocations() == 0` in CI before hitting a 120 Hz gameplay frame.

---

## 12. Concurrency Contract, Verified Code Nuances & Troubleshooting Playbook

### 12.1 Threading & Concurrency Contract

- **`UiLayoutEngine` is Single-Threaded (Main/UI Thread Owned):** Neither `nodes_`, `topoOrder_`, `primitives_`, nor `LocalizationTable` uses mutexes or atomics. Mutate tree state, call `solveLayout()`, and call `buildPrimitives()` sequentially on the UI/render-prep thread.
- **`UiMetalRenderer` Single-Buffer Hazard:** `primBuf_` is a single `MTLResourceStorageModeShared` buffer (`UiEngine.hpp:1138,1198`). Do **not** call `encodeRenderPass()` on Frame `N+1` while Frame `N`'s `MTLCommandBuffer` is still executing on the GPU unless you use per-frame-in-flight `UiMetalRenderer` instances or wait on GPU completion.
- **Immutable Atlas Post-Init:** `msdfAtlasTex_` and `atlasCpu_` dimensions are read-only after `initialize()` and safe to read concurrently from any render encoder.

### 12.2 Verified Code Nuances & Implementation Discrepancies

Inspecting the live files on disk reveals six important behaviors that UI engineers must account for:

1. **`UiEngineConfig::defaultAppearance` Is Not Auto-Copied into `UiLayoutEngine`:** `UiEngineConfig::fromConfig()` parses `default_appearance` from `ui_engine_config.json`, but `UiLayoutEngine::applyConfig()` (`UiEngine.hpp:561-570`) does **not** store `cfg.defaultAppearance` as a member. `createNode()` defaults to the C++ `UiAppearance{}` struct defaults. **Workaround:** Always pass `cfg.defaultAppearance` explicitly to `createNode(style, cfg.defaultAppearance)`.
2. **`maxWidth` & `maxHeight` Are NOT Scaled by `accessibilityScale_`:** In `solveLayout()` (`UiEngine.hpp:744-749, 809-812`), `minWidth`, `minHeight`, `width`/`height` (`FixedPx`), `flexBasis`, `padding`, `margin`, `gap`, and all `UiAppearance` pixel fields multiply by `s`, whereas `maxWidth` and `maxHeight` remain in raw display pixels! If you author `maxWidth = 400.f` at `1.0x`, raising accessibility to `2.0x` will still clamp the widget at `400 px` unless you scale `maxWidth` explicitly or leave it at `1e6f`.
3. **Fixed 63-Byte Inline Text Buffer (`textBuf`):** `UiNode::textBuf` is `std::array<char, 64>` (`UiEngine.hpp:551`). Strings or localization keys longer than 63 bytes are silently truncated in `setText()`. Note that a short localization key (e.g., `"dlg.intro.line01"`) CAN resolve to a longer localized `std::string` inside `LocalizationTable` because `resolvedText()` returns a `std::string_view` straight into `LocalizationTable::entries_`!
4. **Procedural MSDF Glyph Coverage:** `generateProceduralMsdfAtlas()` uppercases `a-z` to `A-Z` and has explicit strokes for 28 distinct glyphs (`A..I, L..P, R..V, 0..9, -, :, .`), rendering a rectangular fallback box for remaining characters (`J, K, Q, W, X, Y, Z`, etc.). Load a baked `msdfgen` font atlas for production prose.
5. **`kUiPrimTexturedQuad` Samples Texture Slot 0 (`msdfAtlas`):** `UiEngine.metal:166` samples `msdfAtlas` for `kUiPrimTexturedQuad`, and `UiLayoutEngine::buildPrimitives()` only emits `kUiPrimRoundedBox` and `kUiPrimMsdfGlyph`. To render custom icons in the same single draw call, pack icons into unused regions of the atlas texture or dispatch a second `UiMetalRenderer` bound to an icon atlas.
6. **Zero-Size Node Culling Threshold:** `buildPrimitives()` skips any node whose resolved `rect.w <= 0.5f || rect.h <= 0.5f` (`UiEngine.hpp:1009`), and skips emitting a box primitive if `fillColor.w <= 1e-4f && borderColor.w <= 1e-4f && !isFocused`.

### 12.3 Troubleshooting Playbook

| Symptom | Root Cause | Diagnostic & Verified Fix |
|---|---|---|
| **Widgets overlap or collapse to 0 px** | Missing `SizeMode::FixedPx` on root or `flexGrow = 0` inside a `Percent`/`Auto` parent with no intrinsic text/children | Inspect `layout.rect(id)` after `solveLayout()`. Ensure root uses viewport size (`SizeMode::Auto` fills `viewportW × viewportH`) or explicit `FixedPx`, and leaf containers without text set `FixedPx` or `flexGrow > 0`. |
| **Text displays hollow rectangular boxes for `W`, `K`, `X`, `Y`, `Z`, or `%`** | Built-in `generateProceduralMsdfAtlas()` only defines explicit strokes for a subset of uppercase ASCII and digits | Replace `msdfAtlasTex_` with an offline `msdfgen` RGBA8 atlas (keep `msdfPxRange` matched to `cfg.msdfPxRange`) or restrict debug HUD labels to the supported glyph set. |
| **Long dialogue string truncated mid-sentence** | Raw text passed directly to `setText(id, text, false)` exceeded `UiNode::textBuf` 63-byte cap | Store the full string in `LocalizationTable` under a short key (`<= 63 B`) and call `setText(id, key, true)` — `resolvedText()` reads directly from `LocalizationTable` with no 63-byte limit. |
| **Drop shadow clipped tightly at widget border** | `shadowColor.a <= 1e-4f` or `shadowBlurPx <= 0`, OR parent has `clipChildren = true` tightly hugging child | Verify `shadowBlurPx > 0` (triggers `pad = shadowBlur + abs(shadowOffY) + 2` in `uiQuadVertex`) and add sufficient `padding` on clipping parents to accommodate child shadows. |
| **UI flickers or shows half-updated bars at 120 Hz** | Single `UiMetalRenderer::primBuf_` overwritten by CPU while prior frame's GPU pass still reads it | Use 1 `UiMetalRenderer` per in-flight swapchain frame (triple-buffered) or synchronize `encodeRenderPass()` with the frame-in-flight semaphore. |
| **UI colors look washed out or overly bright on HDR target** | `UiMetalRenderer` initialized with wrong `targetFormat` or executed *before* `PostProcessPipeline` AgX tonemapping | Match `targetFormat` to `targetTex.pixelFormat` (e.g., `MTLPixelFormatRGBA16Float` / `BGRA8Unorm`) and always encode UI **strictly after** `PostProcessPipeline::encodeComposite()`. |
| **Primitives silently disappear past widget #800** | Total emitted boxes + non-space glyphs hit `maxPrimitives_` (`8192` default) | Raise `max_primitives` in `ui_engine_config.json` (or `layout.setMaxPrimitives()` + `UiMetalRenderer::initialize(..., cfg)`). Remember each non-space character consumes 1 primitive! |
| **Gamepad `moveFocus()` skips an adjacent button** | Target button has `focusable == false`, `visible == false`, or its center is within `<= 1.0 px` along the travel axis | Confirm `style.focusable = true && style.visible = true` and call `solveLayout()` *before* `moveFocus()` so `UiNode::rect` centers are up to date; use `setFocusOverride()` for irregular layouts. |
