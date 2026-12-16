# Sign boards and fixings

## Reading the bench

Use Maya 2027 and Arnold under the shared serial job. A standard run writes a single editable Placards.ma and two independent reads of the same source. Run from the directory containing this file. Supply a fresh work directory in D.

```sh
"$MAYAPY" -B model.py "$D" model
"$MAYAPY" -B model.py "$D" open
cmp "$D/model.json" "$D/open.json"
python3 -B check.py
python3 -B check.py "$D/open.json"
python3 -B bearing.py "$D/open.json"
```

Append the same sequence of keys to both Maya commands for a small study. The alternative `--batch FILE` accepts a JSON list such as `[{"key":"TeaBoard","seed":42,"id":"PortTea","width":104,"height":50}]`. Dimensions are centimetres. The batch permits many sign stories to share one construction. Each identifier must be unique. Assign stable seeds from the parcel and shop registry. There is no camera state, per-frame work or entity lifecycle in this library.

| Layout | Default cm | Supporting work |
| --- | --- | --- |
| fascia | 290 × 48 | Cornice and staff bead, Italianate console with turned paterae, beaded receiving rail or hollow with a folded cap |
| hanging | 104 × 50 | Double-faced joined deal or pine in folded iron, eye and bail, tie and heel plate |
| panel | 110 × 72 | Ledges, raised returns, relieved slate, folded enamel or cast iron |
| window | 82 × 70 | Clipped or puttied glass, curved head with rebate |
| door | 35 × 22 | Pressed brass shield, oval glazed ceramic, iron or incised slate |
| yard | 185 × 88 | Weathered head, iron cramp, lugged casting or dressed freestone |
| label | 16 × 8 | Pasted rag paper, clipped corner straw paper, enamel or ceramic tag |

Call `placard.select(layout,medium,quality,seed)` to select a compatible carrier. `placard.make(key,seed,width=None,height=None)` gives the construction in writing coordinates. Use `patterns.SITES` for the size ranges. Dimensions recorded here describe the writing stock. The complete projecting volume is in bounds. Width and height do not include outlying ironwork. The asymmetric grip, cap, joint geometry and stock should be chosen before fitting copy. These 27 patterns are reusable supports. Distinct trades, copy, alphabet, pressing and setting belong to the other sign workflows.

The origin is the centre of the writing face, X right, Y up and Z toward the viewer. For a projecting sign the supporting wall faces +X at the negative X end. A flush plate's wall faces +Z. The three window carriers require actual apertures and must replace or occupy a real glazing position. Never superimpose a transmitting front on a solid wall and describe the resulting opaque backing as glass. The reverse of a hanging sign is at Z equal to negative depth. Mirror its X coordinate before reading text.

Maya groups are Board_ followed by the instance ID. Read the JSON strings orraBoard, orraKey, orraSeed, orraOrientation and orraMount. Children carry orraPart with role, component, shader and finish. Each writing surface also has an orraChart. Its bounds, axis, stock cut, seed, first edge centre lines, cuts, pegs, nailHoles and patches are independent of text. Nail hole and patch arrays are empty on clean stock. Retain the pre-existing registration basis when authoring specific losses. The base Maya stocks preserve the mapped cut, wearing metal and pre-lettering oil paint. The letters and final weather history are composed by the sign writer.

Use `model.recover()` after reopening to verify actual assigned faces, vertex and index correspondence, UV assignment counts, material tags and chart registration. The JSON order matches the original part list. The bench translates complete groups for presentation. Physical geometry remains in sign-local space. A model changed by hand needs its source registration and validation updated before publication. Edited registrations are rejected. Dry authoring validates mesh returns. The reopened path also deliberately detaches a real material link in memory, requires failure and discards that trial.

## Transfer and water

`bearing.encode(plate,line,pts,reverse=False)` emits the SIGN3 stock and contact block. It reads the planar face edge from the actual mesh. This catches torn lips and joint easing that the nominal blank envelope misses. The closed splines remain separate solids. Do not use a simple fan to fill a dovetail profile. Write against the area in clear, not the whole outline. The check clips all raised polygons against every side of the reserve on both reading planes. Preserve the original surface coordinates on unlettered returns.

`bearing.register(plate)` supplies charts, contacts, fittings and water. Fasteners record the actual exposed head material, dimensions and owning solids. Only exposed iron receives the ferrous soil trail. Code 1 is ferrous, 2 nonferrous and 0 a nonmetal or empty bed. Chart coordinates describe the reading side. Hardware and runoff always remain in the original mount basis. Do not generate rust from every legacy item called a peg. The tea specimen has six through pins. Their visible radii are approximately 5.2 mm in front and 4.4 mm behind.

