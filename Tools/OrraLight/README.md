# Inspect the actual submitted street

These readers use the geometry and camera captured by [Survey.hpp](../../OrraMetal/Lighting/Survey.hpp). The editable DCC scene is useful for checking surface scale, the location of a blocker, camera calibration and the path from a source to a receiver. Use the native game for the final image, motion, animation, timing and input evidence.

## Reproduce

Run from the project root. Use fresh output names. The game launcher and each standalone DCC job take the project lock separately. Leave interactive editors open.

```sh
base=Saved/OrraMetal/Lighting/StudyA
bash "Play Saint Orra Metal.command" --capture "$base" --traverse --width 3840 --frames 9 --capture-from 8 --light-survey
python3 Tools/serial-unreal.py env DYLD_FALLBACK_LIBRARY_PATH=/Applications/Autodesk/maya2027/plug-ins/xgen/lib /Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy -B Tools/OrraLight/MayaStudy.py "$base.survey" "$base-maya.mb"
python3 Tools/serial-unreal.py /Applications/Blender.app/Contents/MacOS/Blender -t 1 -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/OrraLight/BlenderStudy.py -- "$base.survey" "$base-cycles" --samples 16 --save
```

Both readers verify the shot string, frame number, resolution, frame and mesh digests and page extents. A point in front of the camera should project to the same pixel after converting units, handedness, winding, principal point and sensor size. Reject a mismatched frame or stale geometry. Each reader produces a JSON record with the measured errors. Blender requires Metal, uses native shader nodes and can isolate the boundary sky or fixtures with `--only sky` and `--only fixtures`. `--validate` checks assembly without rendering. Maya standalone exports a new scene with native geometry and editable Arnold materials.

## Limits of the experiment

The exported resident static triangles exclude the moving cast, hair, particles, accumulated surface changes and lens beads. The illumination model uses its own approximations. The original survey uses one gas spectrum and radius and a constant environment for the Cycles background. It cannot test subsequent directional photometry. The finite near-field source response, indirect solve, fog, wet appearance and reconstruction differ between DCC and game. A projection pass measures coordinate correspondence only. A still can reveal missing geometry and gross radiometric differences, never establish gameplay quality.

The [first Maya record](../../Saved/OrraMetal/Lighting/L19e-Maya.json) and [first Cycles record](../../Saved/OrraMetal/Lighting/L19-Cycles.json) refer to the earlier build `56c7d822`. The original mesh supplied 649,118 vertices, 331,905 triangles and 138 fixtures. Among 424 projection checks the maximum displacement was 0.00638 px in Maya and 0.01486 px in Blender. The editable files are [L19e Maya](../../Saved/OrraMetal/Lighting/L19e-Maya.mb) and [L19 Cycles](../../Saved/OrraMetal/Lighting/L19-Cycles.blend). Later architecture requires a fresh capture.
