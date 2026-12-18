---
name: extending-the-remote-api
description: Use when adding or changing an engine method or event topic that tools and Orra Studio can call, when a needed control is missing from the catalog, or when a component should show in the entity inspector. Covers where bindings live, how a method is declared and answered, how Studio draws it, describing components, deferred replies, topics, naming and how to verify the result.
---

# Extending the remote API

Orra Studio and the orra MCP server are two clients of one protocol. Add a capability once, in the game, and both get it: the server turns every published method into a tool and a code mode function without being changed.

## Where things live

| Path | Holds |
|---|---|
| `OrraMetal/Engine/Remote/Json.hpp` | The JSON value, parser and writer |
| `OrraMetal/Engine/Remote/Protocol.hpp` | Methods, topics, schemas, error codes, the registry |
| `OrraMetal/Engine/Remote/Server.hpp` | The socket, clients, queueing, `rpc.*` methods |
| `OrraMetal/Engine/Remote/Values.hpp` | How values are written: rounding, vectors, 64-bit numbers, UUIDs |
| `OrraMetal/Engine/Remote/Inspect.hpp` | The component catalog: describing component types so entities can be listed and read |
| `OrraMetal/Game/Runtime/Remote.hpp` | The game's core methods and topics: simulation, input, camera, picture, places |
| `OrraMetal/Game/Runtime/RemoteViews.hpp` | Read-outs and review controls for the game's systems: weather, lighting, physics, streaming, pacing |
| `RemoteWorld.hpp`, `RemotePhysics.hpp`, `RemoteCharacter.hpp`, `RemoteTools.hpp` beside it | The city and its clock; collision, water and sound; the player's figure, muscles and fights; render passes, recordings and settings |
| `OrraMetal/Game/Runtime/Inspect.hpp` | The game's component descriptions, and `component.types`, `entity.list`, `entity.get` |
| `OrraMetal/tests/RemoteProtocolTest.cpp`, `RemoteInspectTest.cpp` | Tests for the engine files |

Engine files must not name anything from the game, and must not include from `Game/`. Game methods belong under `Game/Runtime`.

## How Studio draws a method

Studio has no list of systems. It groups methods by the part of the name before the first dot and draws each group as one system in the Scene editor:

- A `read` method that takes nothing is a read-out. Studio asks for it every second or two while that system is selected, so keep it small and cheap. Its members become rows; a nested object becomes a group.
- `<owner>.set` is the system's editable fields. Each parameter becomes a field with the limits in its schema, filled from the member of the same name in `<owner>.get`. Make every parameter optional and answer with the same shape as `<owner>.get`.
- Anything else is an action. One that takes nothing is a button; one with parameters is a form.

A list or a costly statistic should take a parameter, such as an optional `limit`. That makes it a form someone runs, not something polled. Studio's form sends numbers, text and booleans, so give a method scalar parameters (`x`, `y`, `z`, not an array).

A `read` method whose every parameter is optional and whose answer holds a list of records is also drawn as a table on its system's page in the Systems editor, refreshed every few seconds. A number in that table can be changed where it stands when the same owner publishes a `write` method that takes the record's `id` and a parameter named like the column: `lighting.lamps` lists `id` and `valve`, and `lighting.lamp.set` takes `id` and `valve`, so the valve column is a slider with the parameter's limits. Give a record `"adjustable": false`, or the whole answer `"editable": false`, where a write would be refused; those stay read-only.

The same method also appears in the inspector of the entity it is about. Say in the description of `id` which list it comes from, as in "The lamp's id from lighting.lamps." Studio looks the selected entity up in that list, by an `id` one of its components carries or by a `positionCm` equal to the entity's own, and offers the method for the record it finds. A parameter the record already has becomes a field to set; a method whose parameters it does not have becomes a form with a button.

A member name carries its unit as a suffix, and Studio shows the unit beside the value: `Cm`, `Mm`, `Cmps`, `Mps`, `Mps2`, `Seconds`, `Ms`, `Hz`, `Rad`, `Deg`, `Kg`, `KgM3`, `C`, `Bytes`.

## Answers that are drawn

Studio draws these members of any answer, from the game or from the bench, and shows the rest as values.

| Member | Form |
|---|---|
| `charts` | `[{ title, x, y, series: [{ name, points: [[x, y], …] }] }]`, at most five series a chart |
| `figure` | `{ unit, marks: [{ shape: "area" or "line" or "dot", tone, name, points }] }`, flat and to scale. Tones are `ground`, `solid`, `glass`, `quiet`, and `first` to `fifth` for things told apart |
| `shapes` | The records of `physics.shapes`: `id`, `kind`, `shape`, `positionCm`, `halfCm`, `rotation`, `asleep`. The bench shows them in three dimensions |
| `swatches` | `[{ name, before: "#rrggbb", after: "#rrggbb" }]` |

