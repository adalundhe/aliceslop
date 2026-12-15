# Leaves in the metropolitan water system

Open **Tissue.mb** in Maya 2027, in centimetres with Z up. It is the source for the near and street meshes, the joints, skin weights, UVs, painted vein courses, bump relief and standardSurface materials. Select LondonPlane, PlaneWing or FlagTip and move **waterLoad** between 0 and 1. Each fitted control has a support joint, three driven joints and four editable ngSkinTools 2 layers on each of the two closed meshes. Each material reads the same load as the deformation. The lighter side, missing edges and ribbing survive a change of orientation.

The control represents absorbed water divided by capacity. The artist authors a response to a state. Only Physics can advance that state, change buoyancy or move a detached piece. The mesh has no looping current, age or sink animation. No piece is released just by loading these files.

## Check a saved scene

From the project root, run

```sh
python3 Tools/serial-unreal.py bash Art/Foundry/Riverworks/verify.sh
```

This verifies the registered Maya scene against the exported stock, and leaves a new inspection folder under Saved/OrraMetal. It uses Maya 2027 standalone, ngSkinTools 2, MtoA and the Apple command-line tools. Set MAYAPY to point to the matching Maya interpreter if necessary. Existing artist files and preferences stay intact.

- **publish.py** reopens the saved binary in a clean process with script nodes off. It evaluates nine positions of the wet controls, reads the actual mesh, per-corner normals, assignments and UVs, and samples the connected Maya shading networks. A midpoint check rejects a nonlinear material that would be lost in the endpoint interpolation. Alpha is not used to remove holes in a solid mesh. The native reader verifies the ORY1 stream before use.
- **Stations.json** binds each catalogue UUID to a named control and closed shell. **binding.py** exercises reordering, omissions, duplicated UUIDs, broken identity and invalid physical inputs. **measure.json** records the unsaturated survey. **Closed.json** holds the minimum-volume evidence for the animated envelope.
- The C++ section writer intersects the same closed triangles with horizontal planes. The packed lookup has 33 load rows per stock and 129 quantised levels per row. The two native tests compare it with the submitted positions, invert immersed volume and reject impossible loads. These horizontal cuts assume the stock frame is level. A tilted body needs its own sections in the direction of gravity or a direct clip. Neither projected area nor a horizontal immersion curve is a model of vertical drag.
- **Flotsam.mb** preserves the closed base forms. **tool.py** and the rig and look modules reconstruct the original working setup from it into an empty output directory. Use them only to regenerate that setup. Exporting an edited Tissue.mb must never rebuild it from the earlier stock. **flotsam.py** and **measure.py** document the original shell construction and survey.

## Survey and limitations

London's [Victoria Embankment Gardens](https://historicengland.org.uk/listing/the-list/list-entry/1000844) provide the dense urban setting. The [Woodland Trust description](https://www.woodlandtrust.org.uk/trees-woods-and-wildlife/british-trees/a-z-of-british-trees/london-plane/) informs the plane leaf silhouette. The intact and torn leaves are separate original forms. A detached yellow flag tip is included as an alternative shape for vegetated margins. A stock entry alone says nothing about where it grows or where debris has collected.

The plane litter estimate uses [Table 2 of the Angers litter study](https://www.frontiersin.org/journals/soil-science/articles/10.3389/fsoil.2026.1777598/full), 12.1 m²/kg for Platanus × acerifolia. We scale the dry one-sided surface of the Maya blade by 0.1/12.1 g/cm². We assume that the torn piece has the same areal mass. [Iris population data](https://idus.us.es/server/api/core/bitstreams/f56d1275-6d06-424e-bcb5-b4992623e992/content#page=8) describe living leaves. The 0.0065 g/cm² dry value for our torn flag tip is an art and simulation estimate. None is an individual specimen measurement from Victorian London.

| Stock | Dry plan, cm² | Dry volume, cm³ | Dry mass, g | Maximum absorbed water, g |
| --- | ---: | ---: | ---: | ---: |
| LondonPlane | 225.186 | 3.33654 | 1.957231 | 1.96997 |
| PlaneWing | 52.862 | 0.721768 | 0.502353 | 0.37166 |
| FlagTip | 19.190 | 0.355338 | 0.137206 | 0.26023 |

Dry mass occupies space. The solid-density proxy of 1.45 g/cm³ comes from the [foliar dry matter range discussed in Tree Physiology](https://academic.oup.com/treephys/article-pdf/28/2/225/4638517/28-2-225.pdf#page=3). That analogy needs species-specific validation. For the eight linear pose intervals, signed enclosed volume is a cubic. The smallest Bernstein control volume bounds the available space from below, including between poses. Subtracting dry solid volume gives a conservative cap on available pore volume. The gram capacity uses reference fresh water at 0.99820715 g/cm³ and a separately authored upper limit. The local liquid density belongs to the receiver.

Permeability, trapped air, decay, drag coefficients and soak durations still need wet specimen measurements. The section tests check geometric and dimensional consistency. They do not establish the rate of settling or prove any gameplay debris has appeared.
