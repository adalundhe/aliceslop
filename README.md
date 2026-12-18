# Saint Orra

**Saint Orra** is an in-development action game built on **OrraMetal**, a native C++20 and Metal game, physics, rendering, and simulation engine for Apple silicon Macs.

This repository contains the OrraMetal engine (`OrraMetal/Engine/`), the Saint Orra game implementation (`OrraMetal/Game/`), the native macOS editor and MCP server (**Orra Studio**, `OrraMetal/Studio/`), character and environment authoring sources (`Art/`), and the earlier Unreal Engine 5.9 reference prototype (`AliceSlop/`).

## Status and Platform Support

- **Target platform:** Apple silicon Macs running macOS with Xcode and the Metal compiler installed. Non-Metal backends are not currently implemented.
- **Active runtime:** Native OrraMetal (`Saved/OrraMetal/SaintOrra`). Per [AGENTS.md](AGENTS.md), active development targets OrraMetal; the earlier Unreal project in `AliceSlop/` is retained as legacy reference.
- **Development state:** Active work in progress. There is no packaged release or persistent campaign save.

## Repository Layout

| Path | Description |
| --- | --- |
| [OrraMetal/Engine/](OrraMetal/Engine) | Reusable C++20 / Metal engine subsystems, mirrored JSON configs, presets, and documentation |
| [OrraMetal/Game/](OrraMetal/Game) | Saint Orra runtime, characters, locomotion, combat, city districts, physics, lighting, and audio |
| [OrraMetal/Studio/](OrraMetal/Studio) | Native macOS editor (`Orra Studio.app`), `orra` MCP server, stage runner, and bench tools |
| [OrraMetal/tests/](OrraMetal/tests) | Native C++20 and Objective-C++ engine and game test suites |
| [Tools/](Tools) | Native CLI wrapper (`Tools/orra`), build/capture helpers, and legacy verification scripts |
| [Art/](Art) | Maya character scenes (`Art/Maya/`), anatomy studies, surface maps, foley credits, and Blender/Python asset scripts |
| [Docs/](Docs) | Engine adoption tracking ([ENGINE-ADOPTION.md](Docs/ENGINE-ADOPTION.md)) and tracked engine defects ([BUGS.md](Docs/BUGS.md)) |
| [AliceSlop/](AliceSlop) | Legacy Unreal Engine 5.9 project and C++ module retained for historical comparison |

## Setup

1. Install Xcode (with command-line tools and the Metal compiler) on an Apple silicon Mac.
2. Restore binary assets (Maya scenes and character data) with Git LFS on a fresh clone:

   ```sh
   git lfs install --local
   git lfs pull
   ```

## Running Saint Orra (OrraMetal)

Launch the native Metal build with [Play Saint Orra Metal.command](Play%20Saint%20Orra%20Metal.command) (double-click in Finder or run `./"Play Saint Orra Metal.command"`), or build directly from the terminal:

```sh
bash OrraMetal/build.sh
Saved/OrraMetal/SaintOrra
```

Heavy builds, GPU captures, and timed runs serialize through `Tools/orra lock` to avoid contending on the GPU or skewing measurements. Use `Tools/orra lock --status` to inspect active jobs.

### Controls (Native Metal Build)

| Input | Standing | Crouched |
| --- | --- | --- |
| `W` `A` `S` `D` | Walk | Creep |
| Hold `Shift` while moving | Run | Fast crouch movement |
| Release `Shift` while moving | Return to walk | Return to standard crouch |
| `X` | Hold to crouch | Release to stand when headroom is clear |
| `G` | Tap to dash forward (requires footing, clearance, and exertion capacity) | Stand before dashing |
| `Space` | Jump | Stand before jumping |

**Camera and session controls:**

- **Drag** to orbit the camera; **scroll** to zoom.
- **`P`** or **`F6`**: Toggle portrait framing.
- **`E`**: Respond / interact.
- **`C`**: Capture a still frame.
- **`R`**: Start or stop a command-tape recording (exports a 60 fps movie on stop; export blocks live play).
- **`--review`**: Launch in read-only review mode (`1`–`7` select locations; `[` and `]` step through encounters).
- **`Esc`**: Close the window.

See [Nell-Movement.md](Nell-Movement.md) for movement specifications and [OrraMetal/Game/City/GOAL.md](OrraMetal/Game/City/GOAL.md) for native runtime milestones and verification notes.

## Orra Studio and CLI Tooling

Orra Studio is the native macOS editor and tool host, sharing a JSON-RPC Unix-socket protocol with the `orra` MCP server (when the game is launched with `ORRA_REMOTE=1`). See [OrraMetal/Studio/README.md](OrraMetal/Studio/README.md) for protocol and architecture details.

```sh
# Build Orra Studio and the native MCP/bench/stage binaries (add --test to run the Studio test suite)
OrraMetal/Studio/build.sh
OrraMetal/Studio/build.sh --test

# Launch Orra Studio
open "Open Orra Studio.command"
```

Common `Tools/orra` CLI commands (auto-built from `OrraMetal/Engine/CLI/OrraCli.mm` on first use):

```sh
Tools/orra lock --status                # Inspect active machine lock holders
Tools/orra lint                         # Run engine source linter
Tools/orra mirror --include-tests       # Verify 1:1 config mirroring and Engine/Game isolation
Tools/orra presets validate             # Validate engine preset catalogs
Tools/orra index                        # Rebuild subsystem index
Tools/orra shader osl-check             # Verify shading graphs contain no OSL script nodes
```

## Documentation and References

### Engine and Architecture

