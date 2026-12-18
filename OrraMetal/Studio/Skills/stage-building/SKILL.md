---
name: stage-building
description: Use when laying out a scene for Saint Orra's engine, or changing one - cameras on rails, lights, people who walk to marks, posed figures, models, and what works any of them by place, by event, over time or from a signal. Covers the kinds a stage holds, how they hear one another, the typed edits that change a stage file, and how to read what the engine did with it.
---

# Building a stage

A stage is a file of things. Each thing is one of the engine's own structs. The `stage` tool performs the whole shot through the engine's own systems and says what they did. Nothing is drawn by the game, and the running game does not load a stage yet.

## 1. Look before adding

```
stage {}                                    the stages there are, and every kind
stage { kind: "people.rule" }               one kind: its fields, what each usually is, what it may name
stage { stage: "Courtyard" }                perform one: what is on it, what happened, what is wrong, what moved
```

The `stage` tool is called by itself, like `bench`. It is not part of code mode, which talks to the running game.

`kind` gives a kind's fields. Read these notes on a field:

| Note | Meaning |
|---|---|
| `default` | What the engine makes it. Leave a value out to keep this. |
| `enum` | The names it may be. They are the engine's own enumerators. |
| `x-ref` | It names another thing by id. `*` takes any name of your own. |
| `x-point` | A place in centimetres, Z up. |
| `x-time` | A moment of the shot in seconds. |
| `x-when`, `x-unless` | It means something only while another field has one of these values. |
| `x-as` | A slot whose meaning goes by another field. `roles` says what it is for each value. |
| `x-needs` | Only the running game feeds this in. On a stage it never comes true. |
| `x-file` | The path of a file, of one of these kinds. |
| `x-reach`, `x-cone`, `x-size`, `x-aim`, `x-end`, `x-level` | What shape the number is in the world: a distance, an angle about a way, a size, a way to point, a far end, a height. `unit` is its unit, and `from`, `about` and `past` name the fields it is measured by. |
| `x-recorded` | What a performance calls it, where the engine moves it on from what you set. |
| `minimum`, `maximum` | What the engine holds it to. It takes a number past these as the nearest it allows. |

## 2. The kinds, by what they are for

| For | Kinds | Joined by |
|---|---|---|
| A camera | `camera.rail`, `camera.camera` | The camera names its `rail` and what it attends to in `subject`. |
| Working a camera | `camera.lane`, `camera.zone`, `camera.marker`, `camera.rule`, `camera.binding` | Each works every camera, or the one it names in `camera`. |
| Light | `light.light`, `light.lane`, `light.zone`, `light.rule`, `light.binding`, `light.cue` | Each cause names its light in `targetRigId`, or none for all. |
| A light set by hand | `light.studio_light` | Of any of the engine's twelve types: a spot, a panel, a tube, a window of sky, a bounce card, a flag. It stays where it is put, and no cause drives it. |
| People | `people.path`, `people.mark`, `people.actor`, `people.beat`, `people.formation`, `people.pair`, `people.rule` | An actor starts on `initialPathHash` or for `initialMarkHash`. Rules send them. A formation keeps its members about a leader. A pair is two people in one act, such as a changing of the guard. |
| A posed body | `figure.body`, `figure.pose` | A pose names its `figure`, a moment, and goals for bones. |
| Things laid down | `world.object` | `file` is a `.glb`, `.gltf` or `.usda`. Without one it is its box. |
| Ground | `world.ground`, `world.terrain` | A brush cuts or adds: sphere, capsule (a tunnel), ellipsoid, box, crater. The surface the engine reports is drawn. |
| The whole show | `show.zone`, `show.landmark`, `show.marker`, `show.rule`, `show.lane`, `show.route`, `show.ducker`, `show.goal`, `show.cue`, `show.safety`, `show.clock` | These drive the 98 values the tool lists under `drives`. |
| Rehearsal | `try.signal`, `try.event` | Feed in a signal or raise an event at a moment, to see what answers. |
| Physical fields | `fields.velocityPressure`, `fields.surfaceLiquid`, `fields.thermalPhase`, `fields.porousSubstrate`, `fields.deposit`, `fields.impulse`, `fields.probe` | The engine's field bus. A source holds one of the bus's records over a region between two times. A deposit and an impulse are its two events, at a moment. A probe reads every port at its place in every frame. |

