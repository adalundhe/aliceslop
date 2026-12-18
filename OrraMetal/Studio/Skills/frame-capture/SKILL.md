---
name: frame-capture
description: Use when a picture of the running Saint Orra game is needed, for looking at a result, comparing two settings or recording evidence. Covers the capture tool, repeatable shots, camera cuts, views and exposure, and where capture files go.
---

# Capturing frames

## One frame

The capture tool returns the frame the game is presenting, scaled for reading, together with the path of the full-size PNG. It is the game's own render target, so Orra Studio's panels are never in it.

The game draws nothing while its window is hidden or minimized. A capture then fails and says so; ask the user to bring the window forward.

## A repeatable shot

A moving scene gives a different frame every time. Pause first, place the camera with a cut, give the picture a moment to settle, then capture:

```js
async () => {
  await orra.sim.pause();
  await orra.camera.set({ yaw: 3.1, pitch: 0.1, cut: true });
  await orra.sleep({ seconds: 0.5 });
  const shot = await orra.frame.capture();
  await orra.attach({ path: shot.path });
  await orra.sim.resume();
  return shot;
}
```

`cut: true` tells the renderer the view jumped, so it does not blend the new picture from the old one. Frames keep drawing while the simulation is paused, which is why the short sleep is enough for the picture to settle.

To compare two settings, hold everything else still: same pause, same camera, change one thing, capture again.

## Views and exposure

`render.get` reports the current view, the views that can be switched to, and the exposure. `render.set` changes them:

```js
async () => {
  const before = await orra.render.get();
  await orra.render.set({ stops: 1 });            // one stop above the reference exposure
  const bright = await orra.frame.capture();
  await orra.render.set({ compensation: before.compensation });
  return { views: before.views, bright: bright.path };
}
```

Most inspection views are compiled only when the game is launched with the `inspect` option. `render.set` says so when asked for one that is missing; stop the game and launch it with `inspect` set to that view.

Put the exposure and view back when finished. Someone else may be looking at the same game.

## The whole window, panels included

`frame.capture` is the game's picture alone. When Orra Studio's panels are in the game window, `studio.picture` saves the window as the person at the keyboard sees it, and the `studio_picture` tool returns that picture inline. `studio.arrange` shows an editor, opens one thing in it and shows or hides the panels, which is also a way to point the person at something:

```js
async () => {
  await orra.studio.arrange({ editor: 'graphs', open: { editor: 'graphs', kind: 'graph', key: 'OrraMetal/Game/Graphs/Mantle.json' } });
  return orra.studio.picture();   // { path }, written a moment later
}
```

Both need Studio attached: launch with `studio` on, or call `studio.open`. Without it `studio.picture` says so.

## Where the files go

Captures are written to `Saved/OrraMetal/Remote/Captures`, and the game keeps only the most recent few. Copy any picture worth keeping. In this repository, results meant for the user to look at belong in `Previews/`.

`await orra.attach({ path })` adds a picture to an execute result, up to 8 per call. It accepts image files under `Saved/OrraMetal` and `Previews`.

## What a still cannot show

A frame shows one instant. Motion, timing, flicker and foot contact need the frames either side of it, at full speed. For animation work follow the project's review rules in `AGENTS.md`; a capture is evidence of a pose, not of a movement.
