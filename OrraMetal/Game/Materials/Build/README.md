# Cook Maya materials in Saint Orra

Use an arm64 Mac with Maya 2027 and Arnold. From the project root, choose a fresh output folder under `Saved`. The native foundry registers its nodes with `OrraDagEngine` using the same project registry as the game. Each command runs under the common machine lock.

```sh
Tools/orra lock --class exclusive --backend flock --lock "$PWD/AliceSlop/Saved/UnrealJob.lock" -- make -f OrraMetal/Makefile -f OrraMetal/Game/Materials/Build/Cook.mk foundry FOUNDRY_OUT=Saved/OrraMetal/Materials
Tools/orra lock --class exclusive --backend flock --lock "$PWD/AliceSlop/Saved/UnrealJob.lock" -- bash Art/Foundry/Press/check.sh
```

The first command builds `OrraFoundry`, registers the dependencies and produces a verified inventory. Running it again tests reuse. The second command checks the stock reader, damage to encoded data, units and surface response. The press accepts optional PNT2 paths for a full master check. The graph takes the material collection, the two liquid books, their registered contact surfaces, the installed stock identities and the approved construction schedules as inputs. Its Maya pass reads the linear colour and material outputs together. Separate coverage and scatter plugs remain independent. The sampler binds to a temporary shading group during standalone evaluation.

## Select exactly what is needed

The project configuration is [Materials/Foundry](../../Config/Materials/foundry_config.json). The default nine charts exercise glass, metal, red oxide primer, soot and growth at 2048 square. They are a selection. A default release does not include all the art. A request for an unregistered graph, a missing side of a signed weave, a missing source or a damaged receipt fails.

For a different selection, create a directory such as `Saved/Look` and put the following in `Saved/Look/Game/Config/Materials/foundry_config.json`. This example requests the two faces of a single fungus on its registered support plus a moss.

```json
{
  "charts": ["Fruiting:EarConcha", "Fruiting:EarTomentum", "Margin:GreyGrimmia"],
  "charts_per_session": 2,
  "print_side": 2048
}
```

```sh
ORRA_CONFIG_OVERRIDES="$PWD/Saved/Look${ORRA_CONFIG_OVERRIDES:+:$ORRA_CONFIG_OVERRIDES}" \
  Tools/orra lock --class exclusive --backend flock --lock "$PWD/AliceSlop/Saved/UnrealJob.lock" -- make -f OrraMetal/Makefile -f OrraMetal/Game/Materials/Build/Cook.mk foundry FOUNDRY_OUT=Saved/Look/Cook
```

Use `"charts": []` for a catalogue and contact cook without rendering new charts. Keep each book's requests together to share the cost of opening a graph. Use a smaller `charts_per_session` for complex graphs. The engine reads the step timeout from its Build/OrraDag configuration. Use the normal override order for a specific machine. The data accepts 2048, 4096 and 8192 for ordinary masters. A signed appointment additionally requires the exact registered dimensions, scene, sampler and physical guide receipt. The separate weaving archive is local under `Saved/Foundry/Weaving`. The approval table does not replace those inputs.

## Check the issue

Read `Foundry/Foundry.tsv` as SHA-256, size in bytes and path relative to `Foundry`. Install only the items in that inventory. Files left from an earlier selection are outside the issue.

| File | Meaning |
|---|---|
| `Collection.stk` and `Collection.json` | Stable stock UUIDs, physical chart dimensions and checked references to the source scenes. |
| `Sections.ocn` | OCN1 ordered layers. The first layer is the support side. The last is the viewed side. A repeated material has a distinct occurrence. |
| `Biotic.bin` | Location and support constraints for registered organisms, damage and contact studies. |
| `Game/Config/Materials/*.json` | Components, formulation responses and surface affinity references. A survey grants no pore volume. |
| `Stock/<side>/<uuid>/Chart.orck` and `Prints/<side>/<book>/<key>.stamp` | Verified native mips and the matching Maya sample record. Optical thickness and relief have different units and uses. |

Read construction records with `orra::construction::Catalogue::read` against the matching installed stock and the issued packet digest. A key describes a proposed construction. A change of seed, dye, view, grain direction or location does not create another stack. Distinct construction counts may include different cuts or finish details that share one sequence of stock UUIDs. No specification can create a physical placement, opening, gauge, hazard, visible deformation or liquid transfer by itself. Those require the actual owner, local construction and history. A clean cook verifies the products. Review live and recorded pixels separately.
