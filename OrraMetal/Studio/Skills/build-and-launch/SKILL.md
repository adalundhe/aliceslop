---
name: build-and-launch
description: "Use when building the Saint Orra game, running an engine test or test suite, starting or stopping the game, checking repo health, or working out why a job is waiting or failed. Covers the shared job lock, build/test/suite/dag/shaders/launch/stop/job MCP tools, ENGINE_CPP_TEST_NAMES and ENGINE_MM_TEST_NAMES, Tools/orra check/doctor/lint, and what needs a rebuild or relaunch."
---

# Building, testing and launching

## One heavy job at a time

This machine runs one heavy job at a time: a build, a test run, a capture or the game itself. Every such job takes a shared lock through `Tools/serial-unreal.py` and waits its turn. The orra tools do this for you. Other people and agents use the same lock, so a job may wait several minutes before it starts.

The status tool shows the lock (`machine.lock`), how many jobs are waiting (`machine.jobsWaiting`), and the jobs this server knows about. Never start a build, test or game outside these tools or the project launchers; a second heavy job running beside the first is exactly what the lock exists to prevent.

## The tools

| Tool | What it does |
|---|---|
| status | The game, the lock, recent jobs and the next useful step |
| build | Builds the game and its shaders |
| test | Builds and runs one test program from `OrraMetal/tests` |
| suite | Runs grouped engine/game test suites (`ENGINE_CPP_TEST_NAMES`, `ENGINE_MM_TEST_NAMES`) serially under the lock |
| dag | Runs incremental `orra-dag` plan, validate, build, tag, diff, or statistical A/B jobs |
| shaders | Inspects shader recipes, checks `FeatureShaderGraph` cartridges, and draft-compiles unsaved graphs |
| launch | Starts the game with remote control on |
| stop | Asks the game to quit, or cancels a job |
| job | A job's state and the end of its log |

build, test and launch wait a short while for a result. If the work is still going they return a job id; pass it to the job tool. Clients that support MCP tasks get a task instead and poll that.

## Build

`build` runs `OrraMetal/build.sh`. The launcher checks compiled content and refuses stale or partial products. If provenance fails, inspect the job log and fix the reported input before retrying.

A failed build returns the end of the compiler output. Fix the first error; later ones often follow from it.

## Test and pre-flight checks

`test` passes one program target to `OrraMetal/build.sh` and runs it only after the build succeeds. Give its name, such as `RemoteProtocolTest` or `OrraEngineFullIntegrationTest`. Engine test targets in `OrraMetal/Makefile` split into pure C++20 suites (`ENGINE_CPP_TEST_NAMES`) and Objective-C++/Metal 3.1 suites (`ENGINE_MM_TEST_NAMES`); use the `suite` MCP tool for multi-target runs and `dag` for changed-only incremental test planning (`orra-dag test --changed`). The search tool lists every registered target:

```js
async () => spec.tests.filter(name => /Remote|Water|Studio/.test(name))
```

A test passes when its process exits with status 0. The tool returns the end of its output either way.

Before starting a heavy build or test run, run fast offline checks through `Tools/orra` (no heavy lock needed):

```bash
Tools/orra doctor    # verify toolchain, lock health, configs, and workspace boundaries
Tools/orra lint      # strict RFC 8259 JSON, mirrored config, and header checks
Tools/orra check     # combined fast pre-flight verification
```

## Launch and stop

`launch` uses `Play Saint Orra Metal.command` under the shared lock. It builds and verifies the game, records the build ID and waits for the control socket. A window appears on the user's screen. Studio and MCP share the same active or queued game session. Launch options apply when a new session starts.

- `session`: `review` (the default) does not save, has no audio and allows moving between places. `campaign` is normal play.
- `width`, `samples`, `rays`, `lighting`: render settings.
- `site`, `inspect`, `climate`: where and how a review session starts. `inspect` also compiles the inspection views, which `render.set` cannot switch to otherwise.
- `studio`: show the Orra Studio panels in the game window.

The game holds the job lock for as long as it runs. Builds and tests cannot start until it stops, so stop it before building. `stop` asks it to quit and, if it does not answer, ends the process this server started.

## What a change needs

| Change | Takes effect |
|---|---|
| Camera, exposure, view, pause, place | At once, through the engine methods |
| A launch option | After `stop` and a new `launch` |
| C++, Metal or Objective-C++ source | On the next `launch`, which includes the build |
| A resource table in `OrraMetal/Resources` | Publish the table, then `launch` |
| A node graph in `OrraMetal/Game/Graphs` | Publish the graph and its generated files, then `launch` |

Studio's graph and resource editors publish through the engine's compilers under the job lock. The project build also prepares authored content and checks it when recording the build ID.

## When something is stuck

- **A job stays queued:** another job holds the lock. status shows how many are waiting. Wait, or cancel yours with `stop` and its job id.
- **launch returned a job id and the game never came up:** read the log with the job tool. A game that ended before answering reports that there.
- **The game stops answering:** `stop` ends it. Then launch again.
- **Engine tools are missing:** they are listed only while the game runs. Check status.
