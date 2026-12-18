# Orra Studio and the orra MCP server

Two ways to work on the engine and the running game, built on one protocol.

- **Orra Studio** is the native editor: one window with an editor for the scene, a stage to lay things out on, the node graphs, the resource tables, the engine's systems, the machine's jobs, and attached agents.
- **orra** is an MCP server for agents. It builds, tests and launches the game, drives it while it runs, and returns frames as images.

Anything Studio can do to the running game, an agent can do, and the reverse, because both are clients of the engine's remote protocol.

```
   Orra Studio ──┐                          ┌── Game/Runtime/Remote*.hpp    the game's methods and topics
                 ├── Unix socket ───────────┤   Game/Runtime/Inspect.hpp    its entities and components
   orra (MCP) ───┘   JSON-RPC, a line each  └── Engine/Remote/*.hpp         socket, registry, schemas, catalog
                 │
                 ├── a second socket ──────────  Studio/Bench/*.hpp         opt-in engine systems, run without the game
                 └── a third socket ───────────  Studio/Stage/*.hpp         a stage, performed by the engine's own systems

   Orra Studio ──── Tools/orra (OrraCli.mm) ── Engine/Graph/GraphAuthoringService.hpp, Engine/Cooker/AssetCookerFrontends.hpp
                    (pure C++20 JSON-line)     the engine's own graph compiler/interpreter/publisher & resource compiler
```

## Start

```sh
OrraMetal/Studio/build.sh          # builds everything; add --test to run the Swift tests
open "Open Orra Studio.command"    # or double-click it in Finder
```

Every build here takes the machine's shared job lock (`Tools/orra lock`, backed by `Engine/Build/DeterministicResourceBroker.hpp`), like the other builds in this repository, so it may wait behind another job. Products go to `Saved/OrraMetal/Studio`.

Studio and MCP share one game session. Launch uses `Play Saint Orra Metal.command`, which builds and verifies the game, records its build ID and starts it under the same machine lock. A second launch finds the current job even while the first is waiting. Build and Test use `OrraMetal/build.sh`. If verification fails, inspect the job log and fix the reported input before retrying.

The game listens for tools only when it is started with `ORRA_REMOTE=1`, which Studio and the MCP server set. Started any other way it opens no socket and behaves as before.

## Studio

The rail on the left switches editor (⌘1 to ⌘7). Back and Forward (⌘[ ⌘]) retrace where you have been. What has been changed and not saved stays in reach beside Save, wherever you have gone since. Every pane takes the width or height you drag its edge to, and keeps it; twice on the edge puts it back, and the search field (⌘K) finds anything: editors, graphs, tables, systems and their parts, presets, settings by name, tests, places, methods. The inspector on the right shows whatever is selected, in any editor, as one list of typed properties; a property that refers to something else is a link. With nothing more to say than a name it is not there, and the editor has the room.

