# The stone yard

Five editable Maya 2027 benches supply 152 architectural and ground surfaces for native Saint Orra. The 127 named survey terms keep their original Unicode spelling in `source`. A leading `+` in the work sheets marks a further 25 constructions. For those additions `source` is empty. Each bench holds physical-size UV specimens with separate assigned Arnold Standard Surfaces. The same connected plugs feed the material and export.

| Bench | Survey | Added | What to inspect |
|---|---:|---:|---|
| [Quarry](Quarry.yard) | 20 | 5 | Fossil moulds and ooids, cut shell walls, laminae, crushed faces, drafting and chisel work |
| [Binder](Binder.yard) | 17 | 5 | Different coarse and finish coats, hair, hessian, thrown grit, pressed profiles, trowel ends and lime fillets |
| [Kiln](Kiln.yard) | 23 | 5 | Rubbed, fired and moulded clay, inlaid colour, stipple beneath glaze, rolled lips, flutes and explicitly crackled glaze |
| [Joiner](Joiner.yard) | 32 | 5 | Unequal seasons, radial flecks, vessel chains, softwood, bores, carbonisation, staves, seams and several composite sections |
| [Ground](Ground.yard) | 35 | 5 | Sorted sediments, pressed and sheared earth, torn plant fibres, isolated mineral blooms and tide deposits |

## Rebuild or reopen

Use the project serial slot and a fresh Maya 2027 preferences directory. Keep authoring files and work in separate locations. Run from Stonework with the sibling Courses folder available. For a detached staging directory, set `ORRA_COURSES` to the absolute path of `Art/Foundry/Courses`. That module supplies the Maya standalone session, graph helpers and shading network sampling. No other Foundry Python module is needed. The checks below are for the coordinator.

```bash
python3 -B plan.py
"$MAYAPY" -B yard.py "$work" model
"$MAYAPY" -B pack.py "$work" "$first"
python3 -B check.py "$first" "$work"
"$MAYAPY" -B yard.py "$work" open
"$MAYAPY" -B pack.py "$work" "$second"
python3 -B check.py "$second" "$work"
for book in Quarry Binder Kiln Joiner Ground
do
    cmp "$first/$book.orra" "$second/$book.orra"
    cmp "$first/$book.json" "$second/$book.json"
done
```

Use `model` only in a fresh work directory. To preserve edited scenes, copy their five .ma files to a fresh work directory and start at `open`. Both modes open serialized scenes before extraction. The last check in each book removes a connected height link in memory, requires rejection, checks the last unaffected specimen and discards the unsaved mutation. The packer expects full shelves. An optional `--pilot` after the action selects two specimens per trade for isolated diagnosis in another folder. Specify book names after the action for a subset.

Keep the five .ma scenes from the work directory with their final .json and .orra companions from the pack directory. Keep temporary .npz files outside the source tree. Use `python3 -B check.py` to validate a colocated delivery. `plan.py` checks names, weights, repeat counts and ramp positions without Maya. It cannot evaluate material output. `check.py` verifies serialized assignments and channel links, sheet contents, physical dimensions, bindings, digests, CRCs, opacity, signal range and duplicate payloads. Its controls include a re-sealed byte mutation, profile substitution, truncation, row reversal and removed bump link.

## Reading a card

The ten fields on a .yard line specify the name, process key, composition, finish, visible structure, three dimensions, three feature scales, roughness bounds, four pigment swatches and operation. Width and height are centimetres. Relief and the three scales are millimetres. Scales describe intended pitch, inclusion or season size and fine working texture. They are rounded to features that fit the repeat. They need no connection to a global update. Changing these input values means rebuilding the bench. The graphs and ramps in the saved Maya scene can be edited directly after authoring. Keep the sheet, maker field, identity, chart dimensions, depth, output taps and assignments in agreement.

Map U along the grain of elongated timber, along the seam of a deck, across a course of masonry and along a current. On a wet retaining wall keep V up. Each repeat is one working face. Fit arrises to actual cut units, a caulked chart to two boards and the backing scrim to the rear of a panel. Keep fire damage, broken wood, residues, biological mats, salt, detached paper and flaking layers as distinct conditional stock. The engine owner selects where material occurs. No pressure prints, age, global wet film, lights, actor data or time evolution are added here.

## Surface and transfer

For a card `key`, let `n = 'Stone' + key`. The primary outputs are `n + 'Pigment.outColor'` in linear RGB and `n + 'Reading.output'` for height, roughness and coverage. Depth in centimetres is `n + 'Strike.bumpDepth'`. The material carries `widthCm` and `heightCm`. Read the actual `n + 'BenchShape'` and `n + 'SG'` on reopening. In a Maya standalone job that imports yard, its `verify` accepts the input card from stocks.cards and returns the registered Maya descriptors. Use the exact same plugs for larger samples. The signal comes from procedural surfaces without any source bitmap or fixed UV raster.

The BLT1 print is a **128 × 128 catalogue thumbnail**. The 24-byte table header and 40-byte entry metadata use the Weaving kind 1 convention. UUIDv5 uses namespace `1af54d86-7fe2-491b-aeb9-19977e38e592` and the string `BOOK/KEY`. The first linear byte plane is colour and height, the second is encoded normal XY, roughness and opaque coverage. The normal derives from the physical height gradient. Height is dimensionless until multiplied by the registered depth. Relief is a bump field. Broad, deep joints and chamfers still need physical backing geometry at grazing angles. BLT1 carries neither Arnold coat nor anisotropy separately. All samples are opaque stock or deposits over a carrier. Layer coverage in play belongs to the receiver.

The full-detail authoring networks include close grain gates and cut marks. For a 31 × 13 cm oak example, 128 samples cover about 2.42 × 1.02 mm each, compared with 0.151 × 0.0635 mm at 2048. For a 64 × 30.4 cm deck, even the 2048 pitch is 0.313 × 0.148 mm. Source marks below a pixel cannot all be recovered by the downstream sampler. Judge both crops and repeats at native resolution in particular for mirror symmetry, visible grain repetition, cast shells, joints and glaze seams. Procedural dimensions, colours and optical values are art direction. [Source and calibration notes](Evidence.md) distinguish measured information and constraints.