A source is read by the systems that sample its port and by nothing else. It moves no body and wets no cloth, so do not promise that it does.

A figure is a body the engine builds, for blocking somebody the engine animates. Nell is not built this way: do not stand one in for her.

## 3. Everything hears everything

What happens anywhere on a stage is heard everywhere, by name:

- A show marker, zone or cue raises its own id.
- A path point raises the name in `emitSignalHash`. An arrival at a mark raises the mark's id.
- A camera marker raises its `cueId`, or its own id when it has none.
- A `try.event` raises its `name` at its `seconds`.

So a rule in any system waits for a name, whoever raises it:

| To wait in | Write |
|---|---|
| `people.rule` | a condition of kind `ScriptedSignal` with `targetHash` the name |
| `light.rule` | `kind: OnNamedEvent`, `eventOrCueId` the name |
| `camera.rule` | `triggerKind: OnNamedEvent`, `sourceId` the name |
| `show.rule` | `eventKind` the kind of event, `sourceId` the name |

## 4. Change a stage with typed edits

```
stage {
  stage: "Yard at dusk", create: true,
  edit: [
    { length: 8 },
    { add: { kind: "people.mark", id: "door", name: "Door", values: { posCm: [400, 0, 0] } } },
    { add: { kind: "people.actor", id: "porter", values: { posCm: [0, 0, 0], initialMarkHash: "door", initialGait: "Walk" } } },
    { add: { kind: "light.light", id: "lamp", values: { rigKind: "StaticFixture", basePositionCm: [400, 0, 260], baseAimTargetCm: [400, 0, 0] } } },
    { add: { kind: "light.cue", id: "warm", values: { upFadeSec: 1, targets: [{ rigId: "lamp", targetDimmer01: 0.4, targetCctK: 2400 }] } } },
    { add: { kind: "light.rule", id: "greet", values: { kind: "OnNamedEvent", eventOrCueId: "door", action: "FireDmxCue", actionCueId: "warm" } } }
  ]
}
```

A stage made this way is a file in `OrraMetal/Game/Stages`. People see and change the same file in Orra Studio under Stage.

Nothing is written unless every step applies. The steps are `add`, `set` with a path such as `keys[1].value` (null puts a value back to usual), `rename`, `remove` and `length`.

A new entry of a zone's targets starts switched off in the engine's struct. Write `enabled: true` in it.

## 5. Read what the engine did

- `wrong` lists what the engine refused, with the thing and the field. Something with a wrong value is left out of the performance, so fix these first.
- `happened` is every event with its moment. If a rule did not fire, look for the event it waits on. Each is put down to the engine system that raised it.
- `moved` gives each value that changed as `[began, least, most, ended]`.
- `sample` gives exact numbers: `sample: [{ thing: "porter", value: "positionCm.x", at: [0, 2, 4] }]`.
- `thing` gives every value of one thing. A figure's bones are `j.<bone>.x`, `.y`, `.z`.

A camera's values are the engine's 21 camera parameters under their names with a small first letter, such as `focalLengthMm`. A light's are the fields of its state, such as `dimmerCommand01` and `colorTemperatureK`. A studio light's are its own fields as the engine holds them, with `subjectLux`, how much of it reaches what the shot attends to.

## 6. What a stage cannot tell you

- How it looks. The picture in Studio is a layout view drawn by macOS. Only the game's renderer shows a lit frame.
- What the senses, combat, weather or a node graph would feed a rule. Those conditions say `x-needs` and never come true here.
- Textures. The engine reads no image files, so a model has its materials' colours only.
