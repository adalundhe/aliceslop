# Combat work in Saint Orra

Follow the [project rules](../../AGENTS.md) and [standalone engine rules](../AGENTS.md). Carry the user's directions below through every pass and agent handoff.

* Ask which shared system could cause an observed failure. Trace the source, state change, consumers and visible output. Reproduce the defect before tuning an individual profile. Test another configuration and a control that should stay unchanged.
* Continue research as the question changes. Reopen relevant primary evidence, add contrary findings, and update the [research index](README.md) with exact sources, sections or timestamps, limitations and the revision or experiment affected. Separate observations from gameplay choices and proposed work.
* Use typed events, local deadlines and bounded storage. Avoid a global combat tick or a polling listener for every character. Retain finite local steps for motion, muscle integration and moving contacts where intermediate states matter. Preserve original ownership, stable ordering, replay and save semantics.
* Keep the lightweight Entity and component design. Typed immutable composable effects implement message passing. Use the shared registry and effect framework. Hold static data in read-only UUID resources built from authored text. Give instances independent mutable state. Keep immutable scene tiles and markers out of the active body set. Use native graphs for editable decisions and retain stable source identities through generation and debugging.
