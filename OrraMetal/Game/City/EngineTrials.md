# Saint Orra engine trials for Neon

These are starting points for the engine audit on the M5 Max. The runs use several frozen builds. Compare each with its own control on the same machine, resolution, camera, ray mode and input tape. Run one heavy job at a time through the project launcher or `Tools/serial-unreal.py`. For a change under study, please record its commit, the specific workload, the phase that gained time, any cost moved elsewhere, and a way to reproduce it here. Which additional per-frame counters would be most useful for the audit?

## Guardrails for the current engine work

**Lifetimes of weather uploads.** Physics reproduced an unsafe reuse pattern in the proposed five-buffer allocation. Start with three empty pages, one cut and a fixed origin. Submit revisions A A A A B B B. With a per-page cache and a shared counter advanced only on a write, current buffers can be 1 2 3 1 4 0 1. Frame 5 still needs buffer 1 as its previous picture when frame 7 overwrites it. Waiting on frame 4 does not retire frame 5. Check previous and current references together for the film, surface and bench. A solution can reserve slots by actual last submitted use, or select the immutable snapshot globally and share cache hits. Retest unchanged revisions, the first change after a quiet period, growth, cuts and a moving origin. This is an allocation counterexample. An actual frame artifact has yet to be established.

**Entity copies.** Test an empty source with spare capacity, a row with a const ID and deleted default constructor, a nontrivial default constructor with a counter and a shared owner. Preserve capacity and the independent contents of an occupied source. The earlier resize path refused the real weather outflow record. The subsequent range-insert fallback still instantiates assignment in libc++ for the const-ID row. The guarded byte copy plus a reserved loop of copy constructions passed all four cases in isolation. The probe and compiler result are linked under `entity-copy` on the local review board.

**Guards live.** On the frozen guard workload below, 132 of 134 submissions were displayed, with 54.166 / 58.333 ms between presentations and 62.678 / 76.814 ms on the GPU. Of the 131 presentation intervals, 127 exceeded 33.33 ms. Preserve the contact steps and the distinct recovery holds through any change to scheduling or readback.

## What the player actually saw

The live figures below are intervals between displayed pictures. GPU figures are command timings. Each pair gives median and 95th percentile in milliseconds. The player paths feed commands through the game at 120 ticks per second. Preserve ordering and the ending pose through missed presentations.

| Workload | Presented / submitted | Live interval | GPU | Finding |
| --- | ---: | ---: | ---: | --- |
| Guards, 3840 × 2160, build `261298c1efbb` | 132 / 134 | 54.166 / 58.333 | 62.678 / 76.814 | 127 of 131 intervals over 33.33 ms |
| Kerb, dry, 1920 × 1080, P30 | 236 / 238 | 25 / 33.3 | unreported | Same lens and route as below |
| Kerb, wet, 1920 × 1080, P30 | 52 / 54 | 125 / 141.67 | 17.8 median | Large delay outside GPU execution |
| Kerb, wet, earlier aggregate solver in the same build | 143 / 145 | 41.7 / 58.3 | 18.75 median | Diagnostic control with different water fidelity |

Run `--live-player guards --width 3840 --rays software` and `--live-player kerb --width 1920 --yaw 3.1415926 --climate 104 --rays software` through the native launcher. Kerb P30 uses private build `687a0324d4cb` with the surveyed surface enabled. Check which bed the build actually provides before interpreting results. Keep cold time, steady CPU and GPU costs, memory, dropped pictures and display latency separate. The six-second kerb movie in `Previews/Reviews/Physics/Kerb-P30.mp4` is a scripted capture.

## Reproducible CPU workload

The opt-in [StreetWorkload](tests/StreetWorkload.cpp) from `28261f3` isolates the street, without actors or GPU. Run from the project root in separate holds.

```sh
python3 Tools/serial-unreal.py make -s -f OrraMetal/Makefile Saved/OrraMetal/StreetWorkload
python3 Tools/serial-unreal.py Saved/OrraMetal/StreetWorkload --ticks 48
python3 Tools/serial-unreal.py Saved/OrraMetal/StreetWorkload --ticks 48 --serial
python3 Tools/serial-unreal.py Saved/OrraMetal/StreetWorkload --site 9 --order 8 --climate 104 --rain-ticks 240 --ticks 360
python3 Tools/serial-unreal.py Saved/OrraMetal/StreetWorkload --site 0 --dry-start --climate 2180 --rain-ticks 0 --ticks 120
```

In Physics’ Paving49 rehearsal, serial and dispatched results at 48 ticks shared record `a9c02897fac849c6` and state `8438f4037dc15fc8`. The full Quay case covered 78 × 78 m with two seconds of rain and one of recession. Across 45 solver updates at 15 Hz the interval spent in a joined update was 34.225 / 49.472 ms. Material, energy and settlement took 1,062 of the 1,600 ms total. An independent copy of 29,657,632 bytes took 0.451 ms median. Cold setup took 320 ms and peak resident memory was 1,720,549,376 bytes. The dry run retained zero water. Re-establish these numbers for the target revision.

The earlier Paving44 study surveyed 902,464 fine sites in 14,101 active parents. At three seconds it held 105.47445 L mobile and 570.8846 L retained, with 8.02427 mL drained. The current and prior buffers each contained 1,853,602 float4 values. Compare mass, placement, signed face height, wet edge and prior-frame identity alongside traffic. Source and logs are local under `Saved/OrraMetal/Physics/CitySeries`. See also the [lighting handoff](Lighting/Research/Channel.md).

## Render and animation controls

* **Crouch pace** on `65c86fda7c53` used `--player-route crouch-pace --profile --yaw 1.47 --zoom 1.04 --frames 840 --width 3840` with software rays. The 1,680 commands ended at (915.65, 0, 0) cm. Summed isolated GPU passes took 31.521 / 35.462 ms, with 252 of 840 pictures above 33.33 ms and all above 16.67 ms. Opaque took 20.553 / 23.850, hair 4.305 / 5.556 and resolve 4.035 / 4.171. This old pose is a performance reference only. The movie digest in `Saved/OrraMetal/Nell-Crouch-Pace-AC178b.log` is `34574656629e4afeac6b300dbd5047cf0324ae725477680513e825dcc6e573be`. Use `--live-player crouch-pace` separately for display.
* **Guards** on `261298c1efbb` used `--player-route guards --contact-trace --width 3840 --rays software`. The 840-tick tape `guards.ortp` has digest `82e8c8e78fffc8821fa253b49ed047735c2d2d8c6b7f10823c7bb0a8614616f4`. Of 420 scripted pictures, 419 exceeded 33.33 ms, with GPU 39.670 / 43.099 ms and mean physics tick 0.6057 ms. The same build at `--yaw 3.1 --zoom 1.10` gave 30.531 / 37.916 ms. Keep both framings. See [Upper](Combat/Research/Upper.md) and [Recovery](Combat/Research/Recovery.md) for support and handoff observations. The live trace is `Saved/OrraMetal/Combat/Interception/Apex55A/guards-LiveLive59A.log`.

For each candidate, check the actual submitted character, both hand contacts, eye and temple detail, garment and floor contact, all command and camera rows and the final idle state. The full character here has 823,632 vertices and 1,205,480 triangles, plus 113,242 hair paths with 5,731,527 knots. Verify current and prior deformation in motion. Record any change in sampling, shading, visibility or model detail with the timings.
