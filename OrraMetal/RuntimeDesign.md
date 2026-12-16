# Saint Orra runtime

## Which object owns what

A **Resource** is a read-only C++ record with a 128-bit identity. An **Instance** holds a pointer to that record and the mutable state specific to one use. An **Entity** is an eight-byte index and generation. A **Component** is a typed record attached to a live entity in a registry. An instance can live inside a component. A shared resource never owns a running motor, a weather age or a player's current location.

| Question | Owning code |
| --- | --- |
| Which content defines this? | [Resource.hpp](Resource.hpp), [portable declarations](../AliceSlop/Source/AliceSlop/OrraResources/OrraResource.h), [resource compiler](Resources/compile.py) |
| Which live object should receive this request? | [Entity.hpp](Entity.hpp), [Residency.hpp](Residency.hpp) |
| Can the requested change run and why might it fail? | [Effect.hpp](Effect.hpp) and the component’s request, failure and service types |
| What needs a wakeup? | [PlayerSchedule.hpp](PlayerSchedule.hpp) and [MotionEvents.hpp](MotionEvents.hpp) |
| What can run concurrently? | [Jobs.hpp](Jobs.hpp), local job producers and their immutable inputs |
| Which behavior is authored? | [Graph authoring](Graph/README.md) and its generated functions |
| Where is a wall or a start mark? | [StaticTile.hpp](StaticTile.hpp), [City.hpp](City.hpp) and [StartMark.hpp](StartMark.hpp) |

### Content

The editable collection declares ordered fields, named resources and permanent UUIDs. Preserve the UUID when renaming an existing resource. Assign a new UUID for an independent resource. The compiler checks field coverage, finite values, ranges, duplicates and identity collisions. The schema identity depends on the field layout. A binary ORR1 collection has a versioned header, schema UUID, row count and stride, ordered rows keyed by UUID and a CRC32. The native tables are made by decoding that binary. Floating-point constants therefore carry exactly the packed values. Lookup uses the sorted identities. A portable collection shares declarations with the other runtime.

Compiled assets enter [build provenance](Provenance.py) alongside authored inputs, generator code and generated headers. Editing a generated file alone will fail a consistency check or be superseded at the next cook. The native tables have static lifetime. Dynamic resource unloading and replacing a hot binary in a running simulation are outside this implementation. The [UUID specification](https://www.rfc-editor.org/rfc/rfc9562.html#section-4) describes the byte layout. [Section 5.5](https://www.rfc-editor.org/rfc/rfc9562.html#section-5.5) informs the name-based scheme for schema identities.

### Entity dispatch

The registry owns dense component storage. A binding maps a persistent encounter identity to a live handle. Destruction retires that generation. Components are installed on residency and queried by type. The immutable sender describes the request and the registry is supplied at evaluation. Only an attached receiver in the declared component list can participate. Each receiver sees the preceding result in declared order. The type slot used for locating storage has no effect on execution order. Unhandled requests, stale targets and domain failures are distinct. A request can require every receiver.

The player’s [facial contact](FacialContact.hpp) is a compact worked example. The request carries a proposed face and a performance sample. The receiver requires a fitted contact surface and validates its bounds. The caller evaluates the resulting effect and uses the returned pose. Missing or invalid data produces an explicit error. Multiple callers can build or combine descriptions before supplying their immutable services. Effects only become messages through `Entity::send`. A local motion journal records already committed changes. It never invokes a receiver.

The model draws on [Effect v4 onboarding](https://effect.website/docs/v4/onboarding) and [the Effect type](https://effect.website/docs/v4/getting-started/the-effect-type). The three public types are success, error and required services. In C++ the compiler also retains the concrete callable type. `map`, `mapError`, `flatMap`, `zip`, `provide` and `recover` compose the description. Use pure value-returning handlers and commit once on the owning simulation. A C++ closure can still capture a mutable reference. The language cannot prove that every future handler follows the contract.

### Time and concurrency

An input timeline orders commands and replay. Active contacts, inertia and pose projection share local fixed intervals where the integration needs them. The camera and iris use value changes and deadlines. Sleep cancels work until a relevant value changes. A station cut clears positional history while preserving effort and consumed reply identity. The 960-sample Listening take belongs to the character and stays independent of cloth solver activity. Rendering a fractional sample cannot seek that local performance.

Static parcel data uses signed, half-open one-metre cells. Immutable scenery and markers carry no actor update cost. Parallel work receives read-only input with disjoint output slices. Only completed results should be published, in deterministic owner order. Nested dispatch runs inline to avoid recursively expanding the pool. Actor simulation, sweeps and GPU recording still have serial dependencies. Calling an old draw description an actor does not confer gameplay identity. The main runtime still owns aggregate rig and encounter state, so migration of every object to component-owned state is incomplete.

### Validation

[EntityTest](tests/EntityTest.cpp), [PlayerScheduleTest](tests/PlayerScheduleTest.cpp), [EventsTest](tests/EventsTest.cpp), [TileTest](tests/TileTest.cpp), [GraphTest](tests/GraphTest.py) and [ProvenanceTest](tests/ProvenanceTest.py) exercise identity, typed delivery, scheduling, static keys, native output and input tracking. The AC94local run measured 5,400 unchanged samples without another observation and 100 observations across 1,000 changing samples. Grouped input and snapshot state agreed. These checks do not measure live frame pacing or final material quality.