| Editor | What it holds |
|---|---|
| Scene | The game's picture, with everything in it listed beside it: characters, entities grouped by kind, component types, live systems and places. Under it, the transport, with a button to record and one to hear a review session. Before the game is up: the city with the places a session can start at and the day it starts in, beside launch and build. Three pages of its own are described below. |
| Stage | Things laid down and what works them, on a ground you can orbit, with a timeline under it. Cameras on rails, lights, people who walk to marks and wait for signals, figures the engine poses, models, zones, markers, rules, lanes and cues. Drag a kind onto the ground, or a model file from the Finder. Drag a place to move it. Twice on the ground gives the selected rail or path one more point. Every edit is performed at once by the engine's own systems, so the picture, the curves and the list of what happened are what the engine did. Hold keeps one performance, and the next ones are drawn over it: the curves, where each thing was, and the way it went. One list has what is on the stage under the system each thing belongs to, what can be added, the fields, and the other stages, and one field finds in all of it. See below. |
| Graphs | Every node graph on a canvas. Wire, add, rename and delete nodes; add inputs and outputs. The compiler's verdict follows each change. A two-second trace of every value plays or scrubs under the canvas, driven by the graph's own examples. It follows a change at once, interpreted; the compiled trace replaces it when one has been built. The generated C++ and Metal are one click away. While the game runs, a graph it can show at work has its live values on the boxes. The enemy planner's domains are listed under them: each task, the ways of doing it, what each needs, and the graphs it ends in. |
| Resources | Every table of authored constants, listed under the part of the code that uses it. A table with one record opens as that record, each field a dial with its unit; one with several is a grid, and the selected record is edited where it stands. Units are read from the field names. A UUID field is a link to the record or graph it names. The inspector says what a record is tied to: the entities of the running game that are built on it, the records it refers to and the ones that refer to it. |
| Systems | One list of the engine and the game, and one field that finds any system, lab, guide or preset. The front page is the engine at a glance: a tile for every domain with marks for how far the game, the bench, the stage, the guides and the tests reach into it. A system's page shows it at work where Studio can (a lab, the running game, a stage), what it is made of, what it answers, says and hears, the ports of the field bus it is on, what it uses and what uses it, the config values the project overrides, its presets and its modules. A port whose wire the engine's own auditor calls dead says so there. Whatever is picked out on the page is shown in full in the inspector, where a module also has the studios that hand it to a game, from the engine index. |
| Runs | One list, and one field that looks through all of it. *Now* says whether the game on disk is what the files would make now and what left it behind, which files have changed since the last verified build and which units they touch, who holds the machine and how many wait, and how far a build has come. Under that is the project's health: what `Tools/orra doctor` and `Tools/orra lint` find, each with its place and the fix they suggest, asked again whenever the page comes into view and when a build ends. It packs the game into a folder with baked light. Each build the project kept is named by when it was made and what set it apart, and opens on what went into it. Then builds, tests and sessions, whoever started them, with logs. A failed one names its cause and opens the file at its line. Repro capsules, crash bundles and Perfetto traces stand with them and open in the Finder. Every test program has a page: run it, read its last log, see which systems it covers. Films lists every movie the project has made, with the launch each came from; two play side by side, a picture at a time. |
| Agents | What an agent is offered: the MCP server's tools and skills, asked of the installed server, and every method the game publishes with a form to call it. While the game runs, who is attached and what they call. |

**Pages in the scene.** *Map* is the whole city, from twenty kilometres across down to the collision shapes round the player's feet, with the places to go, what is loaded, and a line of the day with its storms to drag the time along. *Pose* shows the player character as a wireframe from four sides, live or taken a step at a time, with numbered key poses. It reads and writes the format of `Tools/Skills/animation-blocking`, and makes that tool's review page. *Fight* has both sides of a fight, every move's phases on one line of time with the current one moving along it, and what she is watching.

**The stage.** A stage is a file of things (`*.stage.json` in `OrraMetal/Game/Stages`; two examples ship in `Stage/Stages`). Nothing a stage can hold is listed in Studio: every kind is one of the engine's own structs, described by the compiler, so a field the engine gains appears by itself with its own name, default, limits and choices. What a struct cannot say about itself is a short note beside it in `Stage/*.hpp`, or a file in `Stage/Notes` for the engine's catch-all structs, such as what each slot of a rule's condition means for each kind. Starters to build from are files too (`Stage/Kit`, and the project's own beside its stages): keep any thing as a starter with Keep. A helper, `orra-stage`, runs the whole shot through the engine's real systems each time something changes: the automation director, camera rails and their automation, light rigs, the encounter choreographer, the rig builder, IK solver and keyed track, and the engine's model readers. Whatever happens on a stage is heard by every system by its name, so a guard reaching a mark can drop a light, swell the music and jolt the camera. The picture is a layout view drawn by macOS and says so: where things are and what they do is the engine's, how it looks lit is only the game's. The running game does not load a stage yet. A figure is a body the engine builds, for blocking somebody the engine animates. Nell is not built that way and is never shown through it.

**Fields on a stage.** The engine's systems share physical quantities through its field bus: how the air moves at a place, how wet a surface is, how warm it is, what the ground is made of, where it is. The stage has that bus. Any number of it can be laid over the ground as a layer and read under the pointer. A source holds one of the bus's own records over a region between two times, a deposit and an impulse put an event on it at a moment, and a probe reads all of it at one place through the shot. A source is read by the systems that sample that port and by nothing else: it moves no body and wets no cloth. The kinds, the layers and their units are read from the engine's records and listed nowhere.

**Who did what.** The timeline's row of events opens into one line for each system that said something, with what a step of it costs on this machine. A system says once what the events it raises are (`Recorder::says` in `Stage/Stage.hpp`), and Studio words and colours them from that. The inspector lists everything the engine recorded of the selected thing at the moment shown; a click on a value puts its curve on the timeline.

