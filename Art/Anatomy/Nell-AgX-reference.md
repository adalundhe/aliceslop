# Nell’s scene-linear color check

The dry Blender shots share the sRGB display, AgX view and **AgX – Medium High Contrast** look. Reading the three `AliceSlop/Saved/NellDry/*/source.json` records gave −0.4 EV for Listening and Strands and +0.6 EV for Glove. Exposure stays outside the transform so both sides can use the same input scale.

## Reproduce the test

Run from the repository root on the Mac. No scene render is needed.

```sh
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 VECLIB_MAXIMUM_THREADS=1 \
  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup \
  --disable-autoexec -t 1 --python-exit-code 1 -P Tools/nell-agx-reference.py
```

The [generator](../../Tools/nell-agx-reference.py) reads Blender’s installed color configuration. It copies the dependent spaces, Standard reference transform, AgX view transform, the look in AgX Log, and both original tetrahedral tables into [Color/NellAgX](../../AliceSlop/Color/NellAgX/config.ocio). The single named view **Nell AgX** applies the look automatically. The bundle keeps the source credits. The source files come from Blender 5.3.1 under `5.3/datafiles/colormanagement`. The check writes 16-bit PNG probes and a hash-bound `verification.json` in `AliceSlop/Saved/NellAgX`.

For two **straight, scene-linear Rec.709** EXRs, append `-- --blender-exr <left.exr> --yard-exr <right.exr> --ev -0.4`. Omit `--ev` for pre-exposed values. Remove Unreal pre-exposure and account for any source-specific scene unit conversion before comparing. The tool assumes the same linear primaries and exposure calibration on both sides. OpenEXR alone cannot guarantee this. Supply flat RGB or RGBA only. It writes `Blender.png` using Blender’s native view and `YardOCIO.png` through the independent bundle, then reports the absolute display difference. A scene-level comparison needs registered inputs at equal resolution. Display PNGs or previously tonemapped movies cannot recover linear light.

## Evidence

Blender 5.3.1 and PyOpenColorIO 2.5.0 processed 34,391 samples, comprising 4,913 neutral values from −12 through +10 stops around 18% gray and six 17³ RGB lattices with maxima from 0.001 through 32. Each error below uses 0–255 display-code units per channel with fractional precision after display clipping. The native Blender comparison uses `Image.save_render` on a float buffer with dither disabled, plus an independent 16-bit PNG writer on the bundle side.

| Test | Mean | 95th percentile | Maximum |
| --- | ---: | ---: | ---: |
| Source OCIO pipeline vs exported display view, CPU | 0.000037 | 0.000152 | 0.000692 |
| Native Blender vs exported view, 0 EV | 0.00194 | 0.00778 | 0.00780 |
| Native Blender vs exported view, −0.4 EV | 0.00192 | 0.00778 | 0.00780 |
| Native Blender vs exported view, +0.6 EV | 0.00204 | 0.00778 | 0.00780 |
| Drop the look, keep AgX | 5.556 | 11.556 | 42.981 |
| Round only the two table textures to float16 | 0.026 | 0.102 | 0.722 |
| Original NellAgX.png at portrait weight 0.89, neutral ramp | 0.903 | 3.790 | 4.973 |
| Original NellAgX.png at full weight, neutral ramp | 0.641 | 3.558 | 4.766 |

The last two rows reconstruct the neutral curve in [nell_agx.py](../nell_agx.py), the sRGB trilinear lookup and the blend in UE’s `PostProcessCombineLUTs.usf`. They exclude gamut changes, lighting and separate camera grades. The original lookup cannot recover highlights already clipped by that curve. The half precision row isolates table rounding on the CPU. The test also extracts HLSL with the UE wrapper’s optimization flags and checks two 3D textures with edges 37 and 57. A separate same-input float EXR check containing negatives and highlights passed within 0.0078 code at −0.4 EV. A display PNG used as EXR was rejected.

## Metal compatibility

The first launch produced a Metal shader compilation error. The OCIO log grading primary generated a three-channel condition on gamma even though all three components were the identity. This look has only contrast, so the generator emits its exact affine operation on each AgX Log channel, `1.2 × c − 0.08`, around the same 0.4 pivot. It preserves both original lookup tables and compares to the untouched source look before import. The importer verifies the hashes. A different Blender look requires a new comparison.

## UE 5.9 handoff

Run [the serialized asset builder](../../Tools/nell-ocio-mac.sh) with the OpenColorIO plugin enabled. It checks the generated hashes, creates or updates `/Game/Orra/Color/OCIO_NellAgX.OCIO_NellAgX`, and requires precisely one desired source (`Linear Rec.709`) and one desired display / view (`sRGB` / `Nell AgX`). The forward view contains the look. A plain conversion to the sRGB color space would skip it.

[Epic’s viewport and PIE guide](https://dev.epicgames.com/documentation/unreal-engine/apply-color-conversion-to-the-level-viewport-and-play-in-editor-with-opencolorio-in-unreal-engine) describes creating an in-game display extension. The installed 5.9 plugin’s `OpenColorIODisplayExtensionWrapper.cpp` targets PIE and the primary game viewport. Hold the wrapper alive from BeginPlay through EndPlay. The extension’s `SetupView` requires valid render resources. `OpenColorIORendering.cpp` requests linear output without the film curve. The OCIO pass runs after Tonemap. Disable additional grading and the older lookup for the match, control exposure separately, and verify the active output mode. Linear SDR back buffers and HDR monitors require a suitable output transform. This bundle targets encoded SDR sRGB.

These measurements test color conversion. The installed Unreal wrapper uses OCIO 2.5.1. Actual viewport execution, final camera exposure, Metal shader precision, material response and lighting require separate checks in a fresh capture.
