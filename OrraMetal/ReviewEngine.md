# Saint Orra on Metal · independent engineering review

**13 December 2026 · Hold claims of deterministic play and sustained 60 Hz.** The two existing movies have evenly spaced samples. A five-second scripted route can still issue different commands at different display rates. Fix the route and the recording checks before using it to compare performance.

I checked source, archive headers, arithmetic and movie packets. I did not run a build, launch either engine, measure the Mac, decode pixels or assess motion. The [street](ReviewCity.md), [face](ReviewFace.md) and [walk](ReviewMotion.md) reviews cover specific earlier images and poses. Their results belong to those takes.

The checkout changed during review. SHA-256 prefixes for the source examined below are `775a4f9b0bb2` Runtime.mm, `12490cb80f16` FrameStats.hpp, `3eb5e2d1fbb0` Capture.hpp, `ff48bcc8ff7f` Rig.cpp, `d79b39149660` Cast.cpp, `f7abddaac91e` Procession.cpp, `d74aa5940279` City.cpp, `a8be33c1a1eb` Nell.cpp, `9b69eb6fc7cd` Groom.cpp and `33251b2e90eb` Glass.metal. [IdTech.md](IdTech.md) at `389ceeb34847` describes an earlier revision.

## Highest priority · make the route repeatable

