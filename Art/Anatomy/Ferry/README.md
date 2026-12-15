# The Lost Ferry · Crossing

The [movement and design study](../../../OrraMetal/Atelier/LostFerry.md) records the sources, observations, prior failures and limits of the Lily Quay encounter. The playable asset is `Crossing.orra`. The pole, skiff, upholstery, figure, fare, breaker and waterline wake travel in the same indexed stream.

## Source geometry

[Blender Studio and community contributors](https://www.blender.org/download/demo-files/#assets) publish the unrigged Human Base Meshes v1.4.1 as CC0. The [project source record](../Applause/README.md) gives SHA-256 `811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515` for the [official archive](https://mirror.blender.org/demo/asset-bundles/human-base-meshes/human-base-meshes-bundle-v1.4.1.zip). The archive contains a separate CC BY 4.0 notice for Rain Rig, © Blender Foundation. This pass used the three previously extracted static meshes below. The archive hash comes from the project record. The generator checks each extracted file against its own SHA-256.

| Source object | Static cage | Use |
| --- | --- | --- |
| `GEO-body_male_realistic` | [body.json](body.json) | Head and neck region only |
| `GEO-body_male_realistic.eye.L` | [body.eye.L.json](body.eye.L.json) | Left eye |
| `GEO-body_male_realistic.eye.R` | [body.eye.R.json](body.eye.R.json) | Right eye |

The cages retain their source vertex and face order in local centimetres, +X forward, +Y anatomical left, +Z up. The [generator](../../orra_ferry.py) fits and sculpts the face, adds individual surface colours and builds the remainder of the boatman and all equipment. It reads no rig, animation, shader, texture or performance from the bundle.

## Regeneration

From the project root with Python 3 and its standard library, run

```sh
python3 -B Art/orra_ferry.py Art/Anatomy/Ferry Art/Anatomy/Ferry/Crossing.orra
```

R5 contains 193,288 vertices and 381,236 triangles. Two independent invocations with Python 3.9.6 produced byte-identical 16,945,276 byte streams. The OSS1 header gives little-endian vertex and index counts followed by 64-byte scene vertices and 32-bit indices.

| File | SHA-256 |
| --- | --- |
| `body.json` | `12720298eeb03f79963c896ee3c199e28a4bdf54b30d670c72b6feb6a33b3928` |
| `body.eye.L.json` | `bb26110c31236b99d91d9447108a7e6795cf3b652915571d4b58322f89b0eed6` |
| `body.eye.R.json` | `aab475ecf31e27be519b8719947e41ad371d4cffdd5076358ef24299ae232ac0` |
| `Art/orra_ferry.py` | `5dd17ba6a9d67390281cea007d72649eabe72ba441ffccc261233b5bb5f50d0c` |
| `Crossing.orra` | `0a0f31a956cd9e30cdc7b760b6d2199ce5fb4c11efb657ed6fe62844df96c177` |

The [loader](../../../OrraMetal/FerrySurface.hpp) checks binding across all 30 links, all six workpieces, a token and every centre station on the indexed wave face. R4 wound the front inward. R5 reverses the angular traversal of the dense sheet, retaining the crest at zero. The [contact binder](../../../OrraMetal/FerryContact.hpp) checks 81 columns of 19 stations apiece, including each edge in the front from row −9 through +9. Loose foam and flying droplets have no striking mass. Run [FerryTest](../../../OrraMetal/tests/FerryTest.cpp) after changing any asset or station chart.

## Shared deformation

[The drive](../../../OrraMetal/FerryDrive.hpp) stores the crossing state. [The pose](../../../OrraMetal/FerryRig.hpp) writes the 30 links and water fields into the existing palette. [The skin](../../../OrraMetal/FerrySkin.h) transports points and normals in C++ and Metal. Local +X on the skiff follows the keel. The boat frame rotates it into the basin. The breaker travels along actor +X. A yaw of π makes that world −X, from the east berth toward the iron footbridge. The skiff’s oblique keel has a different heading.

| Vertex uv.w | Workpiece | Channels |
| --- | --- | --- |
| 0 | Boatman, hull and equipment | x and y are link numbers. z blends toward the second link. |
| 1, 2 | Main breaker, lifted spray | x and y store resting lateral position and height. Material 42 on piece 1 stores the signed angular row in z, with 99 reserved for the two end caps. |
| 3 | Hull wash | Surface scale follows the water plane independently of heel and trim. |
| 4 | Ferrule rings | The pole shoe sets their centre and immersion. |
| 5 | Receiving fingers | x selects a digit. y stores the signed offset from its centreline. z stores arclength from the knuckle. |

Links 0–5 drive the hull, pelvis, abdomen, chest, throat and head. Links 6–11 drive the two legs and 12–17 drive the arms. Link 18 drives the pole. Links 19–23 control the receiving fingers and thumb. Links 24–29 move the two coat sides, beard, token, lantern and rear vent.

Materials 33 and 35 distinguish metal and leather. The wool and seams use 36–37, hair 38, skin 39 and eyes 40. Timber and the pole use 41. The crest and foam use 42–43, the chair 44, the silver fare 45 and the lamp 46.
