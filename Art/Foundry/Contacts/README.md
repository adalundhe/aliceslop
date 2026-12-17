# Contact with a placed surface

`Cook.py` reads the Maya catalogue and the Fabric and Matter resources. It resolves the art keys to UUIDs and emits `surface_affinities_config.json` for the game configuration `Materials/SurfaceAffinities`. Run in a fresh output directory from the project root.

```sh
out=$(mktemp -d)
python3 -IB Art/Foundry/Contacts/Cook.py . "$out" --audit
python3 -IB Art/Foundry/Contacts/Cook.py . "$out" --verify
```

The audit challenges a copy in memory. It also reverses every table to check that order has no physical meaning. The verifier recooks against the current graph and compares bytes. Rebuild when a source scene, registration, material or support changes. A successful cook cannot establish runtime residency, drop acceptance or visual quality.

## Reading a placement

* `Install.tsv` has one entry per surface-height record in Stonework, Mercery, Trades and Condensates. Keep the key, book, UUID, construction, visible feature and backing together. The cooked entry carries the hashes of both scene and registration. A change to either invalidates the previous match.
* `Entry.tsv` defines the surface condition, the comparison class for the engine, its contact parent and the kind of material exposed. The condition describes the face that the fluid sees. For instance, the parent can be Iron while the face is tin. The parent cannot identify a particular sheet, coating or fracture.
* `Seats.tsv` identifies the lower stock for a formed facing, an exposed part of a pattern or an attached film. `Backings.tsv` constrains which lower material conditions can receive that finish. Use the actual registered seat and the independent placed ID of each layer. A dash in the back column of a formed facing reserves an unissued core, with the required kind in the state column. Keep that placement unavailable.
* `Fabric.tsv` keeps physical stocks independent of the prints above. Composite courses name the stock exposed between the coated regions. Preserve face orientation and the finite area of each. `Body.tsv` supplies comparisons for explicitly permitted unprinted pieces and differentiates cut ends from side grain. This permission supplies no pore volume.
* `Wetting.tsv` contains advancing/receding angles in degrees for ten non-water contact families. `Entry.tsv` carries separate water intervals or a single `@stock` comparison. Waters on physical Fabric use the owning stock data. Zero is a specified value. Missing evidence remains separate.

An intact `body` is a deliberately closed control. A `mantle` is closed only on the installed part of a matching body, and the rest of the exposed area belongs to the lower stock. A `piece` describes an isolated part of a patterned surface. A `survey` requires more evidence before uptake can be calculated. Neither a pattern nor a print with unknown passage justifies treating the full face as sealed or granting absorption. Do not infer wall thickness from texture relief. No amount, orientation, support thickness, backing aperture or water charge comes from this book.

The first set has 32 physical stocks and 485 additional faces. Of the latter, 46 are intact controls, 24 are facings, 16 are individual pieces and 399 require survey. Eleven facings have assigned cores. Thirteen await cores. Four patterned openings and eight attached films have specified lower stocks. Even a specified lower stock needs fitted geometry and independently verified access to be a receiver.

## Evidence and overrides

The 27 interval rows are **art direction estimates**. Several conditions share one comparison. Preserve its UUID when using it for a different stock. For example, red oxide primer currently uses a cast iron reference for water and a mild steel comparison for other liquids. Neither is an assay of cured primer. Keep reference, design and pair-specific values distinguishable. A fluid recipe owns its carrier, composition, process and contact family in [the liquid source book](../Liquids/Transfer/README.md).

For a measured pair use the game configuration override for `Materials/SurfaceAffinities`. Supply a `conditions` array with entries containing `material` (the placed stock UUID), `liquid` (the formulation UUID) and `degrees` (advancing, receding). Keep the measurement conditions and evidence with the authored override. Resolve the specific pair before using its family interval. Duplicate pairs and reversed intervals are errors. Do not alter process viscosity, climate or the independent solid merely to tune an angle.

The following comparisons inform the design. None supplies a universal set of constants.

* [Metal surfaces before and after painting](https://pmc.ncbi.nlm.nih.gov/articles/PMC8912038/) distinguishes the advancing and receding water response of several coated and uncoated substrates. It motivates retaining the lower stock even when the upper finish is continuous. The tested lacquers differ from the game's historical recipes.
* [Water wetting of copper and steel](https://www.mdpi.com/2076-3417/12/23/12155) reports opposite changes with roughness under its experimental conditions. A dry optical roughness value cannot determine a pair of contact angles.
* [Wetting of metals by oil](https://www.mdpi.com/2075-4701/15/1/23) motivates keeping oil separate from the water interval. The specific metal and lubricant preparation matters.
* [Moisture dynamics of weathered wood](https://bioresources.cnr.ncsu.edu/resources/influence-of-artificial-and-natural-weathering-on-the-moisture-dynamic-of-wood/) distinguishes ageing and uptake from the initial appearance of a drop. Drying, loss of finish and grain direction need separate observations.
* [Simulation of textile stains](https://graphics.cs.yale.edu/sites/default/files/08356670.pdf) distinguishes the liquid front from pigment held by the fibres and shows the role of yarn direction. The wetting table alone cannot predict a tide mark or penetration to a backing.
