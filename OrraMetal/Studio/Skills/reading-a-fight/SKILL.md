---
name: reading-a-fight
description: Use when tuning or checking combat, parries, an encounter or the player character's movement in the running Saint Orra game. Covers the timing of every move, following a move tick by tick, the opponent's state, what the player attends to, muscles and fatigue, and recording her pose for review.
---

# Reading a fight

The simulation runs 120 ticks a second. Everything here is exact when the game is paused and stepped, and only roughly right while it runs.

## The moves as they are authored

```js
async () => (await orra.combat.moves()).moves.map(m =>
  ({ name: m.name, press: m.input, ms: Math.round(m.seconds * 1000), phases: m.phases.map(p => `${p.name} ${p.fromTick}-${p.toTick}`), afterHit: m.afterHit, afterMiss: m.afterMiss }))
```

Both ends of a phase belong to it. `cost`, `armsAbove` and `legsAbove` come from the record named in `resource`. A move that will not start is usually one her weaker arm or leg no longer has the capacity for: compare with `effort` in `player.get` and `capacity` in `player.muscles`.

## Following one move

```js
async () => {
  await orra.sim.pause();
  await orra.input.press({ action: 'cut' });
  const seen = [];
  for (let i = 0; i < 20; i++) {
    await orra.sim.step({ ticks: 6 });
    const { player, opponent } = await orra.combat.get();
    seen.push([player.move?.name, player.move?.phase, player.move?.ageTicks, opponent?.move]);
  }
  await orra.sim.resume();
  return seen;
}
```

`phase` is `offer` while a parry waits to be met, `play` through a strike, `answered`, `empty` or `interrupted` once it is decided. `resultTicks` counts from that moment.

## An opponent to fight

`world.apparitions` lists them and `world.summon({ type })` calls one, in a review session. In `combat.get` its `move.phase` is `call` while it strikes, `reply` while it can be answered, and `rest` between. `player.senses` says whom she watches, how imminent the blow is and from which side, and whether a parry now would face it.

`world.goto({ place: 0 })` sends it away again.

## Her body

`player.skeleton({ detail: 'hands' })` lists 69 named points and the lines between them once. `player.points()` gives where they are now in the same order, with whether each sole is planted. Axes are forward, right, up in centimetres. `player.muscles()` gives activation, fatigue and capacity left and right for 42 groups.

To review movement, take the points every few ticks with `sim.step`, turn them so that her first heading lies along x, and save them in the format of the `animation-blocking` skill. Orra Studio does this from the Pose page: Take a sequence, number the key poses, then Review page.

## Rules that hold here

- There is one model of exertion, in the simulation. Never add a second stamina count or a separate recovery to make a fight feel right.
- Her moves are authored records and resources. Change the record, rebuild, and judge it in play at full speed as well as step by step.
- Batches of simulated fights on the `bench` show whether a squad's numbers are fair. They use the engine's generic arena and not this game's apparitions.
