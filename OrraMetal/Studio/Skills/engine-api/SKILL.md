---
name: engine-api
description: Use when driving, inspecting or testing the running Saint Orra game through the orra server. Covers the code mode tools search and execute, how engine methods are named and called, pausing and stepping the simulation, moving the camera and the player, and reading errors.
---

# Calling the running game

The game publishes its own remote API. The orra server hard-codes none of it: the tools named like `camera_set` and the functions under `orra.` in the execute tool are generated from the catalog the running game sends. Read the catalog to learn what exists. A method added to the game shows up here with no change to the server.

## Find a method

The search tool runs a function against `spec` and changes nothing.

```js
async () => spec.methods.map(m => `${m.name} [${m.access}] ${m.summary}`)
async () => spec.methods.find(m => m.name === 'input.move').params
```

Each method has a name of the form `owner.verb`, a one-sentence summary, an access level (`read`, `write` or `destructive`) and a JSON Schema for its parameters. The schema carries the real limits, such as the camera's pitch range, so read it before choosing values.

When the game is not running, `spec.game.catalog` is `saved` and the methods are those of its last run. That is enough to plan with. Calling them needs the game: see the build-and-launch skill.

## Call a method

Three routes reach the same method. Use whichever fits.

| Route | Form | Good for |
|---|---|---|
| Engine tool | `camera_set` with arguments | One call |
| execute | `await orra.camera.set({ yaw: 3.5 })` | Several calls, loops, reading then acting |
| execute by name | `await orra.call('camera.set', { yaw: 3.5 })` | A name held in a variable |

Every function takes one object of named parameters, even when there is only one. `orra.sim.step(12)` is refused; `orra.sim.step({ ticks: 12 })` is right. A method with no parameters is called with nothing.

A failed call throws an `Error`. Its message starts with the method name and says what to change, for example `camera.set: params.pitch must be at least -0.72 and at most 0.98`. `error.code` holds the engine's code: -32602 for bad parameters, -32001 when something is unavailable right now, -32002 when the method is busy, -32003 when it is refused.

Destructive methods are refused inside execute. Each has a tool of its own, so that it is asked for by itself.

## Hold the simulation still

The simulation runs at 120 ticks a second. Frames keep drawing while it is paused, so the camera can move and frames can be captured.

```js
async () => {
  await orra.sim.pause();
  const before = await orra.player.get();
  await orra.sim.step({ ticks: 120 });   // exactly one second of simulation
  const after = await orra.player.get();
  await orra.sim.resume();
  return { before: before.position, after: after.position };
}
```

`sim.step` runs an exact number of ticks and pauses again. Ticks run no faster than real time, so 120 ticks take about a second, and one step may be at most 1200 ticks. A script has no timers; use `await orra.sleep({ seconds: 0.5 })` to let real time pass.

## Move things

- **Camera:** `camera.get` and `camera.set`. Pass `cut: true` when jumping to a new view, so the picture does not blend from the old one.
- **Player:** `input.move` walks or sprints for a number of seconds, `input.press` performs an action, and `input.release` lets go of everything held. They act through the same input path as the keyboard and controller, so what happens is what a player would get. Read the result with `player.get`.
- **Places:** `world.places` lists them and `world.goto` moves the session to one. Moving works in review sessions only.
- **Picture:** `render.get` and `render.set` change exposure and the view. See the frame-capture skill.

## Limits

- A script stops after `timeout_seconds` (30 unless set, 120 at most). Calls already made stay made.
- A result over about 6,000 tokens is cut and marked. Return the fields that matter instead of whole objects.
- `await orra.attach({ path })` adds an image the game wrote to the result, up to 8 per call.
- The game draws nothing while its window is hidden or minimized. Captures and steps then fail and say so.

## Share the game

The person at the keyboard may be using Orra Studio in the same game at the same time, and sees each call in its activity feed. Leave things as they were found: resume after pausing, restore the exposure and view, and release held input.
