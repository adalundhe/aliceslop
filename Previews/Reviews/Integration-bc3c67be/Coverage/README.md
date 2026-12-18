# Planar street coverage experiment

Run from the project root through the shared queue.

```sh
python3 -B Tools/serial-unreal.py bash Saved/OrraMetal/Integration/Shimmer/StudioJoin/CoverageProbe/check.sh
```

The probe reads FeatherTrial’s runtime jitter, Metal interpolation declarations and production material code. The dry textures and zero-height meshes match PatchProbe. A missing material must stop assembly before submission. Results go to `Coverage.log` and `Missing.log` in this folder.

- **baseline** calls the original paintedCourse at the MSAA centroid.
- **centre** shifts the chart anchor to the centre of the pixel while retaining paintedCourse.
- **coverage** at 4× evaluates paintedSite once per covered hardware sample using the device’s default top-left XY sample positions. The plate uses a quarter-area footprint with the original display pitch for the geometric fade. These samples replace the joint and strip quadrature for this experiment. The fragment averages linear pigment, slopes and fourth-power roughness before normalizing. Hardware then resolves the covered lanes. Normal and roughness reconstruction are nonlinear, so a split pixel can differ from a quad after resolve. At 1× this variant repeats the unmodified baseline.

The probe compares both road orientations, 4 and 8 cm long axes, all eight jitter phases, and level, tag-only and subdivided meshes. RGB, normal XY and roughness RMS compare each result with its method’s quad. Phase measures adjacent jitter luma differences. Contrast measures lateral luma differences. The coverage diagnostic records the RMS of each pixel’s resolved lane count. The reference reports centroid displacement in cm.

Each method and mesh has its own submission per orientation, pitch and sample count. The 72 render submissions cover 576 draws. The total includes the setup submission. Timings apply only to these small material passes. Controls check inputs, domain coverage, tag invariance and valid timing. Consider the phase residual alongside detail, split error and GPU cost. There is no history, illumination, physical relief or wet-film test here.
