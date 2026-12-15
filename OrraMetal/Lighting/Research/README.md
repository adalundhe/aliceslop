# Lighting and visibility evidence

The working target is a maximum frame interval of 1/30 s at 3840 × 2160. A measured overrun is a failure, including at launch, on a world crossing or under cover. An encoding receipt records the dimensions and cadence in a file. A CPU timing, an isolated shader timing, an ordinary GPU duration and an interval between presented frames answer four different questions. The current renderer still misses the target.

## Find the source of a visible defect

| Path | Working record | Evidence to demand |
| --- | --- | --- |
| Static geometry, streaming and culling | [Scene, components and messages](SceneFlow.md), [visibility and light selection](Visibility.md) | Same build, same route, original indices, signed metre coordinates, last submitted origin, current immutable district. Check against `--unculled` and compare the actual images. |
| Primary and secondary radiance | [Transport and particles](Transport.md), [area sources, filtering and rays](AreaAndTraversal.md), [ray tests](../Rays/README.md) | Sample light incidence, projected coverage and optical coefficients before tuning a material. Test one moving and one held case, a second material or place and a control which must stay unchanged. |
| Baked light and roof coverage | [Indirect and shelter research](IndirectAndCover.md), [bake and validation](../Bake/README.md) | Named atlas against streamed solve, dynamic against hybrid, fixture emission on both sides of thin walls, beam and wetness under a roof and at a true opening. |
| Weather and temporal reconstruction | [Discharges](Discharges.md), [sampling and history](Temporal.md), [rain on the camera](FrontGlass.md) | Compare submitted and previous transforms. Inspect current and accumulated images over a complete jitter phase, then test the same area during a light change. |
| System review | [Reference comparisons](Review.md), [experiments and frame measurements](Measurements.md) | Keep a source, launch proof, cost distribution and failure note with each claim. Record exactly which images were inspected. |

## Reproduce in the playable renderer

Run from the project root, one job at a time. The game launcher acquires the project lock. The ordinary scene uses the same renderer and full-resolution inputs as reviews. The following commands use review routes.

```sh
bash "Play Saint Orra Metal.command" --width 3840 --live-test 12
bash "Play Saint Orra Metal.command" --width 3840 --live-returns 8 --yaw -.91
bash "Play Saint Orra Metal.command" --width 3840 --live-rest 14 --yaw .065 --ev .17
```

For offline controls use a unique capture path. Keep the build's executable, shader library and input list under the shared lock through verification. The digest is printed by the actual run. [Still.py](../../tests/Still.py) verifies those bytes and optional exact shot options. [Movie.py](../../tests/Movie.py) checks a movie with its receipt. [LightCompare.py](../../tests/LightCompare.py) verifies the captures and checks that the requested switch is the only changed control. A recompiled shader invalidates a past current-build check even when the earlier image files still exist.

- `--lighting hybrid` adds the static diffuse field to dynamic direct lighting. `--lighting dynamic` removes that field. `--bake FILE` in hybrid mode verifies the atlas against its immutable sources. The recorded option contains the file digest.
- `--rays software`, `--rays hardware`, `--rays auto` and `--rays off` select the secondary path. See the ray and measurement notes for hardware requirements, automatic selection and actual limits. `off` provides a cost control.
- `--samples 2`, `--samples 4` or `--samples 8` requests a supported scene sample count. The film and display cadence are independent of spatial coverage. `--profile` inserts waits to separate GPU stages and changes the schedule.
- `--climate 104` selects a weather offset during a scripted review. Weather decides when to rain and when to flash. Use a separately generated command path for other views. Dry scenes should not acquire a rain film.
- The primary diagnostic routes use `--walk`, `--parry-route`, and the inspection view with `--yaw .065 --ev .17`. The player and contact coordinator owns the motion and the physical evidence. An old movie from before contact receipt enforcement cannot verify a successful action.

Historical runs quantify specific changes only. Hardware and software static scene rays currently have finite reach. Moving actors and hair, complex translucent overlap, probe leakage, thin highlights, atmospheric visibility and tail latency remain areas of active investigation. New evidence belongs next to the subsystem and should include an unchanged control.
