# Liquid transfer sources

Each line in a `.mix` file is a finite mass recipe. The first field selects a registered source, the second its carrier and the third the additional grams per kilogram of the **whole** liquid. The remaining mass belongs to the carrier. The fourth field selects a process. `Compose.py` resolves the authoring keys and emits the UUIDs of the source, its ingredients and its process. A carrier's identity does not establish the properties of the mixture.

The current inventory contains 116 materials from the four Maya books, six registered liquids, two tracked particle materials and twelve authored studies. `Specimens.json` identifies the studies and the exact formulas to which their analogues apply. Cellar foam has its own air phase. The charge describes the material under that foam.

## Reproduce a cook

Run from the repository root with Python 3.9 or later. The first command reviews the art on its own. The second writes two JSON documents into a fresh directory. The third compares that pair byte for byte.

```sh
book=Art/Foundry/Liquids/Transfer
python3 -IB "$book/Cook.py" . --review --audit
stage=$(mktemp -d)
python3 -IB "$book/Cook.py" . "$stage" --audit
python3 -IB "$book/Cook.py" . "$stage" --verify
```

The full cook and verification require the engine's thermodynamic headers and data listed in `Optics.json`. The default root is `OrraMetal/Engine`. Use `--engine /path/to/OrraMetal/Engine` for a separate engine checkout. Each digest must match. The source review exercises the chemistry and optical exclusions without writing runtime files. It cannot certify an engine build.

`fluid_contact_config.json` describes the material charge. `fluid_responses_config.json` describes optical responses to that same charge. Treat them as a pair in the project's material configuration. Running the cook neither installs a new configuration nor changes a saved game's material state.

## What to change

- Edit `Pigment.tsv` and `Affinity.tsv` for the ingredients, their sizes, solvent compatibility, mobility and dry response. A zero particle diameter denotes a continuous or dissolved component. `Deposit.tsv` describes what can settle, build a network, set, lift or detach. `Exposure.tsv` gives the exposed carrier flux and the fraction that may convert to residue.
- Edit `Flow.tsv` for the mixture's initial density, viscosity and surface tension. `Network.tsv` adds shear, yield, setting, recovery and particulate retention for the processes that have those properties. An absent network has no such treatment.
- Edit `Separation.tsv` only where a matrix can hold back particles while a mobile carrier enters a porous receiver. Each row links one source to its own matrix and liquid component. For a registered free phase the viscosity comes from thermodynamics at the actual state. Other viscosities are explicit estimates. A pressure or permeability entered here is an authored calibration candidate. Do not infer both from a stain's radius.
- `Response.tsv` selects a process response. `Optics.json` records per-source optical properties, their limits and evidence. A body transmission at a known path must agree with the fresh absorption coefficient. Missing dispersion or dry data stay absent. A changed composition invalidates the previous optical registration.
- `Drops.json` binds particle materials to `Matter` and `ParticleOptics`. Oil carries its existing extinction law through contact. Blood retains a cellular component and an optical process. The configurable venous fraction in `Environment.json` is an artistic assumption for appearance, independent of the donor's physiological state.

The cook converts grams per kilogram to mass fractions, micrometres to metres, millipascal seconds to pascal seconds, millinewtons per metre to newtons per metre, and milligrams per square metre per second to kilograms per square metre per second. Colours in the source palette use sRGB. Cooked palette values are linear. Rates with explicit hour units keep those units.

## Limits

See [Sources.json](Sources.json) for the transfer studies and the notes in [Optics.json](Optics.json) for optical references. The historical recipes and numerical rates are design choices. Visible age depends on the receiver and exposure. The optional optical clauses, carrier release, backing transfer and film motion all require a consumer in the running game. A valid recipe alone demonstrates none of them.
