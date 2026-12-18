---
name: recording-takes
description: Use when a movie of the running Saint Orra game is wanted, when a take must be repeatable, or when finding or comparing films the project has already made and what produced them. Covers starting and stopping a recording, what the game does while it writes one, and where films and their receipts go.
---

# Recording takes

A recording keeps the inputs of every tick and draws the movie from them afterwards, at 60 pictures a second whatever the live rate was.

```js
async () => {
  await orra.world.goto({ place: 4 });
  const take = await orra.take.start();
  await orra.input.move({ forward: 1, side: 0, seconds: 3 });
  await orra.sleep({ seconds: 4 });
  await orra.take.stop();
  return take.movie;                       // where the movie will be
}
```

For anything longer than a script may run, start it, act, and stop it in separate calls.

- The session must be a review one. Moving the player, changing the clock and turning lamps are refused while it records, because they would not be in the replay.
- `take.stop` answers first. Then the game draws and encodes every picture and answers nothing until it has finished, which can take minutes. `written` in `take.status` is true once the file is whole.
- It stops by itself after `limitSeconds`.
- Plan the camera before starting. Orbiting it is part of the take.

## Films already made

Movies are under `Previews` and `Saved/OrraMetal`. Each one the game made names its launch: the build, the options and the take it was drawn from are in receipts under `Saved/OrraMetal/Shots` and `Saved/OrraMetal/Takes`, by hash. Orra Studio's Runs, Films page reads them, steps through pictures, and plays two films side by side.

Put results meant for people in `Previews`. Keep the previous version of a comparison, and never overwrite a film you did not make.

For comparisons with the Blender references use the project's own scripts and rules in `AGENTS.md`. Frame rates, dry fixtures and compression have to match, and a take made here by hand does not meet them.
