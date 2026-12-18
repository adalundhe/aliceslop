# Street ray verification

[StreetRays](StreetRays.hpp) uses the renderer's original indexed vertex buffers for loaded static parcels at LOD 0 and 1, including off-camera geometry. Each district holds at most 16 parcels and 1,048,576 triangles. The current and previous district share unchanged parcel structures. Returning across a boundary can reuse both the geometry and the transforms. Off allocates no ray data.

The [shader](StreetRays.metal) accepts render-local centimetres and a nonzero direction. It normalizes the direction and returns the closest hit strictly between the two distances. Both sides are visible. The geometric normal follows the authored normal, and `front` records the incident side. Base colour, emission, roughness and UV come from the source vertices. The caller supplies material textures and shading. Glass is an interface at the first hit. Further transmission needs another query.

Software traverses a [stackless BVH](StreetTree.hpp). Hardware requires [Apple GPU family 9 support](https://developer.apple.com/documentation/metal/improving-your-games-graphics-performance-and-settings) and Metal ray tracing. Fragment queries additionally require [render-stage support](https://developer.apple.com/documentation/metal/mtldevice/supportsraytracingfromrender). Both use tier 2 argument buffers. Build and trace on the same Metal queue.

## Reproduce from the project root

```sh
python3 Tools/serial-unreal.py /bin/bash -ec '
  /bin/bash OrraMetal/build.sh Saved/OrraMetal/RayTreeTest Saved/OrraMetal/RayTraceTest
  Saved/OrraMetal/RayTreeTest
  MTL_DEBUG_LAYER=1 Saved/OrraMetal/RayTraceTest
'
```

[RayTreeTest](../../tests/RayTreeTest.cpp) checks bounds, permutation, coincident triangles and invalid input. [RayTraceTest](../../tests/RayTraceTest.mm) compiles the production traversal with small compute and fragment consumers. It checks attributes, reversed faces, shared edges, exact cutoffs, missing data, replay copies, rebasing and backtracking at 1,249 and 1,251 cm. An unavailable hardware stage is reported separately.

On 14 December 2026 the headless tests passed on Apple M5 Max with Metal API validation. Bell Street supplied 266,046 triangles in 16 parcels. Software and hardware agreed across 50 probes within 0.01 cm for position and range. The first loaded district used 5,588,240 auxiliary bytes in software and 29,152,208 in hardware. Those counts exclude shared meshes, build scratch and in-flight work.

The checks exclude distant LODs, moving actors, hair and particles. They establish neither final material appearance nor a frame-time budget.
