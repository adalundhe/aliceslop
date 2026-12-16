# Two dry deposits

The earlier WheelClay and DockSilt had repeated horizontal streaks. The revised Maya edition keeps both 320 mm stock charts and every parent plug unchanged. It supplies dry pigment, height, scatter and the registered palette coordinate. The placed material owns orientation and location. Actual loading, surface water, displacement and optical wear have separate owners. There is no wheel track, puddle shadow or baked reflection in either chart.

* WheelClay, slot 14, has a 1.19 mm relief span, 28 mm coarse scale and 1.18 mm inclusions. Broken patches carry a raised rim at one side. Smaller fragments cluster along that edge. The lip and cut are offset so a grazing view has a chance to show the peel. [Mud peeling and horizontal crack formation in drying clays](https://agupubs.onlinelibrary.wiley.com/doi/full/10.1029/2010JF001842) motivates the asymmetric lifted edge. The authored stock does not simulate shrinkage or require current dryness.
* DockSilt, slot 19, has a 1.33 mm span, 42 mm coarse scale and 1.72 mm inclusions. Short curved deposits divide and fade around a quieter head. Coarser fragments are more prominent along one bank. [Advective sorting of silt](https://onlinelibrary.wiley.com/doi/10.1111/sed.12889) and [laboratory work on mixed grain sizes](https://media.suub.uni-bremen.de/bitstream/elib/539/1/00103388-1.pdf#page=47) support a size distinction. Their flume conditions are not the street. The shapes and numerical weights are artistic choices.

The two registered nominal grain diameters are 25 and 34 micrometres, below both the 156.25 and 78.125 micrometre pixel pitches. The visible pattern represents clusters and accessory inclusions. Keep those distinct from the optical coverage due to actual measured mass.

## Reproduction

Run from the project root, using a fresh work directory with the original press and the separate Base and Sediment builds. Keep each native command inside the shared job queue. The source checks need no Maya launch.

~~~
src=Art/Foundry/Courses/HighResolution
python3 -B "$src/Sediment/prepare.py" --expect 3978ad1dc1236142f11010943ff8db3097ff7fe878419c1e5ec9381b3fa2af97
python3 Tools/serial-unreal.py bash "$src/Sediment/build.sh" "$work/Sediment"
python3 Tools/serial-unreal.py bash "$src/checks/test.sh" "$work/Sediment" "$work/Sediment/Check"
python3 Tools/serial-unreal.py python3 -B "$src/Sediment/Continuity.py" "$work/Base" "$work/Sediment"
python3 Tools/serial-unreal.py "$maya" -B "$work/Sediment/Street.py" "$work/Press/orraPrint.bundle" "$work/Sediment/Prints" WheelClay DockSilt --side 2048
~~~

Check Base/Check and its signed Plate reader before the continuity run. Generate the corresponding original pair from Base with the same variant and physical pitch for comparison. Use checks/Measure.py with the native Inspect reader on each pair to obtain the raw files, then run Cleft/FieldStudy.py on each directory, selecting WheelClay and DockSilt. Pass those two JSON outputs to Sediment/Compare.py in original, revised order. The test compares four physical pitches across local 63 mm windows and a full 320 mm chart. Keep the unchanged JointSand control.

The earlier 63 mm windows at 0.625 mm separation gave Y/X pigment and height ratios of 1.403 and 1.263 for clay, 1.468 and 1.390 for silt and 1.028 and 1.012 for the sand joint. The direction test checks for repeated lines. It cannot establish recognition, dry colour fidelity in the street, the correctness of a wet highlight or whether a deposit has been removed.
