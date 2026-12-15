# Broken Pillar source and attachment chart

[The sculpt](../../orra_pillar.py) generates an original haunted suit from hollow sheet sections, rolled returns, separate trim, broken edges, a lined web and its saddle stitches. The geometry is defined in centimetres in casting coordinates. It takes no motion samples or game art as input. The assembly shown by Blender is an upright reference for individual parts. The kneel, lift, stance, contact, shoulder load, sewn strip and return belong to [the street performance](../../../OrraMetal/Atelier/BrokenPillar.md).

From the repository root, regenerate the exact surface with Python’s standard library.

```sh
python3 -B Art/orra_pillar.py --surface Art/Anatomy/Pillar/Effigy.orra
```

A native Blender inspection scene is optional. In a serial Blender slot, point both outputs at the working area. This creates a neutral assembly for inspecting the indexed normals, pigment, shell thickness and hardware. Blender uses native attribute and Principled nodes. The game adds its own live material response in [PillarFinish](../../../OrraMetal/PillarFinish.metal).

```sh
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-exit-code 1 --python Art/orra_pillar.py -- --surface Saved/OrraMetal/Effigy-inspection.orra --blend Saved/OrraMetal/Effigy-inspection.blend
cmp Art/Anatomy/Pillar/Effigy.orra Saved/OrraMetal/Effigy-inspection.orra
```

The little-endian EFF1 payload contains 117,836 vertices and 188,442 triangles. Its size is 9,802,824 bytes. The 16-byte header contains the magic, vertex count, index count and CRC32 of the concatenated payload. Each row holds four 32-bit float vectors of length four. A contiguous array of 32-bit indices follows. [PillarSurface](../../../OrraMetal/PillarSurface.hpp) checks lengths, CRC, attachment tags and the complete indexed graph before rebasing the indices. Missing data fails loading.

* CRC32 `97b6f7d7`
* SHA-256 `9ce32ddf25796f2e07c42a881b41f49a272b543c73339111888d699654e02c40`

| Vertex field | Meaning |
|---|---|
| `p.xyz, p.w` | Local position and material. 63 is iron, 64 brass, 65 vitreous inlay, 66 the stitched web. |
| `n.xyz, n.w` | Unit normal and dry roughness. |
| `c.rgb, c.w` | Linear pigment with local wear. Emission starts at zero. The enamel alone answers the game cue. |
| `uv.x` | 1 exterior, 2 inner wall, 3 return, 4 trim, 5 tread, 6 backing, 7 silk, 8 thread, 9 fingers, 10 contact surface, 11 sliding knee. |
| `uv.yz` | Web coordinate and blend toward the silk edge. Zero on rigid parts. |
| `uv.w` | 0 belt, 1–2 chest, 3 helmet, 4 collar, 5–6 shoulders, 7–12 and 13–18 arm and finger assemblies, 19–21 and 22–24 leg and shoe assemblies, 25–26 knee cups, 27–28 toes, 29 broken arch and 30 suspended web. |

An independent read of the generated float payload found a smallest triangle area of approximately 0.00158 cm² and a maximum unit normal error of 5.97 × 10⁻⁸. All vertices are indexed. Geometry and a neutral material preview do not establish the final lighting or motion quality. See the separate performance record for evidence and limitations.

