# Nell · Independent shoulder and pelvis controls

[Open the editable Blender rig](../Nell-Yard.blend) · [Build and check script](../nell_yard_rig.py) · [Unreal movement study](Yard.md)

The file opens in Pose Mode with the sternum selected. The eight meshes come from [the gameplay cast](../cast.blend). The bind pose is neutral and unkeyed. The rings around the torso and the diamonds at the shoulders select individual controls. Blue marks Nell's left and red marks her right.

## Try the separation

1. Select the lowest ring, **pelvis**. In the default global orientation, press R, Z, type 8 and press Return. The skirt and legs turn with the pelvis. The shoulders retain their heading. The waist twists through the lower corset.
2. Select the highest ring, **sternum**, and enter R, Z, −6. The neckline and shoulders turn the other way. The lower ribs and lumbar controls let you spread the bend along the back.
3. Select one shoulder diamond. Use R, X for elevation and R, Z for forward or backward reach. The yoke and attached sleeve move together. The opposite shoulder stays available as support. Rotate **upper_arm.L** or **upper_arm.R** separately to swing the arm.
4. Translate **pelvis** with G, Z to move the belt. The lower back follows the translation. Rotate **root** for a whole-character turn. Select all controls with A, then use Alt-R and Alt-G to clear rotations and translations. On Mac, Alt is Option.

## Control layout

| Control | Pivot or span in centimetres | What to watch |
| --- | --- | --- |
| pelvis | Belt at 99, hips at 86 | Weight transfer, leg sockets and skirt |
| lumbar | 99–110 | Lower bend and waist compression |
| ribs | 110–122 | Counterturn and side bend |
| sternum | 122–135 | Upper trunk, base of the neck and shoulder line |
| clavicle.L and clavicle.R | Through each shoulder at X −1, Y ±15.75, Z 135.6 | Reach and lift without a matching movement on the far side |
| neck and head | Neck base at 135 and head pivot at 143.3 | Stabilise the head while the chest turns |

Blender uses metres with +X forward and +Y left. Unreal mirrors Y at export. Pelvis and lumbar share a location through a pose-space constraint. Both inherit the root heading. The pelvis can carry the legs around while the upper branch retains its own rotation. The dress uses volume-preserving skinning with separate blends along the waist, ribcage, yoke and sleeve caps. The ring positions are spaced for selection. The pivots remain at the corresponding skeletal landmarks.

This is a forward-kinematics posing study. The arms and legs have editable joints. During a pose, the boots follow the legs and the skirt follows the pelvis. For ground contacts, air drag, wet fabric, procedural running and gameplay transitions, use [the live rehearsal yard](../../Play%20Nell%20Yard.command). Its runtime controls are implemented separately. Saving a Blender pose here leaves the Unreal build unchanged.

## Verification

A Blender 5.3.1 reload checked 21 pose controls, six custom handles and 935,144 mesh vertices. A 12° local X rotation of each clavicle in turn displaced the matching yoke by up to 2.34 cm. The head and opposite arm stayed within 0.01 mm of rest. The test also exercises pelvis translation, independent yaw, upper-arm motion and the three trunk intervals.

Run from the project root to test the saved neutral rig in memory.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Art/nell_yard_rig.py -- --check
```

Omitting `-- --check` rebuilds `Art/Nell-Yard.blend` from the cast and replaces the study. Save any keyed variations under separate names before regenerating.
