# Separating visibility, rays and display response

## Status

The original art target and the native 3840 × 2160 minimum of 30 presented frames per second are both unmet. These are original playable scenes. [The reference study](Review.md) documents the unavailable evidence as well as the images examined. [BellStorm06](../../../Previews/Reviews/Environment/BellStorm06.mp4) records the shutter at 60 Hz. The [live test](../../../Saved/OrraMetal/Environment/Live-BellStorm06.log) on f615293a presented just 54 pictures over 6.247 seconds with three dropped submissions. Presented interval median, p95 and maximum were 108.333, 141.666 and 174.999 ms. GPU duration was 170.016, 230.488 and 241.649 ms. These are independent measurements.

## First establish whether visibility drops real pixels

At 3f6e1a27 each route uses `--traverse --width 3840 --frames 9 --capture-from 8` and its identical `--unculled` control. "Camera triangles" is the mean over the nine pictures. Each pair of final PNGs was byte-identical. This exercises the observed views, including the shadow paths. It does not prove general conservative occlusion.

| Configuration and frame | Camera triangles, culled / full | GPU median ms, culled / full |
| --- | --- | --- |
| [Bell Street](../../../Saved/OrraMetal/Lighting/L11c-Street/0008.png) | 114,288 / 434,194 | 35.584 / 36.606 |
| [Churchyard](../../../Saved/OrraMetal/Lighting/L11c-Stone/0008.png), site 100 climate 2180 | 55,316 / 210,042 | 14.007 / 14.961 |
| [Conduit](../../../Saved/OrraMetal/Lighting/L11c-Sewer/0008.png), site 3 climate 100 | 30,110 / 357,442 | 21.683 / 21.844 |
| [Quay](../../../Saved/OrraMetal/Lighting/L11c-Quay/0008.png), site 9 climate 79 | 48,566 / 385,068 | 18.608 / 19.518 |

The [page checks](../../../Saved/OrraMetal/Lighting/L11c-PageSourceTest.log), [replacement tests](../../../Saved/OrraMetal/Lighting/L11c-VisibilityOcclusion.log) and [job receipt](../../../Saved/OrraMetal/Lighting/L11c-LightingUpdates.log) exercise signed grid origins, unsupported faces, independent views, change order, cancellation and stale results. The reduction in submitted triangles brings little time back. This is reason to investigate fragment work before further restricting the view.

## A common moving camera

Use `--walk --width 3840 --profile --frames 70 --capture-from 69` with climate 104 for storm. The table gives offline medians and p95 in ms for separately submitted stages. "Miss" counts every complete GPU frame above 1/30 s, including initial and discharge frames.

| Shared build and path | Total | Opaque | Miss |
| --- | --- | --- | --- |
| aac3fbc5 [wet software](../../../Saved/OrraMetal/Lighting/L10b-Storm-software.log) | 92.874 / 138.626 | 77.798 / 120.658 | 70 |
| aac3fbc5 [wet hardware](../../../Saved/OrraMetal/Lighting/L10b-Storm-hardware.log) | 139.021 / 213.544 | 125.347 / 198.836 | 70 |
| aac3fbc5 [wet queries off](../../../Saved/OrraMetal/Lighting/L10b-Storm-off.log) | 24.072 / 43.572 | 12.581 / 29.834 | 11 |
| aac3fbc5 [dry software](../../../Saved/OrraMetal/Lighting/L10b-Dry.log) | 39.925 / 49.065 | 25.871 / 31.702 | 68 |
| 9dfa4e5e [wet software](../../../Saved/OrraMetal/Lighting/L13-Storm-software.log) | 79.522 / 103.041 | 66.303 / 87.938 | 70 |
| 9dfa4e5e [wet hardware](../../../Saved/OrraMetal/Lighting/L13-Storm-hardware.log) | 133.837 / 217.521 | 120.522 / 204.349 | 70 |
| 9dfa4e5e [wet queries off](../../../Saved/OrraMetal/Lighting/L13-Storm-off.log) | 26.888 / 46.341 | 13.633 / 31.281 | 11 |
| 9dfa4e5e [dry software](../../../Saved/OrraMetal/Lighting/L13-Dry.log) | 36.299 / 39.331 | 23.647 / 25.787 | 65 |

[Ray agreement](../../../Saved/OrraMetal/Lighting/L13-RayDelta.log) at 9dfa4e5e f69 gives 2,644 different pixels, mean RGB absolute error 0.000186 codes, 30 pixels above four and a worst of nine. Both miss the frame budget. [Active discharge](../../../Saved/OrraMetal/Lighting/L13-Discharge/0032.png) passed Metal validation in the separate traverse. This build includes the new drop optics but predates the shutter sweep. Other systems changed between builds. Do not attribute the whole difference to the inactive-stroke program.

