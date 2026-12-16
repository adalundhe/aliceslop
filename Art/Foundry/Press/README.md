# Surface masters

The Foundry keeps one physical chart per material, in centimetres. The Maya scene is the editable source. The .orra previews in the books are small catalogues. These masters sample the source graph again at the requested resolution. Setting a smaller preview size never changes their input.

Build the command from the repository root on Apple silicon with Maya 2027 and MtoA installed.

```sh
python3 Tools/serial-unreal.py bash Art/Foundry/Press/build.sh
python3 Tools/serial-unreal.py /Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy -B Art/Foundry/Press/sheet.py Saved/OrraMetal/Maya/orraPrint.bundle Saved/OrraMetal/Environment/Press Art/Foundry/Stonework/Quarry.ma:PortlandRoach Art/Foundry/Trades/Glass.ma:GlassCrownGlass --side 2048
```

Omit the material suffix to print a whole book. The launcher pauses production between plates after a batch to share the machine. It resumes by verifying the source, registration, sampler and output checksums. Use a separate destination for a revision. A missing receipt, damaged file or changed registration stops the batch. Do not publish these working directories.

## Storage

PNT2 records the UUID, width and height in pixels and physical chart dimensions. Values are in Maya UV order with pixel centres at half a texel. The colour channels use the sRGB transfer on linear reflectance from the colour plug. They exclude lighting and exposure. The unsigned high and low bytes describe one 16-bit height over the measured relief span. A fluid optical chart uses that channel for *optical thickness*, never surface displacement. The remaining channels are perceptual roughness and linear coverage. The aggregate control on Courses has no alpha interpretation. Solids in that book have full coverage. A 2048-square master decodes to 28 MiB.

The command reads a full-resolution grid of UV samples in bounded stripes, reversibly decorrelates the colours, takes per-line differences, then compresses with LZFSE. Reconstruct every plane through the runtime reader and compare the bytes before accepting the print. Header, compressed body and decoded data all have separate checks. The accompanying JSON receipt records source and binary SHA-256 hashes and shading plugs. Production output stays separate from each small catalogue and from on-screen residency.

## Inspection

Run PrintTest through the normal engine check for damaged inputs and aspect ratios. Build Inspect.cpp with the project include path, C++20, libcompression and zlib. Supply a .pnt file, 32 lowercase UUID hex digits, the chart key and 1 for the malformed-input checks. Optional output path, x, y and side extract an exact interleaved seven-byte crop. CSV columns are key, extent x and y, standard deviation of height, local high-frequency residual, long-baseline difference, internal U and V steps, border U and V steps, encoded luminance variation, number of distinct high-byte height regions in a 16 by 16 partition, roughness variation and mean coverage. The first seven height metrics use millimetres. Large seam jumps, one dominant direction or duplicated areas call for direct inspection of the graph and native material at scale. The report does not measure appearance in the live renderer.

