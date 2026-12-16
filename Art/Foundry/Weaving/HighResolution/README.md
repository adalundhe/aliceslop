# Printing registered textiles in Maya 2027

Use this source on Apple Silicon from a Saint Orra checkout. Each stock request reopens the authored Maya book, reads the sett, yarn properties, colour ramp and lift plan, constructs editable cubic guides and prints the loft in the Maya process. The seven books contain 230 registered substrates. Each of the seven worked pieces has issued, sheltered and exposed states. [Register.csv](Register.csv) identifies their physical sizes, UUIDs, book and key.

## Print one selection

Run from the checkout root with the project coordinator's job reservation. Use a fresh output folder for a revised sampler. Keep Maya, MtoA, XGen, the SDK and the Apple command-line tools installed. Set MAYA_LOCATION for a nondefault installation.

```sh
P="$PWD/Art/Foundry/Weaving/HighResolution"
D="$PWD/Saved/OrraMetal/Environment/Weaving/Trial01"
python3 -B "$P/preflight.py" "$PWD" --host
python3 -B Tools/serial-unreal.py bash "$P/pilot.sh" "$PWD" "$D" stock 2048 Wool:Tweed Linen:PlainFlaxLinen Silk:MourningCrape
```

A reservation covers up to three unfinished charts with a soft 25-second row budget. Startup, a cold plug-in build, writing and checking can extend this. Read the session Print.log. A pause or batch marker means resume with the same command. Only a complete marker covers the requested selection. To check those exact results, run

```sh
python3 -B "$P/preflight.py" "$PWD" --proof "$D" \
  --expect stock2048/Wool/Tweed --expect stock2048/Linen/PlainFlaxLinen \
  --expect stock2048/Silk/MourningCrape
python3 -B "$P/Witness.py" "$PWD" "$D"
```

Keep the build and binary manifests, plug-in, reopened Maya drawings, checkpoints, print files, receipts and session logs together. The optional preflight argument `--stockroom /path/to/Stock.json` checks the stock directory against all textile registrations. Source.sha256 covers these sources. Inputs.sha256 pins the project dependencies. Review and regenerate them deliberately when changing an input, then run the checks on fresh output.

| Additional selection | Detail to inspect |
|---|---|
| `stock 2048 Wool:WorstedSerge Silk:SilkSatin Lace:BobbinLace` | Twill contrast, glossy floats and true open coverage |
| `stock 4096 Cotton:BroderieAnglaise` | Cut ground and stitch return at each hole |
| `face 2048 Passage FuneralDrape GlassVeil` | Local nap disturbance, gathered return and folded transparent layer |
| `face 2048 Valance Counterpane PorterCover` | Lost trim, lapped linen and interrupted wax |
| `face 2048 Colliery` | Open pull and material in its trough |

Use `issued` and `shelter` instead of `face` for matched condition controls. Ages, handling and repairs are authored service histories. Gameplay weather and storage stay with the simulation. All selections support 2048 and 4096. To exercise resumption use WEAVER_ROW_CAP=32 for one reserved job, unset it and resume. Use a second directory with WEAVER_WORKERS=1 as an uninterrupted control. Compare decoded output with check.py or check_panels.py and their --compare option.

## Use and limits

A stock is periodic over its registered physical extent. A worked piece has its own UUID and singlePanelClamp addressing. Place it once at its measured dimensions. Align warp with the positive V axis and picks with U on the uncut cloth. Preserve orientation across a fold and resolve the back by its own normal. Keep the underlying stock in registration beyond a service patch. PNT2 supplies straight sRGB, height MSB and LSB over the chart span in cm, linear roughness and geometric coverage. There is no separate tangent channel. Deep folds, projecting threads and hanging edges require real geometry.

Review the first and last repeat in both directions at matching sizes, then check in motion under raking and shaded light in the production renderer. Watch for flat basket-like crape, repeat seams, broad colour patches over unrelated fibres, bright pinholes and lost fringe. Passing the source and receipt checks establishes neither final appearance nor live residency. This source adds authoring capability only. Keep the supplied [license](LICENSE) with it.
