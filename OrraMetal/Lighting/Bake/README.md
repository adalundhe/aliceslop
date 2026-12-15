# Static lighting in Saint Orra

The renderer reuses the fixed sky visibility and any lamp field for the lifetime of a streamed half-block. The same fields drive playing and recording. Dynamic gas and clerestory lighting keep their own visibility and direct shading. The field supplies one diffuse reflection of the registered steady lamps, plus direct and once-reflected light from broad luminous panes that have no other direct source. A lamp that can change power at runtime and its linked panes leave no stored glow.

## Reproduce the CPU checks and publish a field

From the project root, check memory pressure, swap and running processes. Use the project lock for each job. Build the tools and run both numerical checks before creating the two-district example. Choose an unused output name for each publication.

**Regenerate ORB2, ORB3 and earlier ORB4 files.** ORB4 changes how subcell barriers, accessible volume and source placement enter the solve. The optical revision keeps the ORB4 file layout and includes source and beam resources in the district digest. An earlier ORB4 may pass initial file validation and then fail at its first covered district. The reader still checks the world identifier and stores district anchors in signed metres. Rebuild the writer and run it against the intended [city resource](../../Resources/Atlas.json) and current meshes. Keep the old file until the new atlas has passed a launch check. Renaming or relabelling an old file cannot establish its source.

```sh
python3 Tools/serial-unreal.py bash OrraMetal/build.sh Saved/OrraMetal/BakeTest Saved/OrraMetal/BakeVisibility Saved/OrraMetal/BakeDistricts
python3 Tools/serial-unreal.py Saved/OrraMetal/BakeTest
python3 Tools/serial-unreal.py Saved/OrraMetal/BakeVisibility
python3 Tools/serial-unreal.py Saved/OrraMetal/BakeDistricts Saved/OrraMetal/example-orb4.orb 0 0 2500 0
bash "Play Saint Orra Metal.command" --lighting hybrid --bake Saved/OrraMetal/example-orb4.orb
```

`BakeDistricts` accepts 1–32 pairs of integer world coordinates in centimetres. Coordinates snap to the nearest 2,500 cm district origin using the same rounding as `City::stream`. Repeated origins, coordinates outside the city, existing files and incomplete pairs fail. The tool reads the same district assets as the game. It requires no Metal device.

| Launch | What the renderer uses |
| --- | --- |
| `--lighting dynamic` | Build structural visibility for sky shading. Skip lamp and pane transport and bind a zero gas texture. A named atlas is incompatible. |
| `--lighting hybrid` | Solve sky visibility and gas transfer at stream time. The current and previous districts keep immutable GPU fields. |
| `--lighting hybrid --bake FILE` | Validate and load the gas atlas at startup. Check each district's inputs before reuse. Unlisted gas fields and all sky visibility use the stream path. |

## What is integrated

`Cache::capture` retains structural geometry at LOD 0 and 1 as immutable parcel packets. [Geometry.hpp](Geometry.hpp) recognizes flat pairs of triangles with a shared diagonal, consistent material and verified rectangular projection. These carry finite bounds, elevation and gradients in units of 1/4,096 of a cell per stored coordinate. Other accepted triangles retain the coarser face projection. The geometry and reconstruction share the same visibility decisions at probe links. Black absorbs. A panel’s tint and the metal diffuse fraction affect the reflected path.

