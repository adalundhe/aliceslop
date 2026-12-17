# Maya material library

A greengrocer's cabbage, the dusty bloom on a damson and a glass of porter need different coordinates. Use the field's physical extent when placing the material. A cabbage leaf has a butt and a tip. A beer head has a local waterline. A volume uses all three dimensions and an extinction coefficient.

## Choosing an input

| What the object needs | Editable source | Interpretation |
|---|---|---|
| Leaf, stalk, root or skin | `Provisions/Greens.stock` and `Greens.ma` | Follow the growth axis. Relief is a solid height. Retain a separate cut face where the object exposes one. |
| Fruit skin and cut surfaces | `Provisions/Orchard.stock` and `Orchard.ma` | Preserve the distinction between skin and interior. The object supplies the shape and where the cut occurred. |
| Shell, fracture, lip or seat | `Provisions/Strand.stock` and `Strand.ma` | Centre growth at the hinge, spiral or apex as specified for that part. Keep worn chalk faces, exposed ribs and the sheltered seat separate. |
| Fish skin, fin or curing surface | `Provisions/Shoal.stock` and `Shoal.ma` | Run V down the body. Keep the mottled and blind faces distinct. Use the exposed pockets only where scales are absent. |
| Milk products or eggs | `Provisions/Dairy.stock`, `Impressions.json` and `Dairy.ma` | A worked piece and its negative carry the same impression in tool space. Read the cut, fat, membranes and broken shell separately. A mark records one contact. |
| Rock dove plumage | `Provisions/Pinion.stock`, `Remiges.json` and `Pinion.ma` | Both faces use the quill frame and share their aperture map. A tear shows the material beneath. For the collar use the conditional cortex field and coated fraction on the exposed upper filaments. |
| Liquid seen through a vessel | `Liquids/Cellar.charge` and `Cellar.ma` | The section stores optical thickness. Its coordinates run from the base up. The vessel, content mass, level and free boundary belong to simulation. |
| Paper stock, bindery paste and marbling baths | `Liquids/MillVat.charge` and `MillVat.ma` | Orient the tray using the working direction. Keep the fibre suspension, separated surface and incoming tool mark with the bath. |
| Ceramic slip, print colour and dye work | `Liquids/SlipHouse.charge` and `SlipHouse.ma` | The recipe supplies the channel, carrier components and optical path. The receiving ceramic, paper or cloth has its own surface and identity. |
| A frothy head | `Liquids/Cellar.heads.json` | The glass can hold a wet climbing edge, torn patches, bubbles of several scales and a liquid fraction below. Each entry applies to its named recipe only. |
| Mist, smoke, droplets or airborne dust | `Air/Suspensions.plume` and `Suspensions.ma` | Sample the volume inside its three-dimensional bounds. Keep the host gas separate from particulate mass. The density chart gives a shape at unit loading. |

The two foam studies linked in the recipe describe modern samples. Their imagery informed the variation in cell structure. The recipe lengths, colours and contrast are art direction. No historic carbonation, emission, absorption rate, temperature response or mass was inferred from those images. Each book carries its own evidence and placement limits. An unknown physical property stays unknown. A carrier UUID describes a component of a mixture and never licenses using its pure-liquid equation for the mixture.

## Attached growth and sections

The Provisions shelf includes eight additional Maya source books. Each reopened chart uses its original UUID, a centimetre swatch and its original 128-square receipt. The section span records local relief. It cannot supply the thickness or load of an entire object. All colours, sizes and optical intervals in this group are authored approximations. The adjacent evidence tables identify visual references and the limits of each interpretation.

