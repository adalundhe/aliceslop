# Central London shop fronts

A backing, the inscription, the tenant and the current condition of each face have separate identities. The same shop can have a word over the door, an emblem on a bracket and a gilded window. A change of patron or material can reuse an existing wall seat.

## Sources

* [Placards](Boards/Placards.md) describes the 27 Maya 2027 ASCII assemblies, construction, pitch, anchors and stock. Placards.json records the verified solids from a separate reopen. Centimetres, X along the copy, Y up, Z towards the viewer. Preserve the local chart and mounting anchor. A projecting board has two sides.
* [Accounts](Accounts/Accounts.md) records the period sources behind 438 original trade entries in 39 groups. The owners and service windows are fictional. [Tenancy](Accounts/Tenancy.md) resolves the eligible mix for the whole premises before visible parts are chosen.
* [Writing](Writing/Signwriter.md) builds editable outlines from original pen paths, pictorial trade devices and ornaments. [Seating](Seating/Mount.md) measures counter holes, stud lands and return depths. [Long inscriptions](Seating/Metal.md) covers the flat, narrow triangles found in longer copy.
* The [London Museum goldbeater's sign](https://www.londonmuseum.org.uk/collections/v/object-126392/sign-shop-sign/) records wood, iron and gold together on a trade emblem hung in Whitfield Street. [London Shops, Old and New](https://www.victorianlondon.org/publications7/world-33.htm) is an 1857 account with earlier historical examples. These inform the relationship of trades to addresses and the mix of materials. The shapes and occupants here are original to Saint Orra.

## Building a commission

Run from this directory. Python's standard library suffices for planning. Maya work, builds, bulk surveys and captures run through Tools/serial-unreal.py from the project root. Keep preferences and intermediate products in a fresh private job directory.

```python
import frontage as f
import tenancy
requests = (
    f.Address(-601, 1101, 213, "bell", "shop", "fascia", "Fleet Lane", 23, trade="tea"),
    f.Address(-601, 1102, 213, "bell", "shop", "hanging", "Fleet Lane", 23, trade="tea")
)
addresses = tenancy.assign(requests)
conditions = (
    f.Condition(.25,.07,.12,.22,.81,.52,.1),
    f.Condition(.81,.73,.41,.08,.57,.47,.2,"Books")
)
results = [f.design(a,c) for a,c in zip(addresses,conditions)]
tenancy.check(addresses,[r[2] for r in results])
outlines = [f.paint(board,state) for spec,board,state in results]
```

A zone, site and mounting role restrict the trade. A solid or substrate restricts the allowable techniques. Allocate the face in the measured clear field, then measure the actual pen widths, fit complete words, and reserve the shadows and line work inside the field. An unsatisfied commission fails. A decorative stroke is excluded from the physical mount. Raised bodies need real attachment lands. The brass, cast iron, copper and zinc designations describe the commissioned metal. The mounting proof inspects the support geometry independently.

The condition fields describe a bounded authoring snapshot of the actual front or back. They include visible sky, weather side, local drips, repeated handling, nearby smoke, age and repair. The live solver owns water, pressure, accumulated wear and deposits. No authoring sample supplies any of these to gameplay.

## Checks

```sh
python3 -B Boards/check.py Boards/Placards.json
python3 -B Boards/bearing.py Boards/Placards.json
python3 -B Writing/proof.py
python3 -B Accounts/check_accounts.py --boards Boards/patterns.py
python3 -B Accounts/check_tenancy.py .
python3 -B Seating/seat_proof.py Writing Boards
python3 -B Seating/inscription.py .
python3 -B ledger.py --total 4800 --detail 167
```

The last check reports commissions, distinct construction and composition choices, and distinct inscriptions separately. The structural count excludes the customer, address, scale, coat, colour, random seed, distress field and lettering text. Changes in lettering family, layout, actual emblem, border treatment or backing may create a new plan. It is an estimate of the design vocabulary. A full-scale read of every chart and a walk past each rendered front require separate verification.

The physical assets and authoring code in this directory can be evaluated independently of the renderer. Face placement, residency, visible dynamic damage, exposure on either side of a wall, water transfer and interpretation of lettering materials in play require the corresponding native consumers.

## Manufacturing a face

Run from the repository root on the Maya 2027 Mac. Give each order a new output directory. Omitting the order produces the painted tea sign. This writes a standalone Maya workspace with both the source drawings and the cold export. Reopening runs with separate preferences after the original working directory has moved.

```sh
python3 Tools/serial-unreal.py bash Art/Foundry/Signboards/signs.sh /private/tmp/turnell-assembly 4096 1024 Art/Foundry/Signboards/Orders/Turnell.json
python3 -B Art/Foundry/Signboards/path_checks.py /private/tmp/turnell-assembly/assembly
python3 -B Art/Foundry/Signboards/Writing/hand_proof.py
```

The order describes the premises, face, maker, business, construction and earlier occupier. The wooden blanks have separate grain frames. Their joins break both the image and the material relief. Exposed rims, pulled strokes and substrate losses change together. The raised sign has a set of metal meshes and fasteners in addition to the backing. A letter is linked to its own face coat. Iron oxidation, copper-alloy patina and rubbing are distinct from the grain of the board. The streaks below fittings start at the metal. They can cross a join or depart the face. Their accounting is an artist's pigment index. It is provisional and has no physical meaning as a released mass.

[Canadian Conservation Institute, outdoor objects](https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/outdoor-objects.html) illustrates staining from metal components. [USDA Wood Handbook on finishing](https://research.fs.usda.gov/treesearch/62269) covers surface change, finish failure and iron staining. These are mechanism references. They give neither the age of a particular board nor calibrated corrosion rates for the depicted shop.

### Checks on the first assemblies

A moved 4096 × 1024 Turnell assembly reopened with 117 parts including 33 raised letters, 66 letter fixings and two blanks. Its native fit reports 19,558 triangles. The vector removal control and [lettering evidence](Writing/Hand.md) distinguish a physically open seam from a broken outline. The loader checks filenames, physical assignments and the chart evidence on reopening. PNT2 contains the two surface maps and FOL2 carries the separate metal response. SGN2 stores the installed triangles by component in centimetres.

The initial native Metal material study used three isolated views of Tea, Turnell and Clock with controlled light. The shadow side of the raised letters moves between views and the oxidised iron differs from the brass. The painted tea board still has conspicuously uniform scoring in a close view. The gross solid measures include intersecting joins. Removal of hidden overlap, outdoor lighting, gameplay attachment, contact transfer and damage are separate outstanding checks. No isolated image establishes any of those.
