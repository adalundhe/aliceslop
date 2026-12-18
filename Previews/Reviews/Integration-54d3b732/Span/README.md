# Paving over long projected footprints

Use the project queue from the repository root.

```sh
python3 -B Tools/serial-unreal.py bash Saved/OrraMetal/Integration/Shimmer/StudioJoin/Walk/Span/check.sh
python3 -B Tools/serial-unreal.py bash Saved/OrraMetal/Integration/Shimmer/StudioJoin/Walk/Span/check.sh Saved/OrraMetal/Integration/WalkTrial
```

The first command compares FeatherTrial with itself. Equality deliberately fails the improvement check. Pass a candidate project root or its OrraMetal directory for a paired run. The script rejects an absent shader, validates the source tape hash, extracts the runtime jitter table, and reads yaw and root position from the final tick of each of pictures 72 through 79.

The test uses local flat-ground Jacobians at nominal longitudinal footprints of 60, 100 and 140 cm. For camera height H, focal length f in pixels, and projected footprint P, the nominal depth is sqrt(P H f). The transverse footprint is depth / f. The longitudinal vector includes shear from the lateral station. Each of 36 tracks runs both along the street and rotated by 90 degrees. The held case applies only projection jitter. The moving case adds recorded heading and root displacement, with a fixed nominal travel boom. This is a planar fixture without collision, shake or lens processing. The stations use actual laid world coordinates and are grouped by the actual centre course on each phase, including incidental kerb crossings.

FeatherTrial supplies the dense reference. It calls paintedSite on 128 by 4 equal-area subcells with the subcell footprint. Both baseline and candidate call their own paintedCourse once per full footprint. All use contrasting diagnostic plates, with dry stock, no added crystalline detail, the stock address from the game and the original paint and grain logic. The lighting check uses the same open, clear night atmosphere on all sites, the dry dielectric sky formula and a finite spherical lamp. It excludes shadows, secondary queries, fog along the camera path, display transfer and temporal reconstruction. Sky and lamp errors are linear. The fourth root of mean roughness to the fourth gives equivalent isotropic roughness. Phase error measures the adjacent change of the error against the moving dense reference.

The script requires improvement in aggregate sky return, sky phase and equivalent roughness for each of Setts, Channel and Flags. It also reports pigment and lamp terms for review. It checks the 0.5 cm control, validates centre material ownership, and sums GPU time across both setup commands, both material commands and the dense command. These timings describe the fixture alone. The coordinator owns the build and execution, including the separate live and replay checks for a candidate.