## A lab on the bench

A subsystem the game does not use can still have controls. Write a header in `OrraMetal/Studio/Bench` with a class derived from `Lab`: `describe` lists its settings with their limits, `changed` works the results out again, `results` writes them, and `actions` adds anything else it can do. Add it to the list in `Bench/main.cpp`. Drive the engine's own code, keep to one thread, and finish in a few milliseconds: it runs beside the game. `OrraMetal/Studio/build.sh` builds it, and Studio and the `bench` tool show it without more work.

## Describe a component

Entities carry components by C++ type, and the registry keeps no names or field lists. A component shows in Studio only once it is described, in `inspect::describe` in `Game/Runtime/Inspect.hpp`:

```cpp
catalog
	.add<::orra::player::CameraMount>( "player::CameraMount",
									   "The height the camera follows the player at." )
	.resource( "Follow", []( const auto& part ) { return part.level.base; } )
	.field( "levelCm", schema::anyNumber( "The followed height, in world centimetres." ),
			[]( const auto& part ) { return rounded( part.level.state, 100. ); } );
catalog.tag<::orra::player::Locomotion>(
	"player::Locomotion", "Accepts the movement half of the player's command. It holds no data." );
```

- `resource` names the table the component's record comes from, which makes the record a link in Studio.
- Send positions with `centimetres`, 64-bit values with `wide`, UUIDs with `uuidText`, and keep fields flat.
- A reader names struct members, so renaming or removing a described member stops the build at its reader. Adding a member does not: the inspector simply does not show it until it is described. To find such gaps, compile `Game/Runtime/Runtime.mm` with `-DORRA_INSPECT_PINS -fsyntax-only`; the pins beside the descriptions then fail for any struct whose member count has changed.
- An entity is found only if it carries at least one described component.

## Declare a method

```cpp
methods.add( Method{
	"weather.set",
	"Sets the rain rate for the current place, in millimetres per hour.",
	Access::Write,
	schema::object( { { "rain", schema::number( 0., 80., "Millimetres per hour." ) } } ),
	schema::any(), [g]( const Json& params, Call& ) {
		g->setRain( static_cast<float>( params.at( "rain" ).number() ) );
		return remote::ok( Json::object().set( "rain", params.at( "rain" ).number() ) );
	} } );
```

- **Name:** `owner.verb`, lower case, with the system that owns the state as the owner.
- **Summary:** one or two sentences a stranger can act on, with units. It becomes the tool description.
- **Access:** `Read` changes nothing, `Write` changes live state, `Destructive` ends or discards something. Destructive methods are refused inside scripts.
- **Parameters:** built with `schema::object`, `number`, `integer`, `boolean`, `string`, `choice` and `list`. The server checks every call against the schema before the handler runs, so the handler can read values without checking them again. Give real limits; clients show them.
- **Reply:** `remote::ok( json )`, or `remote::fail( code, sentence )` with a sentence that says what to do next.

Handlers run on the game's main thread, between frames, from `Server::pump()`. They may touch game state directly and must return quickly.

## Reply later

When the answer depends on something that has not happened yet, such as the next drawn frame, take a ticket and reply when it has:

```cpp
[this]( const Json&, Call& call ) {
	if ( captureTicket_ )
		return remote::fail( remote::code::busy, "A capture is already waiting for the next frame." );
	captureTicket_ = call.defer();
	return remote::ok();   // ignored once deferred
}
// later, on the main thread:
server_->resolve( std::exchange( captureTicket_, 0 ), remote::ok( result ) );
```

Always resolve a ticket, including when the thing waited for cannot happen. `frame.capture` fails its ticket after two seconds without a frame, with the reason.

## Publish events

A topic is a named stream clients subscribe to. Declare it with a summary, then publish only when someone is listening:

```cpp
if ( server_->wanted( tickTopic_ ) )
	server_->publish( tickTopic_, payload );
```

Keep rates low. `frame.tick` is sent about ten times a second, not once a frame.

## Keep one owner

Expose state through the system that owns it. Read values from where the game already keeps them, and change them through the path gameplay uses; `input.move` goes through the same controls as the keyboard, so tools see what a player would. Do not add a second copy of a table or a separate way to move something.

## Verify

1. Build, then run the `RemoteProtocolTest` test if an engine file changed.
2. Launch, and read the new entry back: `async () => spec.methods.find(m => m.name === 'weather.set')`.
3. Call it with good and bad values. A bad value must come back as a sentence that says what to change.
4. Check that it appears as a tool (`weather_set`), in Orra Studio's search, and under its system in the Scene editor.
5. Run `xcrun clang-format --dry-run --Werror --style=file:OrraMetal/.clang-format` on the files changed, and `python3 -B Tools/check-config-mirror.py --check-boundaries`.