**The bench.** Most of the engine is not in this game. The bench runs opt-in parts of it by themselves, with live settings, drawings and charts: rigid bodies, jointed ones, routes by body size, a lens, film stock, sound in a room, sound made from motion, batches of fights. Nothing on it is a model of a subsystem; each lab drives the engine's own code. It is one small program that starts when something looks at it and ends ten minutes after the last client has gone. A lab is a header in `Bench/` with its settings, its results and its actions, and a line in `Bench/main.cpp`; Studio and the MCP server show whatever is there.

**The manual and the notes.** The engine's guides read as pages, in the order the manual's index gives, with their diagrams, formulas and charts drawn, and module names that open the module. The project's own notes follow them in folders that open: the architecture, the migration ledger, the enemies, the city, the lighting research. A link leads to whatever it names, whether that is a guide, a system, a graph, a film or a file. Finding in the guides searches every section of all of it.

**Presets.** The active ones are a list to drag into order, with what they disagree on and who wins. One that would stop the game from starting cannot be turned on, and says why.

When the game is launched with Studio's panels, the same editors continue inside the game's own window, over its picture, and the app window steps aside until the game stops. Both read and write the same place (`Saved/OrraMetal/Studio/session.json`) and the same unsaved drafts, so nothing is lost going from one to the other.

**Nothing the game publishes is listed in Studio's code.** For each owner of methods (`camera`, `render`, …), a method that takes nothing becomes read-outs, `<owner>.set` becomes editable fields with the limits in its schema, and the rest become actions. Entities and their components come from `entity.list`, `entity.get` and `component.types`. Bind a new method or describe a new component in the game and it appears.

**Edits are drafts until published.** Changing a graph or a table edits a working copy kept under `Saved/OrraMetal/Studio/Drafts`; each change can be undone (⌘Z), and a dragged value is one step. Only the bytes of the value touched change, so a hand-formatted file keeps its shape. Publishing (⌘S) goes through the engine's own tools under the build lock: a graph is validated, traced and written together with its generated code, a table is validated and cooked. It is refused when the file changed on disk meanwhile, and also when the compiler would no longer write that item's generated code the way it is on disk — then something else has moved the compiler or the generated files, and the table or graph is marked "cannot publish" until they agree again. Config files are plain saves.

**Relaunch to apply settings.** The direct Metal launcher, Studio and the MCP server use the same project registry. Studio writes partial files under `OrraMetal/Game/Overrides`, mirroring the source path from `Engine/Config` or `Game/Config`. The project chooses presets in `Game/Overrides/Game/Config/Runtime/studio_profiles_config.json` relative to `OrraMetal`. Directory presets and catalog entries apply in the order shown under Active. Project overrides win over presets. A caller's `ORRA_CONFIG_OVERRIDES` takes precedence over both. The loaded-at-launch indicator identifies modules in the running session. Play and recording keep that session's values until the next launch. While the game runs, a bar over the Systems editor says which modules a relaunch would read differently, and names any setting that would stop it.

The typefaces are Roboto, the Unreal editor's, bundled under the Apache licence in `Resources/Fonts`. Droid Sans Mono is read from an installed Unreal Engine when one is present and is not copied here, because the copy Unreal ships carries a notice that forbids copying; without it the system's monospaced face is used.

## The MCP server

`.mcp.json` at the repository root registers the server as `orra`. Claude Code asks once whether to enable it.

| Tool | What it does |
|---|---|
| `status` | The game, the machine's lock, recent jobs, and the next useful step |
| `search` | Code mode: runs a JavaScript function against `spec`, the catalog of methods, topics, tools, skills, tests, data and every engine module |
| `execute` | Code mode: runs a JavaScript function that calls the game as `orra.<owner>.<verb>({...})` |
| `capture` | The current frame as an image, plus the path of the full-size PNG |
| `build`, `test`, `launch`, `stop`, `job` | Work that goes through the shared job lock |
| `settings` | Reads and changes the project's settings and its preset stack, with the engine's own limits |
| `graph` | Checks, traces and publishes a node graph, and gives the code it compiles to |
| `bench` | Runs opt-in engine systems without the game |
| `stage` | Lists, reads, changes and performs a stage: the same typed edits Studio makes, and what the engine did with the result |
| `camera_set`, `sim_step`, … | One tool per engine method, generated from the running game's catalog |