The solid surfaces of the lead weather tables are the only explicitly directed catches here. Each hood reports the top, span, uphill, lip, contributing face and gross horizontal plan area. Nominal areas before external shelter are 0.35266 m² on CountingHouse, 0.37794 on Italianate, 0.36901 on Arcade and 0.18607 on Depot. The 9.3 mm rise and the 15.3 mm downward return are authored. A local signed placement must rotate the upper surface and actual spill line, subtract existing overhead shelter once and register a unique parcel-scoped outlet only for the remainder. Existing City catchments require a horizontal spill edge and positive uphill in world Z. A hood under a deeper blind may have no direct vertical catch. A drip is a separate responsibility from the wall's weather response.

On TeaBoard, the 22.4 mm arm is centred over the 27 mm boards. Nominal depth still visible at the upper edge is 2.3 mm per side before the adjacent hanging eyes, straps and bracket. Stacked surfaces cannot each receive the same rain. Flat irons have no authored downhill discharge. Use the head and carrier boxes to identify candidate receivers and actual faces to resolve occlusion. The boxes are unsuitable for collision or runoff volume. Wind exposure of the reader's face, damp streaks below the holder and wet seams depend on actual placement, local weather and the state of the receiving object. No shelter, liquid flux, lighting, world collision or weather code is changed by these scripts.

## Historical evidence and limits

* [Work, 12 October 1889, p. 467](https://toolsforworkingwood.com/blogimg/work/WM-V001-N030-KKHIZ9514788FRA30.pdf#page=3) describes seasoned wide stock, careful treatment of knots, planed joints, dovetailed tongues and ledges spaced at most 30 inches apart. This is indexed page text. The original plate could not be viewed. Rear ledges use at most 740 mm. The first tea support preserves the earlier trial's 27 mm depth with a double-sided iron saddle instead of a back ledge. It is thinner than the manual's 38.1–50.8 mm recommendation. The joined ledged fronts use 38–47 mm. No dimensional load rating is implied.
* [London Museum, NN9124](https://www.londonmuseum.org.uk/collections/v/object-67484/sign-shop-sign/) records a 1300 × 560 × 45 mm wood and glass grocery sign over a London branch of the chain founded in 1883. Production date is unspecified. This informs the use of plate glass and trade scale. The game example has its own orientation and backing. [The Whitfield Street goldbeater](https://www.londonmuseum.org.uk/collections/v/object-126392/sign-shop-sign/) records a 780 × 630 × 420 mm gilded wood and iron sign weighing 11.5 kg, late eighteenth century and taken down in 1914. [The St Paul's Churchyard tavern](https://www.londonmuseum.org.uk/collections/v/object-126390/the-goose-and-gridiron/) records a 12 kg wood and iron object 672 × 455 × 305 mm. Their years and survival support a few older hanging fittings among later wall work. Neither gives engineering dimensions for the newly drawn bracket.
* The [Historic England shopfront survey](https://historicengland.org.uk/education/training-skills/training/webinars/recordings/webinar-on-talking-shop-an-introduction-to-historic-shopfronts) describes the changing prominence of fascia, console, cornice and glass, and the different places where copy was displayed. This informs the separation between the compact rail, deep fascia and rebated pane. [London Museum 74.141/4](https://www.londonmuseum.org.uk/collections/v/object-66782/sign-advertisement-sign/) records a metal and enamel advertisement 762 × 560 mm, dated 1880–1915. The [Science Museum Group railway notice](https://collection.sciencemuseumgroup.org.uk/objects/co208910/london-north-western-railway-gate-sign) is 460 × 460 mm. These are catalogue observations. The yard assembly is deliberately broader for long warning text.
* I inspected the team's earlier Tea100 Maya sample directly. Its rectangular green field had no separate boards, thickness or fixing registration, and a broad wavy pattern ran through the letter faces. The new stock separates arm, strap, collar, linked eyes, fasteners, planks and cut edges before lettering. It introduces no reproduction of historic shop logos, image textures or fonts.

## Verification and gaps

The coordinator's first Boards102A clean Maya 2027 read reported 27 assemblies and a rejected detached stock. I inspected open.json. It contains 445 closed solids, 13,684 vertices, 18,911 polygons and 25,740 triangles after polygon subdivision. The initial default tea board contains 31 parts and 2,388 triangles. Counts are source complexity only. There is no measured in-game presentation or frame cost here. A first vertex-only control missed three short diagonal intrusions from raised trim. Polygon clipping reduced the reserves on Escutcheon, Slab and Pottery by approximately 0.65–1.09 mm at their default sizes. The three uncorrected fields now fail the test. The first scene predates that metadata correction. Regenerate before publishing.

Fasteners penetrate their bearing stock. The indexed heads, straps and planks are individual solids with insertion allowances. The wood is not boolean-drilled around every hidden shank. Bodies are rigid. Hinge response, structural calculations and wind swing are outside this bench. Colour, finish, age and dimensions beyond the named records are authored design choices. The registry does not place any sign in the city or claim visibility, corrosion realism or 4K performance.
