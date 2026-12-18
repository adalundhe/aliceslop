---
name: city-and-weather
description: "Use when moving around Saint Orra's city, choosing a place, time of day or weather for a shot or a test, checking what is loaded around the player, or finding where something stands. Covers the map of districts, places, storms and the clock, probing ground/water/air and collision shapes, plus cross-references to WorldAndWeatherStudio and frontier-weather-and-openworld."
---

# The city, its clock and its weather

Distances are in metres on the map and centimetres everywhere else. X runs one way and Y to the right of it. The window title and the city's source disagree on which way is north, so use axes and never compass points.

## Where things are

```js
async () => (await orra.world.places()).places.map(p => [p.place, p.name, p.kind, p.district, p.position])
async () => orra.world.map({ columns: 160, rows: 120 })       // the whole city, one character a cell
async () => (await orra.world.parcels({ limit: 20 })).parcels  // what is in memory, nearest first
```

`world.goto({ place })` moves the player, in a review session that is not recording. The map never changes within a build, so read it once. One reply holds 19,200 cells; for one cell to a 50 metre parcel, read strips with `yM`, `depthM` and `rows`.

## Time and storms

The day is 4,320 seconds long and starts at 23:00, so an hour lasts 180 seconds and noon is 2,340.

```js
async () => {
  const { tracks } = await orra.weather.tracks();
  const next = tracks[0];
  await orra.weather.set({ clockSeconds: Math.max(0, Math.floor(next.startsSeconds) - 4) });   // just before it arrives
  return next;
}
```

`weather.set` needs a review session. The sky changes at once. Water, snow and loose things on the ground stay as they were and adjust as time passes; go to a place again to rebuild the ground for the new hour. The same clock can be given at launch as `climate`.

## What is at a point

| Ask | For |
|---|---|
| `world.probe({ x, y, z })` | District, floor, whether she can stand, the climate there, the film of water on the street |
| `world.grid({ x, y, z, stepCm, columns, rows })` | The same over a small area: floor, ceiling, room to stand, air and wind |
| `fluid.at({ x, y, z })` | Depth, current, temperature and salt of open water |
| `physics.pick({ fromX … toZ })` | The first collision shape a line meets, and the entity it belongs to |
| `physics.shapes({ radiusCm, kind })` | The shapes round the player, for checking where an obstacle really is |

Walls exist only near the player. `world.grid` writes `?` where they are not loaded, which is not the same as no room.

`fluid.balance` accounts for every litre of rain since the last `world.goto`. Its `errorM3` values should stay near zero; one that grows is a leak in the simulation.

## Engine-level weather and open-world (`WorldAndWeatherStudio`)

The methods above control Saint Orra's live city simulation. For OrraMetal's engine-generic Frontier weather, precipitation, snow deformation, lightning, hydrology, landscapes, biomes, foliage, desire paths, and `PhysicalFieldBus` coupling (`WorldAndWeatherStudio`, `stampTraversal()`), see the `frontier-weather-and-openworld` skill or explore them offline on the bench (`bench { lab: "weather", settings: true }` and `bench { lab: "openworld", settings: true }`).