- Aligned, fully covered grid faces use their exact crossing distance. Other panels enter bounded spatial bins for the two ray legs. An emitter keeps its previous launch unless that displacement would cross a separator. In a cut cell a path segment contributes on its accessible side. A blocked donor can redirect to an adjacent donor only if no other face would obstruct it.
- Source ranges can run independently. Workers store bounded path records. The owner adds the contributions in the original order after joining. A saturated range is retraced directly. A single allocation does not need a complete field per worker.
- The CPU and the material shader use [the same gas profile](Bounce.h). A steady point lamp emits paths uniform in solid angle weighted by the [authored beam](../LightRoles.hpp). The [CPU angular integral](Angular.hpp) accounts for the narrower distribution of a pane. Only paths that hit a diffuse reflector contribute energy. Their outgoing segments follow a cosine distribution and terminate on the next face, the field boundary or 1,000 cm.
- [Broad glass](Panes.hpp) uses the mesh's emission, tint, area and orientation. Its average lead, convection and grit factors come from the material parameters. An explicit negative `uv.w` on this material identifies a one-based lamp ordinal within the parcel. Several openings can share a lamp's existing indirect budget according to their flux and orientation. Independent panes keep their own emission even near a registered source. The renderer still draws the lamp's direct light once. The projector already lights the active clerestory. Bulb glass at or above the material threshold adds no independent source.
- For a one-sided [diffuse area light](https://www.pbr-book.org/4ed/Light_Sources/Area_Lights) of area `A` and radiance `L`, emitted power is `π A L`. A packet of power `P` travelling distance `d` within cell volume `V` contributes `P d / (4 π V)` to mean radiance. This [track-length estimator](https://la.disneyresearch.com/wp-content/uploads/Monte-Carlo-Methods-for-Volumetric-Light-Transport-Simulation-Paper.pdf#page=11) distributes the packet over the traversed cells. The local density divides this tally by the estimated accessible volume. A symmetric exchange with the six neighbours reduces gaps while preserving constant density and total mass in a closed field.
- Each [volume texel](Bounce.h) stores mean linear RGB and one signed vertical luminance moment. [Visibility.hpp](Visibility.hpp) records occupied interpolation cubes. A clear cube or a fully separable partition uses one trilinear sample. Other supported cases use at most four positive linear combinations. A receiver with no accessible donor returns zero. A static surface uses its geometric normal for the sample offset and its shading normal for the vertical response. Actors and particles have no surface offset. This is a reduced [cosine convolution](https://graphics.stanford.edu/papers/envmap/) with no lateral moments. An upward-facing receiver is most responsive to light arriving from above. A fibre uses the mean.

The local grid spans 80 × 80 × 25 m at 125 cm spacing. A 64 × 64 × 20 RGBA16F texture holds 655,360 bytes. Two fields total 1.25 MiB of texel payload. Each reconstruction table adds at most 451,872 bytes including its 19,156-byte header and directory, 75,411 possible descriptors and 32,768 auxiliary words. An empty table uses four bytes. Temporary CPU storage includes 1,310,720 bytes for cell faces and bin heads, 1,310,720 bytes for full-precision accumulation, 327,680 bytes for volumes, the ray bins, the reconstruction scratch space and the path records. The [research record](../Research/IndirectAndCover.md) describes costs and limits. The CPU has no solve or atlas read on a stationary frame.

### Sky visibility in both modes

The [sky solver](../Sky/Visibility.hpp) uses the same static geometry, anchor, donor lattice and interpolation support as lamp bounce. In dynamic mode, `Cache::captureGeometry` ignores panes. Borrow the resulting geometry through `Cache::withGeometry(city, origin, visitor)` and call `orra::daylight::prepare(g)` to produce both sky and visibility. In hybrid mode, use `Cache::capture` and `Cache::prepareLight(city, origin, atlas, visitor, transfer::Coverage::All)`. The visitor calls `orra::daylight::solve(g)`. Both callbacks borrow the geometry only until return. Full coverage is required even when a cube contains no gas energy. Supplying a geometry-only cache to the gas solve is an error.

A 64 × 64 × 20 RGBA8Unorm texture adds 327,680 bytes per district. Use a linear sampler at level zero. The [shared decoder](../Sky/Access.h) accepts normalized channels and the unit shading normal. Pass zero for a spherical receiver. A static surface retains the separate geometric normal when selecting donors. The query gives a dimensionless fraction of unobstructed sky contribution. Apply the time-dependent sky colour downstream. A direct sun or lamp needs its own visibility. A weather, bulb-service or clock change can reuse a structural sky field. Changing an actual occluder or the district anchor requires matching visibility before publication.

The solve traces 96 fixed directions. A temporary 4 × 4 coverage mask on each clipped axial face keeps partial apertures. Perpendicular contacts are checked before extending a cut to close a corner. Each ray can reach the far face of twenty shared grid cells in x and y. This gives about 25.6 m along an axis and up to 36.2 m diagonally. Finite extent, depth quantization and the first angular moments still limit the result. A small elevated opening can give a larger error than an open street.

[SkyOracle.cpp](../../tests/SkyOracle.cpp) checks independent finite-plane intersections, translated sealed rooms, partial roof openings, narrow gaps, joints at a district edge, angle and elevation, clipped interpolation, multiple storeys and signed district shifts. [SkyCity.cpp](../../tests/SkyCity.cpp) compares current streamed meshes in both modes and checks illuminated gas receivers. [SkyAccess.mm](../../tests/SkyAccess.mm) samples a 3D texture through Metal and compares it with the CPU. See the [research record](../Research/IndirectAndCover.md#sky-visibility-that-survives-a-change-of-light) for the sky horizon, slope correction, cost and limitations.

## Source colour and service

A [fixture](../../Resources/Fixture.json) specifies the thermal reference, filter and aperture dimensions. The [optics helper](../Fixture.h) sets each filtered source to the reference linear luminance before half conversion. A fixture's gain describes the transmitted strength. Changing its colour leaves the intended brightness intact. Apply the tint once in the emitting mesh. A paired broad pane reuses that tint in the bake.

The beam [role](../../Resources/LightRole.json) specifies the fraction sent into a forward cosine lobe and its exponent. The rest of the light is isotropic. The [placement](../FixturePlacement.hpp) carries the unit direction and `Static` or `Dynamic` transfer. The static solver only accepts steady positive sources in range. Tagged panes owned by an off, dynamic or out-of-bounds source cannot become an independent emitter. A service event may alter the direct light without invalidating the stored field. A changing source loses indirect lighting from this solver while lit.

[The research record](../Research/IndirectAndCover.md#from-an-authored-fixture-to-a-coloured-reflection) gives the filter comparison, beam integrals, packing error, test cases and measured trade-offs.

## Integrity and transitions

The [writer](Publish.hpp) traces 3,072 paths per ordinary point fixture, 16 times the 192-path stream rate. Glass triangles use area-dependent sample counts, also multiplied by 16 for publication. The central 20 × 20 × 20 probes belong to their own district. The high-sample contribution fades over 500 cm, reaching zero 250 cm before the outside of a published area. Contiguous published districts share their full-quality boundary.

The eight surrounding districts each store an input signature when they are outside the published set. A guard district runs the normal solve, then copies any overlapping published cores. A move in either direction therefore preserves the same world-space core texels. The outer volume also fades to zero over 1,000 cm horizontally and 125 cm vertically.

[ORB4](Atlas.hpp) uses seven little-endian 32-bit words for the revision, width, height, pitch, nominal sample count, district count and guard count. The next 16 bytes contain the canonical [city UUID](../../Resources/Generated/Atlas.hpp). The loader checks this against [City::source](../../City.hpp) before allocating a field. [StaticTile::source](../../StaticTile.hpp) is the same immutable resource.

Named records precede guards. Each record stores two signed little-endian 32-bit world metre coordinates and a 32-byte SHA-256. Coordinates are multiples of 25 m. District anchors may reach ±10,000 m east and ±7,500 m north. The positive boundary can be an anchor even though the point grid ends immediately before it. Named records append texels in X, then Y, then Z order. A SHA-256 trailer covers every preceding byte. The runtime digest includes that trailer. The maximum file size is 20,983,116 bytes.

The per-record binding is SHA-256 of the 16 UUID octets, the eight metre-coordinate bytes and the 32-byte transfer digest, in order. The transfer digest retains the grid and light model, projected walls, finite structural panels, reflectance, accepted sources and luminous triangles. The optical binding includes the two resource schemas, fixture and role UUIDs for active steady sources, emitted RGB, axis and decoded beam parameters. It excludes pointers, cache slots and SIMD padding. Even a file relabelled with the correct UUID and a new trailer fails on a covered site when its stored input digest refers to another world. A checksum verifies consistency. It does not authenticate the publisher. Advance the file revision for a layout change. A compatible layout with different transport still needs a changed input digest or a new revision. The added optical schemas invalidate older ORB4 field digests. A later path or estimator change with identical inputs needs its own model identifier or a revision bump. Full-coverage reconstruction depends only on the validated geometry. The gas-only tool can omit records in cubes with no light after the neighbour copies. The sky data are separate from the ORB4 payload. Its GPU addresses are local to that publication.

## Checked behavior and remaining limits

The [ORB4 CPU verification](../Research/IndirectAndCover.md#verification-of-orb4-on-15-december-2026) on 15 December used both optimized and sanitized builds. The same adjacent origins produced 1,311,276 bytes and SHA-256 `1116d2154da0f1dbc247840f7657ec4e5e6d2c3f33a48ebc61e8c45192f12f4e` in both. Twelve half-block changes took 1.902 ms median and 2.349 ms maximum in the optimized build. The paired district test observed a maximum absolute red difference of 8.21 × 10⁻⁸ over 15,453 receiver positions. These are CPU fixture results. Runtime camera coverage, transient upload costs and the GPU frame budget require separate checks.

### Earlier baselines

The earlier ORB2 CPU fixture on 14 December 2026 used an M5 Max, Apple Clang C++20 `-O3 -Wall -Wextra -Werror`, and the working tree over `6c91a96`. The tested SHA-256 prefixes were `2486b7aa01ec` for Bounce.hpp, `6a5e70647229` for Bounce.h and `fa2d2e2390ec` for BakeTest.cpp. These are host measurements of a scripted CPU-only run. They exclude City mesh generation, GPU upload, rendering, presentation and recording.

| Fixture | Observed |
| --- | --- |
| Initial 267,434 triangles at the origin | 1.868 ms capture and 1.282 ms solve |
| 12 successive half-block changes east | Median 1.066 ms and maximum 1.521 ms for capture plus solve, 4,493,440 peak reserved face and pane bytes |
| Validate and return a listed field from memory | 0.385–0.427 ms, excluding parcel capture |
| Validate and solve the western guard | 1.126 ms, excluding parcel capture |
| Infinite-plane reference integral | Red sum 79.60313 measured and 79.60169 expected, mean outgoing cosine 0.67963 against 2/3 |
| First streamed boundary | Maximum difference 0.0000610 over 400 paired world-space probes, zero mesh callbacks in ten immediate round trips |
| Listed field transitions | All 8,000 shared core probes matched exactly on the next listed site and on its unlisted guard |
| Remove broad glass only | 316 of 576 near-ground probes changed by more than 0.0001 at the origin, 207 of 576 at (−750000, 550000) |

The earlier ORB2 two-site example produced 1,311,260 bytes and SHA-256 `3fc1192f91a22c9eec18c9563471ab4a7951863a1b5a785128010a1ccee39927`. Reversing the site order preserved the digest. A separate SHA-256 calculation matched the tool. The CLI rejected invalid coordinates, duplicate snapped sites and overwrites. The loader rejected incomplete files, modified checksums, duplicate addresses and nonfinite samples. The latter two checks used recomputed checksums. Removing the glowing panes from the same covered site invalidated its input signature.

The later ORB3 fixture used SHA-256 prefixes `985343f5027d`, `b9faec987cad`, `10ef61d18f15` and `2d331a43aaba` for Atlas.hpp, Publish.hpp, Bounce.hpp and BakeTest.cpp respectively. The same two coordinates produced 1,311,276 bytes and SHA-256 `2344790350fa9564ed2bd1b3ac825544e05fd67ade66048cb16ea281fd8395ac`. With the updated meshes, 283,710 initial triangles took 2.107 ms to capture plus 1.226 ms to solve. Twelve half-block changes took 1.302 ms median and 1.810 ms maximum for capture plus solve. A remote jump took 2.467 ms. Peak reserved face and pane storage was 2,829,088 bytes. Listed field validation took 0.382–0.385 ms and the western guard took 1.092 ms, excluding capture. The CPU tests passed at `-O3` and separately under AddressSanitizer and UndefinedBehaviorSanitizer. The [research record](../Research/IndirectAndCover.md) gives the paired comparisons, file checks and tested limits.

### Coverage and gaps

[BakeTest.cpp](../../tests/BakeTest.cpp) also isolates direct and reflected paths. It tests an empty scene, a lamp with no reflector, a missing light, doubled power, a black separator, reversed pane normals, a second blocker, hot bulb geometry, a projected window and a gas-backed pane with its own emission doubled. Further controls move a separator and a fixture at constant source counts, test all six field edges, change the world UUID, forge district coordinates, reject renamed legacy input and exercise positive and negative map-corner anchors.

The [reconstruction fixture](../../tests/BakeVisibility.cpp) independently intersects the original mesh triangles. It checks conservation, thin slabs, full and partial coverage, a moving receiver, tilted blockers, overlapping walls, apertures down to 2 cm, row indexing and uniform inputs. It recomputes the contribution of individual donors from the weighted sample coordinates.

The optical revision passed the same CPU route with the revised colour and direction records. [BakeVisibility.cpp](../../tests/BakeVisibility.cpp) checks the analytical beam integrals, packing error, orientation reversal, paired and independent apertures, and source colour through tilted reflectors. [BakeTest.cpp](../../tests/BakeTest.cpp) changes service classes, gains and fixture identities against a stored atlas. The twelve adjacent moves took 2.248 ms median and 2.765 ms maximum including capture. This exceeded the 2 ms CPU target. The [optical measurements](../Research/IndirectAndCover.md#optical-and-angular-controls-on-15-december-2026) give the tested inputs and limitations.

The grid cannot resolve all mullions, thin walls, sub-cell oblique geometry or small emitters. Material reflectance uses the mesh tint and a diffuse metal fraction. Texture detail, animated occluders, specular bounces and fog stay outside this solve. The projected square of a donor is a reconstruction kernel. It does not model an emitter's physical solid angle. At most four distinct rectangles can be represented directly in a cube. More complex geometry and unpaired triangles use a reduced face mask. Tilted edges, overlapping support, unavailable donors and the nearest grid boundary can still produce leaks or excessive darkening. The fixed support and directional compression can also change the light on distant objects at streaming transitions. Verify the final Metal image, silhouettes, shadows and timing independently.