### Single-branch controls kept out of the shipped game

A frozen private copy of aac3fbc5 ran the same wet software walk over 90 frames. No capture from a reduced diagnostic substitutes for playable footage.

| Changed code | GPU median / p95 ms | Opaque median / p95 ms |
| --- | --- | --- |
| Reference | 90.350 / 124.966 | 75.828 / 107.664 |
| c7f3d95b, omit only reflected and transmitted lightning channel | 80.427 / 88.387 | 67.183 / 74.203 |
| 662c84a6, omit all surface strike lighting | 81.863 / 90.307 | 68.436 / 75.670 |
| 29469ee6, bypass coating and fluid finish on town geometry | 81.437 / 98.496 | 68.713 / 86.661 |
| bef3631e, keep closest hit, replace its lighting by constant diffuse times base plus emission | 56.113 / 72.192 | 45.282 / 60.911 |
| ac16e49a, only glass and water execute secondary queries | 23.033 / 37.938 | 12.584 / 25.860 |

The last control excludes wet solids and conductors together. It localizes the dominant incremental work. It does not measure ground alone. There is significant clock or scheduling variation between these runs. Investigate both traversal and shading at the hit. At climate 104 the wetness term exceeds .87. For a horizontal .64-rough surface the material path can launch a full ray at very low effective strength. [GroundFilm](../../Graph/GroundFilm.json) and [Deposit](../Weather/Deposit.metal) are the paths to inspect.

The dry `--creature 21 --yaw 1.28 --zoom 1.12 --ev .41 --profile --frames 54 --capture-from 53` comparison gives 25.768 / 29.221 ms opaque with all features. Omitting the complete strike path gives 25.304 / 29.937. Removing coatings and substituting point lights as well gives 24.230 / 29.281. The same build with rays off gives 20.267 / 25.630. The dry comparison does not justify duplicating every character program for a lightning specialization. A different camera and character population in [the longer player sequence](../../../Saved/OrraMetal/Nell-Framing-AC95a.log) need separate controls.

## Traversal candidates

[Wald 2007](https://publications.sci.utah.edu/publications/wald07/fastbuild.pdf#page=2) describes selecting partitions with binned surface-area costs. [Vinkler et al.](https://diglib.eg.org/bitstream/handle/10.1145/3105762-3105782/09-1035-vinkler.pdf) consider additional key bits for size and extent. [Ylitie, Karras and Laine](https://research.nvidia.com/sites/default/files/publications/ylitie2017hpg-paper.pdf) study traversal, memory traffic and coherence in wider trees. Test the estimated work separately from actual timings. [Apple's GPU guidance](https://developer.apple.com/videos/play/tech-talks/111431/) also motivates checking occupancy and memory pressure. Stage duration alone cannot establish register spilling.

The [key experiment](../../../Saved/OrraMetal/Lighting/L11c-RayProbe.log) uses 32,768 rays per position in groups of 32 over plane patches, with perturbed directions on the last quarter. Positions in cm are (0,0), (2500,2500) and (12500,2500). The original six-triangle Morton leaves averaged 188.82 nodes and 27.32 triangle tests at Bell. Sorting the longest extent ahead of spatial keys raised that to 257.74 and 34.20. Moving the two bits after fourteen spatial bits produced 183.99 and 27.05. These schedules are rejected.

The follow-up private experiment with 12 bins, all three axes, box midpoints and four-triangle leaves measured 87.87 nodes / 6.28 triangle tests, 80.13 / 7.75 and 59.47 / 5.10 respectively. All 98,304 distances agreed with the earlier tree to 0.0001 cm. This is a cross-tree comparison using one triangle routine. It needs an independent GPU and material test. The first serial construction cost grew from 5.432 to 58.856 ms with 7.119 MiB of permanent data versus 5.559 MiB. Six-triangle leaves with 16 bins gave 81.86 / 8.78 at Bell and 5.406 MiB. Test parallel page preparation and pair only identical boxes. Preserve primitive IDs, nearest-hit interval and deterministic publication across the shift.

[AMD's reflection classification](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/stochastic-screen-space-reflections/) is useful for deciding where a filtered return can be reused. Its screen-space constraints differ from our off-screen geometry. A subsampled glossy path must check footprint, mixed MSAA ownership, depth and a motion-valid correspondence before sharing work. Never drop candidates on queue overflow. A lower render count or an isolated fast tile result with incorrect output cannot qualify a change.
