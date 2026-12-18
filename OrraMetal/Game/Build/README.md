# Saint Orra district bake and content cook

Run the native tools from the checkout root. The input is a newline-delimited list of project-relative files. The example cooks the palm and impact settings with two city parcels. Replace the inventory with the product's complete file list to cook a different payload. An inventory containing only settings and an atlas has no playable executable.

## Build and install a fresh payload

```sh
Tools/orra lock --backend flock --class exclusive -- /bin/bash -eu <<'RUN'
make -f OrraMetal/Makefile -f OrraMetal/Game/Build/Package.mk \
  Saved/OrraMetal/SaintOrraPack Saved/OrraMetal/BakeDistricts
mkdir -p Saved/Reviews Saved/OrraDag/SaintOrra/South
mkdir Saved/Reviews/South
printf '%s\n' \
  OrraMetal/Game/Config/Characters/Garments/palmar_drive_config.json \
  OrraMetal/Game/Config/Combat/hit_motion_config.json > Saved/Reviews/South/Inventory
Saved/OrraMetal/SaintOrraPack Saved/Reviews/South/Inventory \
  Saved/OrraDag/SaintOrra/South Saved/Reviews/South/City 0 0 10000 2500
RUN
```

Use a new review directory for each install. Reuse the same cache to exercise warm builds. Each coordinate pair is a signed X and Y in centimetres. The game snaps to a 2,500 cm half-block grid. Two requested sites on the same snapped parcel fail the bake. Each cache miss runs the project baker against a fresh file. Only a completed, reopened atlas replaces the prior output.

OrraDag tracks the baker, lighting inputs and ordered coordinates. The cook depends on the atlas, packing tool, inventory and listed content. It keeps full hashes and original names for aliases. The version tag in `Saved/Reviews/South/Version.txt` ties the archive, inventory and atlas to stored blobs. The installer restores from `Saved/OrraDag/SaintOrra/Releases/<tag>` and checks every decoded entry by length and SHA-256. Keep the version tag with the output.

## Publish and verify the three artifacts

```sh
Tools/orra lock --backend flock --class exclusive -- /bin/bash -eu <<'RUN'
tag=$(cat Saved/Reviews/South/Version.txt)
src="Saved/OrraDag/SaintOrra/Releases/$tag"
Tools/orra package publish --dir Saved/Reviews/South/Output \
  --staging Saved/Reviews/South/Staging --package-id SaintOrra.DistrictStudy \
  --version-label "$tag" --artifact "Cooked/Content.orrapak=$src/Content.orrapak" \
  --artifact "Cooked/Content.tsv=$src/Content.tsv" \
  --artifact "Cooked/Districts.orb=$src/Districts.orb" --json
Tools/orra package verify --dir Saved/Reviews/South/Output --json
for f in Content.orrapak Content.tsv Districts.orb; do
  cmp "$src/$f" "Saved/Reviews/South/Output/Cooked/$f"
done
RUN
```

Keep the cook's `Content.tsv` under `Cooked`. The native publisher reserves the top-level name for its own manifest. For game releases, also check executable permissions, launch with the expected atlas, record the build and override provenance, and verify actual presentation and replay separately.

## Run the installed game

A playable payload also needs the executable, shaders, data and build record. Stage `Play.command` and `Play Baked.command` at the installation root and retain execute permission on `Saved/OrraMetal/SaintOrra`. The first line of `Saved/OrraMetal/Build.id` must contain the corresponding 64-character lowercase build digest. Run `bash "Play Baked.command"` inside the installation to use hybrid lighting and the restored atlas. The startup log names each baked district.

For a standalone install include executable copies of `Tools/orra` and `Saved/OrraMetal/orra`, the engine CLI settings and the game's sparse CLI override. Inside a checkout's `Saved` directory the launcher uses that checkout's CLI. Both routes enter the native exclusive job slot and run the installed executable from the installation directory. Preserve the complete contents of the application and its project config roots on an independent machine.
