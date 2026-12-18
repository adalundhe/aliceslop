# Maya surface masters

Start at the repository root on Apple silicon with Maya 2027 and MtoA installed. The material cook uses the game project registry and the engine build graph.

```sh
Tools/orra lock --class exclusive --backend flock --lock "$PWD/AliceSlop/Saved/UnrealJob.lock" -- make -f OrraMetal/Makefile -f OrraMetal/Game/Materials/Build/Cook.mk foundry
```

The default destination is `Saved/OrraMetal/Materials/Foundry`. The output inventory `Foundry.tsv` lists each deliverable by SHA-256, byte length and relative path. Edit the Maya scene to change a material. The press samples it again at the requested side. The small catalogue previews supply no pixels to a master.

See [the cook guide](../../../OrraMetal/Game/Materials/Build/README.md) for chart selection, registered textiles and construction layers. The separate authoring command `bash Art/Foundry/Press/build.sh` calls the same graph through its plug-in target. It needs the same job lock and accepts the project root and the author's plug-in destination.

## Storage

PNT2 records the UUID, width and height in pixels and physical chart dimensions. Values are in Maya UV order with pixel centres at half a texel. The colour channels use the sRGB transfer on linear reflectance from the colour plug. They exclude lighting and exposure. The unsigned high and low bytes describe one 16-bit height over the measured relief span. A fluid optical chart uses that channel for *optical thickness*, never surface displacement. The remaining channels are perceptual roughness and linear coverage. The aggregate control on Courses has no alpha interpretation. Solids in that book have full coverage. A 2048-square master decodes to 28 MiB.

The command reads a full-resolution grid of UV samples in bounded stripes, reversibly decorrelates the colours, takes per-line differences, then compresses with LZFSE. Reconstruct every plane through the runtime reader and compare the bytes before accepting the print. Header, compressed body and decoded data all have separate checks. The accompanying JSON receipt records source and binary SHA-256 hashes and shading plugs. Production output stays separate from each small catalogue and from on-screen residency.

## Inspection

Run `bash Art/Foundry/Press/check.sh` inside the project lock for malformed input, aspect, physical stock and wet surface checks. Pass any master paths as additional arguments. Build Inspect.cpp with the project include path, C++20, libcompression and zlib. Supply a .pnt file, 32 lowercase UUID hex digits, the chart key and 1 for the malformed-input checks. Optional output path, x, y and side extract an exact interleaved seven-byte crop. CSV columns are key, extent x and y, standard deviation of height, local high-frequency residual, long-baseline difference, internal U and V steps, border U and V steps, encoded luminance variation, number of distinct high-byte height regions in a 16 by 16 partition, roughness variation and mean coverage. The first seven height metrics use millimetres. Large seam jumps, one dominant direction or duplicated areas call for direct inspection of the graph and native material at scale. The report does not measure appearance in the live renderer.

