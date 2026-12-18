# Saint Orra package on macOS

From the checkout root, choose a fresh folder under `Saved`. District arguments are signed X and Y coordinates in centimetres. These two cover the openings of the South and Kerb routes.

```sh
python3 -B OrraMetal/Game/Build/Package.py Saved/Reviews/City --district 0 0 --district 10000 2500
```

The entry point holds the shared project lock, runs the existing checked game and Metal build, records its version 2 receipt and links the game packaging tool. It uses the project registry and the engine's OrraDag settings. Session configuration remains external to the installation.

* **District lighting.** The bake node calls `BakeDistricts` on actual city parcels. The game snaps to a 2,500 cm half-block grid. The publisher rejects repeated sites and reads the atlas back. Each miss writes to a new temporary file before publication. The solver keeps its own guard districts, source signatures and units.
* **Content.** The cook node reads the bake result, recording asset inventory, configuration trees, presets, sparse project overrides, game binary, Metal library, receipt, launchers and verification tools. It packs original bytes through OrraDag. A table maps each relative name to a full SHA-256 and size. An identical payload has one entry, even when it has several names. The native reader verifies the stored checksums, decodes every entry and compares all bytes by length and SHA-256 before the installer publishes the directory.
* **Output.** OrraDag tags the inventory, archive and lighting atlas together, pins their blobs in its content store and restores them under `Saved/OrraDag/SaintOrra/Releases/<version>`. A change to any of those three files creates a different tag. `Release.json` records the game build, requested sites, tag, artifact directory relative to the build checkout, sizes through the inventory and artifact hashes. The game opens the restored files at its usual paths. Keep the whole install together with writable space for receipts and recordings.

Use `Play.command` for ordinary game settings. `Play Baked.command` enables hybrid lighting and selects the installed atlas. Look for the exact `Baked district` coordinate in the log. Unlisted districts can still solve at stream time. The standard launcher accepts an explicit session override, a different named atlas or dynamic lighting. Both launchers use the same installed game and shaders.

## Verify a release

Save the printed `Release SHA-256` independently of the installation. Use that value for `RELEASE_SHA256` below. The game build ID identifies the executable, shaders and their source record. Different sets of content or settings can share one game build ID.

```sh
python3 -B OrraMetal/Game/Build/Check.py Saved/Reviews/City "$RELEASE_SHA256" --products-from .
python3 -B OrraMetal/Game/Build/PackageTest.py -v
```

The independent check covers each installed path, the launchers, build record, executable permissions and all project settings. It rejects unexpected JSON files and redirected settings directories. The optional `--products-from` argument points to the original build checkout to check all three restored files against the tag and release hashes. Omit it for a standalone installation. Recordings and external session overrides can vary. Check their provenance separately with the recording tools.

## Check live play and replay

Start in the checkout root. Use new destinations for each pair and keep display size, rendering options, build, configuration and assets identical for both launches. A covered window can invalidate the live presentation check.

```sh
project="$PWD"
cd Saved/Reviews/City
bash "Play Baked.command" --live-test 6 --yaw -.971 --write-tape South.ortp --movie South-source.mp4 --width 1920 --rays software >South-source.log 2>&1
bash "Play Baked.command" --play-tape South.ortp --movie South-again.mp4 --width 1920 --rays software >South-again.log 2>&1
python3 -B "$project/Tools/serial-unreal.py" python3 -B OrraMetal/tests/Playback.py South 360 --save-proofs
```

The playback verifier requires the tape as the first retained playback option. It verifies both streams and the recording origin. Check the presented window counts and decoded video and audio separately. A 60 Hz movie alone does not establish a 60 Hz display rate.