| Source | Use |
|---|---|
| Margin.stock and Colonies.json | Choose a declared support and exposure before using the attachment chart. The mask ends at the edge of the colony. Bare spots retain their own surface. |
| Fruiting.stock | Use an opposed pair in one local frame. The two sides share one silhouette and one component. |
| Damp.stock and TimberLoss.stock | A deposit uses its registered receiver and a separate footprint. A section showing a damaged body replaces the corresponding dry surface in that patch. Neither chart establishes a moisture history or lost mass. |
| Integument.stock | The outside of a proposed contact in the original rest frame. Preserve the separately owned pore and hair detail. |
| NailUnit.stock | A registered bed and a transmitting plate have different boundaries. Use the plate only over its own bed. |
| Serosa.stock and Lumina.stock | Apply the outer covering or the interior face as specified. Overlying planes retain their original neighbour. The two conditions of the folded lumen are alternate readings of one component. |

For all but Margin, each stock file has a matching .context.json. Its sources describe morphology, placement and uncertainty. The support field refers either to a registered material or to an external plan with no claimed placement. A solid transmission interval is specified in millimetres. Its Maya depth is in centimetres and distinct from relief. Keep the parent on every uncovered part. One plan does not imply multiple superposed skins, circulation, stains, a fluid inventory or an additional heat source.

## Build and check

From the project root under the normal shared job lock, use a new output directory for each revision.

```sh
python3 Tools/serial-unreal.py python3 -B Art/Foundry/Press/Collection.py --root "$PWD" Saved/OrraMetal/Collection
python3 Tools/serial-unreal.py python3 -B Art/Foundry/Press/RegistrationTest.py --root "$PWD"
```

A workshop entry has a paired `.contacts.json` record. Its receiver identifies one authored use by material UUID, registration digest, book and key. A raised nib in a trough and a mark transferred onto paper occupy different coordinates. Keep the tool section with the source. Use the actual contact, material and available charge to form any deposited mark. The library has no authority to create mass, estimate mixture properties from the carrier alone or replace the contact simulation. Process references and provisional art choices are recorded with each recipe.

The compiler reads the reopened scenes, the recipe rows and the signed observations. It verifies graph connections, UUIDs, roughness and height or optical thickness, along with the separate density and volume-shader bindings. It writes the surface directory in `Collection.stk` and the complete surfaces and volumes in `Collection.json`. This directory records the authoring sources. It does not allocate a texture for every entry.

Recheck a surface book in Maya 2027 with MtoA. Use the same command for Greens, Orchard, Cellar, MillVat and SlipHouse, changing the book and destination.

```sh
python3 Tools/serial-unreal.py /Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy -B Art/Foundry/Press/Gather.py Art/Foundry Saved/OrraMetal/CheckCellar Cellar confirm 128
```

The 128-square check reads the actual output plugs to identify the source. It is independent of the resolution of the production plate. Use the full source graph for 2K or larger prints. Read the signed volumes in a clean folder using `fine` and compare the full record, including the density digest of every field. The `check` operation compares an earlier `make` in the same folder.

```sh
mkdir -p Saved/OrraMetal/CheckSuspensions
cp Art/Foundry/Air/Suspensions.ma Saved/OrraMetal/CheckSuspensions/
python3 Tools/serial-unreal.py /Applications/Autodesk/maya2027/Maya.app/Contents/bin/mayapy -B Art/Foundry/Air/Volume.py Saved/OrraMetal/CheckSuspensions Suspensions fine 28
cmp Art/Foundry/Air/Suspensions.json Saved/OrraMetal/CheckSuspensions/fine28/Samples.json
```

Treat a plate as issued only after its source and both registrations match. Retain the physical UUID, dimensions and section type during cooking. For a cutout or an open weave, integrate covered area separately from visible colour and relief. A void has no material colour, roughness or surface slope.

## Spatial coatings

Maya reads the occupied area through both the shader opacity and the registration output. A perforated or torn part remains fully opaque on intact material. The amount of area it covers is separate. Retain the measured layer mask during print and texture filtering. For the two neck studies the spectral layer also needs a separate thickness and area signal. The register carries both plugs. Never fill the whole feather with a constant coat or issue a bare two-map bundle as the complete feather. The full head and neck still require placement and native gameplay checks.
