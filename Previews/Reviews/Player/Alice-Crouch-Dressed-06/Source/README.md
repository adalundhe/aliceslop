# Nell’s fast crouch · take 06

[Both sides in motion](../BothSides.mp4) · [Matched before and after](../Compare.mp4) · [Offline pose player](../Crouch.html) · [Eight directions](../../Alice-Movement-16/Movement.html)

The recording uses the actual dry city, the fitted character and the 1,680-command crouch-pace route. The faster section runs from 4.15 through 7.65 seconds. In the settled passage an arm cycle takes about 74–75 displayed frames at 60 Hz. Take 04 took 37–38 frames. The shield and sword upper arms now sweep through 13.40° and 16.29° in profile. The blade’s pitch range is 11.17°. Supporting boots and the faster, taller crouch keep the 04 schedule. The first 249 pictures are identical after decode.

## Pick the matching source

| Folder | Required original | What changes |
|---|---|---|
| 04-to-06 | Swift374 | Seven movement files, including the new carried step, plus the passive reach correction within those files |
| 05-to-06 | Calm391 | The one-file change to how the wrist enters the reach limit |
| Metered | Integration/Metered or Integration/BellStamp with the registered Maya sources | The full 58-file movement change, including the later crossing-step profile and tests |

These are three alternative starting points. Apply one patch to a complete matching checkout. Keep the integrated base and its character setup, rig, game settings, shader assembly and contact system together. Never stack the three patches. The two frozen integration hosts keep their three Maya originals in the project root. The 04 and 05 hosts already include those inputs. An already modified checkout that fails a digest needs a three-way review before installation.

## Verify without changing the source

Each Paths.json holds SHA-256 before and after, with a dash for an absent file. Verify.py checks each supplied file, applies and reverses the selected change in a temporary directory, compares the entire resulting set twice, then checks the original files again. On the original workstation, from Saved/OrraMetal/Movement203, run

```sh
proof=../../../Previews/Reviews/Player/Alice-Crouch-Dressed-06/Source/Verify.py
python3 -B "$proof" 04-to-06 Swift374
python3 -B "$proof" 05-to-06 Calm391
python3 -B "$proof" 04-to-06 Ease396 --after
python3 -B "$proof" Metered ../Integration/Metered --art-root ../../..
python3 -B "$proof" Metered ../Integration/BellStamp --art-root ../../..
python3 -B "$proof" Metered Crossing418 --after
```

From this Source directory use `shasum -a 256 -c Source.sha256` to check the bundle. The patch format is `git apply -p2` from the matching project root. The emitting Maya version leaves trailing spaces in four tangent arrays. Preserve the exported scene bytes so its registered checksum stays valid.

## Runtime path

The 120 Hz controller advances one support phase. The arm controller measures that phase in strides through the engine’s phase wrapping and spline evaluation. It eases from the slow hold to the faster, smaller arcs as speed rises. The source of the limits and the signed keys is `Game/Config/Characters/Locomotion/traversal_config.json` within OrraMetal. Registered sparse overrides mirror that path beneath the project override root or a directory selected by `ORRA_CONFIG_OVERRIDES`. The new crossing arm values in Metered are specific to the character. Engine interpolation, reach and support keep their common units.

The profile test exercises all 12 arm settings through the registered override mechanism. It includes an unaffected forward bearing for crossing changes, the ordinary crouch and upright movement, withdrawal of every override and ten invalid configurations. Stability418 covers 73 routes, 51,840 simulation steps and 1,140,480 foot sites. The eight directional step tests use a longer clear lane so a wall cannot masquerade as a short stride. The direction study runs on the joined controller. It is separate from the two full forward films.

## What the evidence supports

The rendered build is `2831bea75504810919b3b30223f6227edf1a90f91c26f68fb2b14ac0857480e9`. The two views have separate camera and spatial-audio data. The commands and pose witnesses match. The dry 1,920 × 1,080 films use groom level 4, with 2,905,540 triangles compared with 11,552,710 on the close groom. The forward export took 30.743 ms median and 36.723 ms p95 on the GPU. The live check submitted 75 frames and received zero confirmed display times in the locked session. Native 60 fps delivery is the recording cadence. Live presentation remains unverified.

The pace change and the passive reach change can be checked independently. AtRest408 compares against the same reach solver with only the fast arm exchange withdrawn. The final 210 simulation steps match. With the earlier reach solver, the right wrist and tip finish 0.81 cm and 4.81 cm away. The broader crossing-arm test reduced the settled sweeps in all eight directions. Some entry and exit turns still move through more pitch than the old carry. Leftward travel reaches 22.0° across that larger interval, compared with 16.1° originally.

The opposite camera exposes a separate fitted guard and skirt crossing at rest and on return. Fit396, Supports396 and Clearance.csv preserve the original contact measurements. The 112 sampled garment poses are a targeted check. They do not establish clearance between samples. This bundle preserves the exact 06 film and its sources for comparison while the independent garment clearance work proceeds.
