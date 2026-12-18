# Planar paving probe

Use the project queue from the AliceSlop root.

```sh
python3 -B Tools/serial-unreal.py bash Saved/OrraMetal/Integration/Shimmer/StudioJoin/PatchProbe/check.sh
```

The script reads the FeatherTrial checkout, checks that a missing shader stops assembly and writes `Missing.log` and `Patch.log` here. It generates the eight jitter phases from Runtime.mm and reads the vertex and fragment interpolation declarations from Glass.metal. The 4 × 4 texture pair for each of the two substrates is Wing's diagnostic fixture. Material selection, plate sampling and the composition of the final colour, slope and roughness use the production shaders.

The projection holds the footprint constant across a planar patch. One axis spans 4 or 8 cm per pixel and the other spans one sixth of that distance. Both street orientations use a region that includes the 725–800 cm transition. The flat survey mesh uses actual paviors::visit connectivity. Its window lies entirely outside the patch to force exactly zero contribution from geometric relief while retaining the survey marker. Every vertex has the same upward normal and datum. No lights, post-processing, temporal accumulation or user assets enter this probe.

- Compare **tag-only** with **level** to check that a dry surveyed marker alone leaves the same quad unchanged.
- Compare **split** with **level** for the difference caused by tessellation. Then compare **split-centre** with **level-centre** for the diagnostic chart anchor. Every row's RGB, normal XY and roughness errors use the quad with the same anchor and phase.
- Shift measures the original per-fragment distance between the centroid and centre before any correction, averaged by hardware resolve. Phase measures adjacent-jitter linear luma differences before history. Contrast is horizontal neighbouring-pixel luma RMS. Check 1× as the raster control before interpreting 4×. Lower phase differences alone can mean loss of contrast.
- The grade probe separately compares the analytic centre slope with the negative mean gradient of the shared centimetre height surface. It integrates 12 samples per edge of each rectangular footprint. These are different estimates. Their discrepancy includes footprint filtering and the different height models.

The expected workload is one setup and gradient submission plus eight batches of forty material draws. The summary includes command durations, failures and invalid timings. Passing controls do not establish that the alternative chart anchor improves the actual game.