**The script still samples the draw clock.** [PlayView](Runtime.mm#L635-L666) computes one stick value and yaw for an entire draw. [Engine::advance](Runtime.mm#L291-L312) repeats that command for every 120 Hz tick due. For `--live-test 5`, consider ideal draws at `t = i / Hz`, starting at zero with no user input or stalls. Count draws strictly inside (0.4, 3.8) s and multiply by 120 / Hz. Do the same for (1, 3.5) s at 0.14 radians per second.

| Draws per second | Ticks with forward held | Added yaw in radians |
|---:|---:|---:|
| 10 | 396 | 0.33600 |
| 30 | 404 | 0.34533 |
| 60 | 406 | 0.34767 |
| 120 | 407 | 0.34883 |

These are calculated commands, independent of collision or final position. The last-interval fix can bring every run to 600 ticks while this discrepancy survives. A 250 ms draw also loses 125 ms to the clamp. The final attempt to catch up supplies neutral input and passes through the same clamp. Manual controls are now filtered during the script.

Generate the script from the tick index inside the ordinary input path. Define intervals as half-open, for example ticks 48 through 455 for forward. Queue timestamped live press, release, turn and answer events. Record which tick consumed each event and how much elapsed time was discarded. During scripted runs accept cancellation and keep manual changes out of the script. Require identical commands and simulation state at all 600 ticks in the four cases above. Include a press at 11 ms and release at 29 ms between draws, a camera cut, an answer and a 250 ms stall. Report a missed deadline separately from the simulation result.

**The replay check can miss a gameplay divergence.** [Take](Runtime.mm#L506-L540) compares root XYZ, facing, phase, speed, breath and pupil. It omits local fatigue, contacts, pose, encounter state and progression. The reported index is relative to the take. [Rig::step](Rig.cpp#L631-L640) does detach shared state on write and replay disables saves. Keep those protections.

For a failing control, start at `--review --creature 0`, remain still and answer during the first eligible window. Remove only that E event in a copy of the take. The apparition can disappear in one run and remain visible in the other while all eight checked floats agree. Record a stable per-tick digest of named fields including the encounter identifier, beat, eligibility, cleared state, active time, effort cohorts, contacts and pose state. Exclude pointers, padding, unordered iteration and save bookkeeping. Report the first absolute tick, take index and differing subsystem. Compare pose matrices and a few final deformed points at selected ticks separately. No tick digest can validate the displayed image.

**Guard the save and the output.** [Argument processing](Runtime.mm#L720-L779) now rejects empty paths, `--frames 1` without an output and `--inspect normals` outside review or export. The checks still use zero as both a valid selection and the absence of an option. `--inspect beauty` and `--site 0` can enter a writable session. `std::stoi` also accepts the numeric prefix of `--site 0oops`. Track supplied flags separately and require full numeric consumption. Check that malformed invocations leave a disposable save byte-identical. [Cast::save](Cast.cpp#L441-L520) covers the witness ledger and active time. [Procession victories](Procession.cpp#L121-L128) are held separately in memory. Document their lifetime or test and version persistence if they should survive a restart.

## What the recordings establish

I read all video packet timestamps in presentation order. Each file has one H.264 video stream at 1920 × 1080, 8-bit 4:2:0, with no audio stream. Both use a 1/600 s time base, start at zero and advance by 10 units per sample. All packet durations are 10 units.

| Existing file · SHA-256 prefix | Samples | Last PTS | Duration |
|---|---:|---:|---:|
| [Replay-C](../Saved/OrraMetal/Replay-C.mp4) · `83747ee9b74c` | 299 | 2980 | 4.983333 s |
| [Live-Take](../Previews/Saint-Orra-Metal-Live-Take.mp4) · `fbf9a43ac53f` | 359 | 3580 | 5.983333 s |

To repeat, substitute either path for `$file` and check that the zero-based row number times ten equals the first column.

```sh
ffprobe -v error -select_streams v:0 -show_entries packet=pts,duration -of csv=p=0 "$file" | LC_ALL=C sort -t, -k1,1n
```

The files are one sample short of five and six whole seconds respectively. They lack paired tick and presentation records, so the reason and original display cadence remain unknown. [Movie::append](Capture.hpp#L72-L103) assigns timestamps by index. [Offline record](Runtime.mm#L473-L504) starts at tick zero. Replay first renders after two ticks and emits a final half-step for an odd count. Align comparisons by tick, record the final partial interval and compare the first and last states explicitly.

**Test exit and publication together.** The earlier runtime `3b170eb9bdae` called [AppKit terminate](https://developer.apple.com/documentation/appkit/nsapplication/terminate(_:)), which bypasses code following the main loop. The reviewed revision uses [stop plus a posted event](https://developer.apple.com/documentation/appkit/nsapplication/stop(_:)) on timed completion and Escape. Command-Q still calls terminate. Existing destinations and wrong extensions now fail before the window opens. To exercise late failure, create a sentinel at the initially empty destination after the window opens and before export. Require nonzero status and a preserved sentinel. Check Escape, window close and Command-Q separately. Keep the new checks for expected ticks and sample count before publishing [the temporary file](Capture.hpp#L91-L102).

## Performance and memory

**Measure the submitted frame through presentation.** [FrameStats](FrameStats.hpp) now counts pending callbacks and keeps the last 7,200 valid intervals. It combines zero and out-of-order timestamps. Apple distinguishes [display time](https://developer.apple.com/documentation/metal/mtldrawable/presentedtime) from [GPU command completion](https://developer.apple.com/documentation/metal/mtlcommandbuffer/waituntilcompleted()). The [live callback](Runtime.mm#L438-L447) counts completions and errors without collecting [GPU duration](https://developer.apple.com/documentation/metal/mtlcommandbuffer/gpustarttime). Record frame ID, tick range, drawable wait, simulation, streaming, submission, GPU start/end, presentation and errors in a bounded table. Track missing drawables separately. Feed zero, reordered and delayed timestamps to a CPU fixture. Reconcile every submission, give late callbacks a bounded wait and report any still outstanding. Keep lifetime worst frames and deadline misses even after the rolling window wraps.

**Account for overlapping payloads.** The table is arithmetic in MiB, excluding alignment, allocations in flight and most scene assets. It is neither a peak measurement nor a process footprint.

| Payload | MiB | Reproduction |
|---|---:|---|
| [Face and yoke](Nell.cpp#L100-L149) | 257.61 | (193,829 + 40,653) rows × 192 keys × 6 bytes |
| [Neck](Shared.h) | 4.38 | 95,735 sites × 48 bytes |
| [Groom](Groom.cpp#L335-L381), lower bound | 248.51 | 3,652,424 original knots × 48 bytes plus 6 indices × 4 bytes for every segment in 99,762 curves. Excludes inserted knots and distant indices |
| [Live targets](Runtime.mm#L227-L239) | 130.92 | 1920 × 1080 × 48 bytes plus 3072² × 4 bytes for shadows |
| Additional targets during ordinary take export | 102.83 | The replay retains the shared shadow map and allocates a second set of colour, motion and depth targets plus BGRA readback while live targets remain allocated |

That is at least **641.42 MiB** of listed payloads in play and **744.25 MiB** during a typical replay export, before city, cast, body mesh, surface maps, additional groom data, drawables and encoder buffers. The distant groom still retains the full knot and index buffers. [Upload](Runtime.mm#L149-L159) creates a Metal buffer before releasing its source. The local `cast.orra` header declares 322.49 MiB expanded from 50.41 MiB on disk. Both [Nell](Nell.cpp#L180-L185) and the [groom](Groom.cpp#L338-L349) unpack it. Measure transient load cost before sharing an archive or changing layout. Sample [Metal allocations](https://developer.apple.com/documentation/metal/mtldevice/currentallocatedsize) and process footprint separately through load, first presentation, streaming, export and release. They may overlap.

**Cross the same boundary in both directions.** [City::stream](City.cpp#L1202-L1218) selects 100 parcels at (1249, 0) cm and 110 at (1251, 0). Counting integer pairs under its distance rule gives 88 common parcels at unchanged detail, 12 changing detail and 10 additions going east. [Engine::stream](Runtime.mm#L161-L168) rebuilds and uploads the whole district and invalidates history. Cache by parcel and detail, track uploaded bytes and compare the worst frame over ten round trips. The current origin changes by 2500 cm here. Preserve the cut until previous transforms account for that shift. Check both camera and shadow visibility against an uncropped reference.

## Corrections to the earlier review

- [Pupil response](Runtime.mm#L274-L310) advances on ticks and the recorded camera cut is consumed once. [Apparition contact](Procession.cpp#L129-L133) enters the cast list before the next [rig step](Rig.cpp#L367-L404). The later root overwrite is gone. The proposed head-on test needs `--review --creature 0 --yaw -0.37`. With the default 0.37 radian offset, a straight unobstructed path misses the centre by 640 × sin(0.37) ≈ 231 cm, beyond the maximum combined radius of 118 cm. Test head-on pressure, tangential release and rest with the real collision list. The [rig fixture](tests/RigTest.cpp) substitutes planes.
- [Rendering](Runtime.mm#L313-L358) now subtracts a local origin before projecting Nell. The old remote portrait estimate cannot be reported as current pixel loss. [Strands](Glass.metal#L305-L325) now use the previous view and tangent for the prior edge, but reuse the current density-dependent radius. [Rotating figures](Glass.metal#L115-L129) still reuse current world positions. Orbit an apparition and sweep both ways through the 5–15 px/cm density range. Compare old projections with independent prior vertices and inspect gaps, tips and occlusions.

## What the id sources support

The most important qualification to [IdTech.md](IdTech.md) is in the producer of the replay field. [DOOM 3's session](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2570-L2623) compares and logs it, but both [the game](https://github.com/id-Software/DOOM-3/blob/master/neo/game/Game_local.cpp#L2175-L2178) and [the expansion](https://github.com/id-Software/DOOM-3/blob/master/neo/d3xp/Game_local.cpp#L2416) set it to zero. This demonstrates the comparison hook only. The independent [render-demo warm-up](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L901-L927), [conservative portal clipping](https://github.com/id-Software/DOOM-3/blob/master/neo/renderer/RenderWorld_portals.cpp#L162-L203) and [BFG timing interface](https://github.com/id-Software/DOOM-3-BFG/blob/master/neo/renderer/RenderSystem.h#L237-L255) support separate rendering tests and explicit frame ownership.

The [historical style guide](https://fabiensanglard.net/fd_proxy/doom3/CodeStyleConventions.pdf), Carmack's [frame-order discussion](https://www.number-none.com/blow/blog/programming/2014/09/26/carmack-on-inlined-code) and [build analysis](https://www.gamedeveloper.com/programming/in-depth-static-code-analysis), and [Hook's optimization section](https://media.gdcvault.com/GD_Mag_Archives/GDM_January_1998.pdf#page=9) support clear interfaces, visible update order and measurement. Keep local names. Add a serial CPU check target alongside [the Makefile](Makefile) for input scheduling, save isolation, replay divergence and callback accounting.

I checked indexed slide text for id Tech 6 [pass costs](https://advances.realtimerendering.com/s2016/Siggraph2016_idTech6.pdf#page=3) and [shadow reuse](https://advances.realtimerendering.com/s2016/Siggraph2016_idTech6.pdf#page=22), the [id Tech 7 abstract](https://www.advances.realtimerendering.com/s2020/index.html), and id Tech 8 [64 versus 128 bits per pixel](https://static.graphicsprogrammingconference.com/public/2025/talks/visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages/Lazarek-Hammer-visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages.pdf#page=13), [hybrid rendering](https://static.graphicsprogrammingconference.com/public/2025/talks/visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages/Lazarek-Hammer-visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages.pdf#page=47) and [memory costs](https://static.graphicsprogrammingconference.com/public/2025/talks/visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages/Lazarek-Hammer-visibility-buffer-and-deferred-rendering-in-doom-the-dark-ages.pdf#page=55). The full slide PDFs were inaccessible through the browser. These results justify measuring local pass costs before considering a renderer redesign. They establish no frame budget achieved by Saint Orra.
