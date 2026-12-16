# Street surfaces in Maya

Every stock in [Registry.py](source/Registry.py) refers to a registered parent in [Courses.ma](../Courses.ma). A print represents a square 320 mm across. Its material UUID, physical span, parent graph, sample coordinates, variation and source digest travel with it. A different seed changes the cut inside a material. A break in the street, the space between stones and the position of the wheels belong to the placed course.

The primary issue includes 23 materials. The [cleft issue](Cleft/Cleft.inl) changes the two bedding stones and the split flag. Use that edition for Pennant, YorkFlag and SplitFlag. The first issue made those faces look too much like sawn timber. Use the [sediment edition](Sediment/Study.md) for WheelClay and DockSilt. Use the [infill edition](Infill/Study.md) for unbound JointSand. Use [transverse end grain](Endwood/Study.md) for WoodPavior and TarBlock. Use the [revised granite face](Parting/Study.md) for GreySett. Keep the original source for the remaining 14 materials and every paired comparison. See the [dry stone comparison](Cleft/Study.md) for the two measured differences on each cut. The press convention and the parent identities stay fixed. [Photograph observations](checks/References.json) document the visible boundaries that informed this work.

Run from the game root. The following example uses a fresh, private scratch directory and the common job lock. Split the remaining names into small batches and submit each through the same lock.

```sh
work=$(mktemp -d "$PWD/Saved/OrraMetal/Courses.XXXXXX")
src=Art/Foundry/Courses/HighResolution
python3 -B "$src/Source.py"
python3 Tools/serial-unreal.py bash Art/Foundry/Press/build.sh "$PWD" "$work/Press"
python3 Tools/serial-unreal.py bash "$src/build.sh" "$work/Base"
python3 Tools/serial-unreal.py bash "$src/Cleft/build.sh" "$work/Cleft"
python3 Tools/serial-unreal.py bash "$src/Sediment/build.sh" "$work/Sediment"
python3 Tools/serial-unreal.py bash "$src/Infill/build.sh" "$work/Infill"
python3 Tools/serial-unreal.py bash "$src/Endwood/build.sh" "$work/Endwood"
python3 Tools/serial-unreal.py bash "$src/Parting/build.sh" "$work/Parting"
export MAYA_APP_DIR="$work/Prefs"
mkdir "$MAYA_APP_DIR"
maya=/Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy
python3 Tools/serial-unreal.py "$maya" -B "$work/Base/Street.py" "$work/Press/orraPrint.bundle" "$work/Base/Output" JointSand --side 2048
python3 Tools/serial-unreal.py "$maya" -B "$work/Infill/Street.py" "$work/Press/orraPrint.bundle" "$work/Infill/Output" JointSand --side 2048
python3 Tools/serial-unreal.py "$maya" -B "$work/Endwood/Street.py" "$work/Press/orraPrint.bundle" "$work/Endwood/Output" WoodPavior TarBlock --side 2048
python3 Tools/serial-unreal.py "$maya" -B "$work/Parting/Street.py" "$work/Press/orraPrint.bundle" "$work/Parting/Output" GreySett --side 2048
python3 Tools/serial-unreal.py "$maya" -B "$work/Sediment/Street.py" "$work/Press/orraPrint.bundle" "$work/Sediment/Output" WheelClay DockSilt --side 2048
python3 Tools/serial-unreal.py "$maya" -B "$work/Cleft/Street.py" "$work/Press/orraPrint.bundle" "$work/Cleft/Output" Pennant YorkFlag SplitFlag --side 2048
python3 Tools/serial-unreal.py bash "$src/checks/test.sh" "$work/Base" "$work/Base/Check"
python3 Tools/serial-unreal.py bash "$src/checks/test.sh" "$work/Infill" "$work/Infill/Check"
python3 Tools/serial-unreal.py bash "$src/checks/test.sh" "$work/Endwood" "$work/Endwood/Check"
python3 Tools/serial-unreal.py bash "$src/Parting/verify.sh" "$work/Parting" "$work/Base"
python3 Tools/serial-unreal.py bash "$src/contact/test.sh" "$work/Contact"
python3 Tools/serial-unreal.py bash "$src/contact/residence.sh" "$work/Residence"
```

Each print requires a reopened Maya graph and both high and low relief bytes. A pigment sheet alone cannot reproduce the relief. The colour channel excludes incident illumination, shadow, transient water and specular reflections. The scale of the flecks, tool marks, cuts and aggregate is an art choice. Keep liquid state on the physical layer, with separate availability for missing contact history. The contact checks use the registered paving and a controlled rain supply.

The source check verifies the inventory. The contact tests check the address, physical layer and occupied fraction. The print itself and the final in-game material require independent review at the camera distance used in play.
