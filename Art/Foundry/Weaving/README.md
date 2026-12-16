# The weaving room

Each loom sheet sets the construction, thread scale, colour, finish and nominal nap.
The Maya scene holds the editable ramps for warp, filling, interlacing, nap, openwork
and finish. Each specimen has its own Arnold surface, assigned mesh and reading nodes.
The dye and finish choices are original. The thread and mass settings are provisional.
The terms describe intended constructions. They are not mill records.

The contact chart spans 128 by 128 samples. For ropes and lace it represents the
visible surface of the work. It is not a solid rope mesh or a structural model of
each knot. For felt the nominal counts are a surface sampling scale, not a woven
draft. A different colour or seed does not produce a new registered identity.

## Reopen a collection

Reserve the shared job slot. Use Maya 2027 with MtoA and a private output folder.
Copy the chosen .ma file there, then run the commands below from this folder.
Use a separate Maya preferences folder. The build does not need a renderer licence.

```bash
"$MAYAPY" -B loom.py "$destination" open 128 Wool.loom
"$MAYAPY" -B roll.py "$destination" "$destination/packs" 1 Wool
cmp "$destination/packs/Wool.orra" Wool.orra
python3 -B check.py
```

Use `model` in place of `open` to reconstruct the bench in a new folder. Keep any
later artist edits in the actual .ma files. Regeneration from the sheets rebuilds
only their starting construction. A failed graph, tag or mesh check is an error.

BLT1 packs have a 24 byte header, a per-article registration in 40 bytes,
then the colour and height plane and the normal XY, roughness and opacity plane.
The companion metadata preserves physical chart size, depth and identity.
Shade in linear RGB. Use the yarn orientation of the actual face.

## Evidence and limits

* The [V&A textiles account](https://www.vam.ac.uk/articles/willam-morris-textiles) illustrates differences between woven, printed and pile goods.
* A [London Museum silk shawl](https://www.londonmuseum.org.uk/collections/v/object-82747/shawl/) illustrates figured silk associated with Spitalfields.
* [Cassell’s Household Guide](https://victorianlondon.org/cassells/cassells-10.htm) gives domestic examples. [London Labour](https://victorianlondon.org/publications/mayhew1-1.htm) gives the street setting.
* A [Rylands and Sons specimen](https://collection.sciencemuseumgroup.org.uk/objects/co8591351/rylands-and-sons-fabric-sample) informs the raised cotton family.
* [Woven fabric moisture transport](https://www.mdpi.com/1996-1944/15/18/6489) and [wicking and evaporation](https://www.mdpi.com/2073-4360/12/2/422) are modern comparison studies. Do not transfer their test results to every finished cloth.

The manufactured goods do not alter Nell's clothing or movement. Their shelf labels
are separate from the previous thirty-two architectural material UUIDs.