**Dynamic tools.** The last row is not written anywhere in the server. While the game runs the server reads the game's method catalog and offers each method as a tool with the game's own schema; when the game starts or stops it tells listening clients that the list changed.

**Code mode.** `docs.find` and `docs.read` search the engine's manual and the project's notes by section from inside a script. Scripts run in a separate worker process with JavaScriptCore: no files, network or timers, only the functions bound for that call. The worker also enters a system sandbox that denies the network, file writes and starting programs. A script is stopped at its time limit or at 768 MiB.

**Skills.** The server implements the MCP skills extension and serves the skills in `Skills/` here and in `Tools/Skills`, each file with its SHA-256 digest.

**Protocol.** Revision 2026-07-28 (per-request metadata, `server/discover`, `subscriptions/listen`, the skills and tasks extensions), and the earlier `initialize` handshake on the same connection. Builds, tests and launches return MCP tasks to clients that declare the tasks extension.

While developing the server, start Claude Code with `MCP_PROTOCOL_NEGOTIATION=auto` so it asks the server which revision it speaks every time.

## Checks

```sh
OrraMetal/Studio/build.sh --test                                   # Swift tests + C++20 OrraMcpServerTest
Tools/orra test                                                    # native C++20 test runner (Stage, MCP, bind, engine suites)
Tools/orra lock -- /bin/bash -c 'bash OrraMetal/build.sh Saved/OrraMetal/RemoteProtocolTest && Saved/OrraMetal/RemoteProtocolTest'
Tools/orra lock -- /bin/bash -c 'bash OrraMetal/build.sh Saved/OrraMetal/StageDirectorNativeTest && Saved/OrraMetal/StageDirectorNativeTest'
"Saved/OrraMetal/Studio/Orra Studio.app/Contents/MacOS/OrraStudio" --probe /tmp/probe.json
"Saved/OrraMetal/Studio/Orra Studio.app/Contents/MacOS/OrraStudio" --editor graphs --picture /tmp/studio.png
```

`--probe` works the app as a hand does: it finds the controls, sends real mouse events at them, looks at what changed and writes it down. With `ORRA_STUDIO_PROBE=FILE` in the game's environment the panels inside the game do the same to themselves, with the game's own handling of the mouse in the way. A new control belongs in it when nothing else would show that it does not answer.

The last line opens the app in one editor, saves a picture of its own window and quits; `--open EDITOR:KIND:KEY` starts on one thing. While the game runs with Studio's panels, the `studio.picture` method does the same for the game window. Windows opened either way stay behind the others, ignore the mouse and close by themselves.

**Drawing costs frames.** Inside the game the panels are drawn on the game's main thread. Every store is `@Observable`, so a view is drawn again only for what it reads: read a value where it is shown and not higher up, set a property only when it changes, and read what a `Canvas` draws in the view that holds it. Nothing over the picture is blurred, since that alone took five of the game's thirty frames a second. Measured at 1600 by 900 on 16 December 2026: 29.3 frames a second with the panels hidden and 28.4 with them shown.

## Layout

| Path | Holds |
|---|---|
| `Sources/OrraKit` | JSON and in-place JSON edits, the socket client, the workspace, jobs, the systems catalog, the engine-tools client, and the questions asked of `Tools/orra` and the MCP server |
| `Sources/OrraScript` | The code mode worker and the host that runs it |
| `MCP` | The pure C++20 MCP server (`orra-mcp`) |
| `Sources/OrraStudioUI` | The shell, every editor, the inspector and the live model |
| `Sources/OrraStudioOverlay` | The library the game loads to show Studio in its window |
| `Sources/OrraStudio` | The app |
| `Bench` | The bench: one C++ program, a header for each lab |
| `Stage` | The stage host: one C++ program, a header for each engine system it performs, with example stages, starters, notes and a model |
| `Engine/CLI/OrraCli.mm` (`Tools/orra`) | Pure C++20 CLI for graph authoring (`orra graph serve`), resource compilation (`orra resources`), lint, mirror, presets, and lock |
| `Skills` | Skills served over MCP |
| `Tests` | Swift unit tests (`OrraMetal/Studio/Tests/*.swift`) |

Only `Bench` and `Stage` include engine headers, and nothing has a dependency outside the macOS SDK. To put another engine system on the stage, write one header in `Stage` with a `describe` and a `System` and name it in `Stage/Perform.hpp`; Studio and the MCP tool need no change. To add something tools can call, see the `extending-the-remote-api` skill.
