# Nell’s fast crouch in a new recording and a replay

**All three films match across 840 pictures and 672,000 stereo sample pairs.** I compared the issued 14-second take 07, a fresh take using the corrected listener, and a replay from that take’s saved input file. The character completed the slow walk, acceleration to 2.08 m/s, fast steps, stop and return to standing in each.

The first two takes share all [1,680 command and pose records](Results.json), including the camera, active commands, joint and garment checks and encounter state. The replay used those recorded inputs. The build and take identifiers are distinct where expected, so the movie files themselves have different checksums.

## What changed

The new recorder samples audio from the completed command. It previously used the current camera angle when a take ended between two pictures. A turn while paused could move a sound to the other side and make the exporter reject the final picture. The [boundary test](Boundary.log) found 10 errors in 40 cases before the correction and zero afterward. All 60,516 sampled mixes agreed with the expected heading after the change. The first difference was a lamp reversing from 50 left and 198 right to 198 left and 50 right. This was a native test of the controls and audio mixer. A paused quit from a real game window remains unverified here.

The recorded character, scene and shaders are unchanged. Of the [13 compiled components](BuildComparison.txt), only the runtime object changed. The recording takes its audio directly from the active simulation. The saved file contains inputs, so loading it runs the separate audio pass again.

| Source | Extra audio simulation | Export time | Median GPU time | 95th percentile GPU time |
|---|---:|---:|---:|---:|
| [Issued take](Reference.log) | 1,680 ticks | 74.201 s | 29.800 ms | 35.087 ms |
| [Corrected recorder](Joined.log) | None | 59.116 s | 29.697 ms | 35.842 ms |
| [Saved input replay](Reopened.log) | 1,680 ticks | 76.076 s | 30.033 ms | 36.685 ms |

Each timing is one run on the same Mac. The GPU exceeded the 16.67 ms budget for 60 fps. The export runs at the intended 60 fps when played. The locked screen prevented a live presentation check.

## Scope and verification

- The native game ran at 1920 × 1080 with the original camera and exposure. The [recording command](ArgumentList.txt) owns the route. The [replay command](ReopenedArguments.txt) specifies the tape and matching output settings. The replay receives camera motion and frame count from the tape.
- I compared each decoded frame in presentation order and all 48 kHz PCM samples at 24-bit precision. The [results](Results.json) include checks for a held frame, a changed command and a one-bit change to one audio sample. The [separate six-second runs](ControlFilms.log) cover both headings from the original proposal.
- [Heading.patch](Heading.patch) corrects the heading only. [Repair.patch](Repair.patch) also places the recorder in the runtime namespace. Each applies to the proposed [Audio368 change](Audio368.patch). Use one correction. [The source hashes](Check.json) identify the exact inputs and outputs.
- [The complete film patch](Join/FilmCombined.patch) ran here. [The Metered version](Join/MeteredCombined.patch) passed a separate compiler check against the joined movement and camera sources. It was not used to generate these images. Both include the recorder and correction. Neither was applied to the common runtime.
- To check the extracted files, run `python3 -B VerifyReview.py` from this folder. It checks the package, input records, decoded frame hashes and reported sound digests. The actual movie files stay in the game project. This offline check requires no game assets and does not decode the movies again.

## Standards

1. **Namespace.** OrraMetal/ARCHITECTURE.md §1 assigns `Game/Runtime` to `game::orra::runtime`. The candidate closes that namespace at Runtime.mm line 249, then introduces `struct CommandCapture` in global scope. [Scope.patch](Scope.patch) moves just that addition after the heading fix and qualifies the references.
2. **Possible ownership ambiguity.** `replay( game )` at line 3287 copies a raw pointer to any earlier recorder. `game.log = this` at 3304 then takes over. The identity check at 264 catches a mismatch on exit. The current toggle serializes starts. Rejecting an already attached recorder at construction would make that assumption explicit.
3. **Possible redundant allocation.** A movie path triggers `sound.reserve( recording::maxFrames )` on construction, also for a disk tape. `listener.reset()` at 3328 leaves capacity reserved while the disk path allocates its own audio plan. At 336 bytes per mix and 7,200 slots that is at least 2,419,200 bytes of extra capacity, with no measurement of resident memory implied. Allocate only when recording live commands.
4. **Possible duplication.** Recording, planning and output each gather the same city, body position, heading, chime, impact and filter data at lines 260, 3062 and 3143. A shared sampling helper with an explicit heading would make the command boundary visible in each path.

The first item follows the repository map. The remaining three are design suggestions. The isolated correction addresses items 1 and the functional defect below. It leaves the other three unchanged.

## Spec

**One export failure.** The brief says “The captured listener now replaces the extra planAudio pass on newly recorded takes.” The listener and the exported picture must describe the same last command.

At 120 simulation ticks per second the 60 fps writer normally groups two commands. Stop after an odd tick while a lamp is audible, rotate the paused camera and quit before the next command. A paused orbit or camera assignment can change the live heading without changing a recorded input. On exit the clock can rebase and drain zero commands. The original `finish` at line 263 then reads live `game.yaw`. Playback at line 3341 restores the last input's yaw. `Movie::append` at Capture.hpp line 219 rejects a differing mix before adding the picture, which can abort the entire movie.

The fix samples `inputs.back().yaw` for every picture. A full picture follows the push in `recordInput`. The partial code is reachable only with a nonzero remainder. Empty recordings never dereference the vector. The output equality check is unchanged. A normal stop triggered by a recorded key edge advances a command. That differs from quitting while paused.

For disk-only input the loader clears the listener and the writer still plans audio from the commands. The review verified the source branch. Neither six-second test invokes disk replay or an odd tail.

**Totals** — four standards findings, led by the namespace mismatch, and one spec finding, the partial-frame export failure.
