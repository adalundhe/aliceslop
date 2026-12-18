# Replaying a recorded input sequence

[Tape.hpp](Tape.hpp) stores the commands entering the simulation and the results expected after every 120 Hz tick. A fresh run can reproduce a movement defect and identify the first divergent tick. This follows the consistency check in the [released DOOM 3 session loop](https://github.com/id-Software/DOOM-3/blob/master/neo/framework/Session.cpp#L2570-L2623), discussed in [the engine review](IdTech.md). The format and bounds below are local choices for Saint Orra.

## Recording and playback

Use new destinations for the movie and tape. Run each command separately under the normal project launcher.

```sh
"./Play Saint Orra Metal.command" --jump dash --frames 330 --write-tape Previews/run.ortp --movie Previews/run.mp4
"./Play Saint Orra Metal.command" --play-tape Previews/run.ortp --movie Previews/again.mp4
```

The writer accepts an offline jump, stride or replay test with movie output. These open at tick zero in either Bell Street lane. The replay controls the duration, camera controls and starting lane. The output can be a movie, PNG sequence or both. Keep the source build and all 33 runtime assets. The shot record includes the digest of the replay bytes and omits private paths. Treat the source shot identifier in an input file as a claim until checked against the separate recording evidence. Live R still exports from a memory recording. A later live opening would require more than the tick-zero lane selection.

### Implementation

1. Retain the opening tick, motor digest, projected pose stamp, witness digest and encounter snapshot in a `TapeStart` before the first command. Keep the start isolated from campaign saves.
2. Complete the recording in memory. Call `Tape::save(path, launch, assets, start, frames)` outside the tick loop. It returns the lowercase SHA-256 of the complete file. The writer syncs a sibling temporary file and publishes it with an exclusive rename. An existing destination stays untouched.
3. Recreate the same opening, including review mode and starting position. Call `Tape::load(path, launch, assets, start)` with this run’s receipt and asset digest. It checks the recorded build and assets against the current launch and requires a bit-exact opening fingerprint. Recording and playback can have different shot IDs. The returned `launch` identifies the recording and `sha256` identifies the bytes actually read.
4. Submit the returned `frames` to the usual replay through [Runtime.mm](Runtime.mm). Apply only the recorded commands, answers and camera inputs. Compare the simulated results against the remaining fields after each tick. For 60 Hz export, emit two ticks per picture and retain a final odd tick in its own picture. Verify the pose used by the renderer and reset history for a cut in either tick.

The launch string has the form `Saint Orra build <sha256> shot <sha256>`. Identifiers use 64 lowercase hexadecimal characters. Supply the asset digest from the same loaded asset set used by [Shot.hpp](Shot.hpp). The codec reads only the caller’s path. No tape field names a file to open.

## ORTP version 1

The exact length is `304 + 162 × ticks + 32` bytes. The range is 1–14,400 ticks, up to 120 seconds and 2,333,136 bytes. Size bounds precede file allocation. The reader derives the count from the length, checks it against the header and rejects an overflowing end tick. The encoded bytes and decoded frames overlap in memory during loading. There is no file I/O or codec allocation during simulation.

Integers use little-endian order and signed integers use two’s complement. Floats are finite IEEE-754 binary32 values with signed zero retained. Flags occupy one byte each and must be 0 or 1. The reader and writer use the same named fields. There is no C++ object padding.

| Header offset | Bytes | Content |
|---:|---:|---|
| 0 | 4 | ASCII `ORTP` |
| 4 | 1 | Version 1 |
| 5 | 1 | Clear lane flag. Start X is −765 cm when set and 0 otherwise |
| 6 | 2 | Reserved zeros |
| 8 | 8 | Unsigned 32-bit rate 120 and tick count |
| 16 | 192 | Build, source shot and asset SHA-256 IDs as ASCII, no terminators |
| 208 | 32 | Four unsigned 64-bit values for starting tick, motor, pose and witness |
| 240 | 64 | Opening encounter |

| Tick offset | Bytes | Content |
|---:|---:|---|
| 0 | 24 | Float world wish XY before normalization, yaw and pitch in radians, zoom, expected camera level in cm |
| 24 | 6 | Sprint, jump edge, dash edge, cut, expected dash active and expected long jump |
| 30 | 4 | Signed 32-bit answer count, bounded by the control queue capacity |
| 34 | 32 | Float root XYZ in cm and yaw, gait phase, speed in cm/s, breath and pupil |
| 66 | 32 | Unsigned 64-bit motor, witness, command and pose stamps |
| 98 | 64 | Resulting encounter |

Each encounter has two unsigned 64-bit words for the campaign digest and review mask, a signed 32-bit token, signed bytes for type and isolated type, one unsigned byte for beat, a flag for eligibility and a signed 32-bit campaign victory count. Nine floats follow in order — beat seconds, pause seconds, pressure, mark XYZ and previous XYZ in cm.

The last 32 bytes contain a binary SHA-256 over the header and all tick records. The public file ID hashes the entire file including that trailer. A command stamp uses the absolute tick, world wish, action flags, answers, lens and cut. A changed command with a stale stamp fails even if the outer checksum is recomputed.

## What to challenge

[TapeTest.cpp](tests/TapeTest.cpp) exercises byte order, signed zero, first and last ticks, a partial final picture, the 14,400-tick bound, file preservation, cross-launch compatibility and [take digest](Shot.hpp) equality. Negative cases include truncation, extra bytes, different assets, mismatched starts and malformed fields with a freshly computed trailer.

For an end-to-end check retain the original file ID independently. Repeat from a fresh process using the same build and assets. Compare tick counts and take stamps. Then change a predicted pose stamp, recompute only the file trailer and require runtime replay to fail on that tick. No predicted result should ever drive the simulation. Check the last rendered picture separately.

The hashes detect inconsistent data. Anyone who can rewrite the file can recompute them. Verifying who recorded a take requires independent evidence. The opening fingerprint cannot reconstruct an arbitrary mid-game state. This file contains neither executable nor assets. Matching ticks alone establish neither pixel identity nor presentation rate.

### Gallery diagnostic

Run `./Play Saint Orra Metal.command --choir-test --frames 1620 --movie Previews/Choir.mp4` from the root. This is a fixed 120 Hz command recording and replay from below the Bell Widow's gallery, with no live save writes. The AC25 take starts at parcel (39,69), local (1400,3370,0), releases W at tick 2511 and replies at ticks 2605 and 2765. The 27 s take has 1620 pictures and 1,296,000 stereo sample frames. Keep this separate from a live playthrough. The on-disk ORTP format currently identifies Bell Street starts only, so writing this start to a tape is rejected.


## AC26–27 captures

`--stair-return` starts with a 45° camera drag and W+A. Release at tick 948, resume at 1188, reverse to S+D at 1428, release at 2637. Capture 1440 pictures at 60 Hz. Verify a split-level hold, descent, both soles and the neckline on settling. AC26 settled 10.80 cm behind its start after 15 steps each way. The last 120 ticks of the hold were steady at 192 cm. The yoke height correction reached both motion histories. A wedge and a bent shirt front remain visible on return.

AC27 hashes the active gesture, including interrupted phases, into the simulation witness. The tape layout is unchanged. Replay from a matching build. A gallery success updates the ledger immediately. The departing figure is visual for 192 ticks and cannot block movement. `--creature 19` is a fixed observer study without player commands. Its zero command count does not measure simulation time.