- [Project Rules and Workflow](AGENTS.md)
- [OrraMetal Architecture Overview](OrraMetal/ARCHITECTURE.md)
- [OrraMetal Engine Documentation Hub](OrraMetal/Engine/Docs/README.md)
- [Orra Studio and MCP Guide](OrraMetal/Studio/README.md)
- [Native Runtime Milestones and Evidence](OrraMetal/Game/City/GOAL.md)
- [Engine Adoption Report](Docs/ENGINE-ADOPTION.md)
- [Tracked Engine Bugs](Docs/BUGS.md)

### Character, Movement, and Art Sources

- [Movement Specification and Evidence](Nell-Movement.md)
- [Anatomy and Reference Library](Art/Anatomy/README.md)
- [Character Studies](Art/Character-Studies.md) · [Movement Studies](Art/Movement-Studies.md) · [Visual References](Art/Nell-References.md)
- [Night Character & Lighting Setup](Art/Nell-Night.md) · [Hair](Art/Anatomy/Hair.md) · [Hands](Art/Anatomy/Hands.md) · [Lips](Art/Anatomy/Lips.md) · [Idle](Art/Anatomy/Idle.md)
- [Surface Credits and Material Notes](Art/Surfaces.md) · [Concept Art](Art/Concepts/Nell-Full-Length.png) · [Sculpt Comparison PDF](output/pdf/Nell-Likeness.pdf)
- [Exertion References](ExertionReferences.md) · [Directional References](DirectionalReferences.md) · [Local Fatigue References](LocalFatigueReferences.md) · [Vault References](VaultReferences.md)
- [Cast and Encounter Field Guide](FieldGuide.md)
- Foley and audio source credits: [Contacts](Art/Foley/Contacts/CREDITS.md) · [Organic](Art/Foley/Organic/CREDITS.md) · [City](Art/Foley/City/CREDITS.md)

Character animation is authored in Maya (`Art/Maya/`). Legacy Blender rig/study openers remain available on macOS via [Open Nell Rig.command](Open%20Nell%20Rig.command), [Open Nell Listening.command](Open%20Nell%20Listening.command), [Open Nell Hand.command](Open%20Nell%20Hand.command), and [Open Nell Watch.command](Open%20Nell%20Watch.command). Local captures and review renders are written under `Previews/`.

## Legacy Unreal Engine 5.9 Reference Build

The earlier Unreal prototype ([AliceSlop/AliceSlop.uproject](AliceSlop/AliceSlop.uproject), startup map `/Game/Orra/SaintOrra`, C++ module under [AliceSlop/Source/AliceSlop](AliceSlop/Source/AliceSlop)) is kept for reference and comparison. The level is constructed at runtime by the C++ module, so it appears empty in edit mode.

### Launchers

- [Play Saint Orra.command](Play%20Saint%20Orra.command) — launches the Unreal 5.9 standalone game (builds the C++ module if needed). Press `Enter`/`A` at the title screen, `H` for controls, `M` for map, `R` to return to shelter, and `Command-Q` to quit.
- [Play Nell Yard.command](Play%20Nell%20Yard.command) — launches the movement rehearsal yard (keys `3`–`9` select stations, `H` shows controls, `B` toggles joint view; see [Art/Anatomy/Yard.md](Art/Anatomy/Yard.md) and [Art/Anatomy/YardPerformance.md](Art/Anatomy/YardPerformance.md)).
- [Play Nell Fanlight.command](Play%20Nell%20Fanlight.command) — launches the West Arcade lighting test ([Art/Anatomy/Nell-Fanlight.md](Art/Anatomy/Nell-Fanlight.md)).

### Controls (Legacy Unreal Build)

| Action | Keyboard / Mouse | Gamepad |
| --- | --- | --- |
| Move / Look | `W` `A` `S` `D`, mouse, trackpad, or arrows | Left / right sticks |
| Camera speed / Zoom | `-` / `=`, scroll | — |
| Sprint | Hold `Shift` | Hold left stick click |
| Jump / Vault / Swim up | `Space` | `A` |
| Crouch / Dive | Hold `C` or left `Control` | `LT` |
| Light / Heavy attack | Left click or `J` / `F` or `L` | `RB` / `RT` |
| Guard / Parry | Right click or `K` | `LB` |
| Dodge | `V` or left `Option` | `B` |
| Lock-on / Switch target | `Q` or middle click / `1` or `2` | Right stick click / D-pad up or down |
| Interact / Reel | `E` / `G` | `X` / `Y` |
| Distraction / Heal | `B` / `T` | `LT` + `X` / D-pad right |
| Wait at shelter | `C` + `E` | `LT` + `X` |
| Map / Controls / Attack outlines | `M` / `H` / `O` | View / Menu / `X` (on help screen) |
| Toggle camera response / Reset | `I` / `R` | `Y` (on controls screen) / D-pad left |

### Legacy Build and Capture Scripts

- `Tools/build-mac.sh` — builds the Apple silicon Unreal editor module (accepts a custom `UE_ROOT`).
- `Tools/test-mac.sh` — runs headless Unreal gameplay and encounter tests.
- `./"Play Saint Orra.command" -OrraView=0 -OrraTour -RenderOffscreen -NoSound -unattended` — captures 23 offscreen views under `AliceSlop/Saved`.
- `bash Tools/motion-mac.sh` (`--encode`, `--study`, `--face`, `--portrait`, `--remix`) — captures and encodes Unreal motion/study clips under `AliceSlop/Saved/OrraMotion` (requires FFmpeg).
- `Tools/nell-yard-course.sh` — records the Yard movement course.
- `Tools/materials-mac.sh` — regenerates Unreal materials.
- `python3 Tools/foley.py` / `bash Tools/audition-mac.sh` — repacks mono WAV foley banks and encodes the audio test sequence.
- `Art/*.py` — Blender asset generators (e.g., `Blender --background --factory-startup --python Art/cast.py`).
