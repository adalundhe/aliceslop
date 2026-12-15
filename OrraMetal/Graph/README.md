# Saint Orra Graphs

Open [Open Saint Orra Graphs.command](../../Open%20Saint%20Orra%20Graphs.command) on the development Mac. This starts a loopback editor and opens its local address. Keep its terminal open while editing. Control-C closes the server and releases the native preview binaries. To choose a port or open it yourself, run `python3 -B OrraMetal/Graph/studio.py --port 8254 --no-open` from the project root.

## Try a performance

1. Select **GazeBlend**. Choose **Shift of attention** and scrub the two-second preview. The blink attenuates tracking while the attention signal stays high. Select the node that combines the signals. Follow its incoming connections to see which input actually changed.
2. Select **EffortExpression** and vary phase weights together. More than one layer can contribute. Each layer has its own attack and release time. Its designer chooses the expression for mixing the signals. There is no automatic normalization of overlapping effects.
3. Use **Save a copy** for experiments. Change a constant or connect an input to a calculation and route the result to an output. Check both the time trace and the native code. The focused view keeps the selected node and its neighbors together. Wider graphs can be panned or fitted in full.
4. Save only after the connections, types and preview make sense. Save validates the source and generated program under the project lock. An intervening edit causes a conflict. Reopen the current revision before merging work. A saved copy has its own identity and needs a consumer before it can affect gameplay.

## What runs

A graph has a typed boundary, nodes, outputs and optionally animation states and preview examples. The compiler resolves dependencies, rejects missing values, cycles and invalid types, and writes ordinary C++ expressions. Supported ports are `float`, `float3`, `uint` and `bool`. Shader, lighting and VFX graphs also produce Metal functions. A node can be inspected in generated code without adding a runtime graph walker.

Each animation state has a named weight and authored enter and exit times in seconds. A state event retargets its weight from its current value. Only unsettled layers need advancing. Triggering the same state twice does not restart a partly completed transition. Connect state weights to the pose expression to make the blend tree. The player binding for EffortExpression is in [FaceDrive.inl](../FaceDrive.inl).

The editor builds a native C++ probe and draws a numerical trace at 60 samples per second. The trace helps locate a discontinuity or unexpected contribution. It cannot show the final shaded surface, attachment clearance, audio mix, or whether a move reads in the live camera. The game consumes the generated outputs on rebuild. A running game retains its existing binary. A new engine service or an entirely new node operation still needs an implementation and a typed binding.

## Authoring examples

| Graph | What to inspect |
| --- | --- |
| GazeBlend, PadTravel | Pursuit during lid closure, followed by the two moving lip margins |
| EffortExpression, NellGuard | Concurrent facial states and defensive response |
| CarryChange | The hand reaches the fitting before the costume accepts the object |
| FollowHeight | Rise through takeoff and damped recovery on landing |
| Roost, Canopy | Environmental motion driven by movement and exposure |
| CombatCover, EvasionLoad | Cover and admission on actual commands |
| ReplyBell, ThunderRoll | Responses to confirmed events and delayed storm audio |
| Brocade, ThreadEnergy, DirectSky | CPU and Metal evaluation of shared material and illumination functions |
| EmissionYield, ParticleOptics | Physical emission and the visible particle response |

## Reproduction

- Run `python3 -B OrraMetal/Graph/compile.py --check` to check generated output. With no graph names it checks the collection. The engine build also checks for identity collisions across the graph and resource directories.
- Run `python3 -B OrraMetal/tests/GraphTest.py` for the isolated save, concurrent edit, dependency, packing, type and native state fixtures. These run as part of the serialized project check.
- For an authored behavior, build through the normal launcher and exercise the live component. Preserve the source revision, deterministic inputs, adjacent native frames and actual observations. Check the CPU and Metal results separately for a shader change.

## Design sources and limits

Bryan Keiren’s [Nodes and Native](https://www.guerrilla-games.com/read/Nodes-and-Native) and [presentation](https://d3d3g8mu99pzk9.cloudfront.net/BryanKeiren/Bryan_Keiren_Nodes-and-Native.pdf) informed the split between visual authoring and native execution. Slides 17–18 and 48–57 address native execution and reuse across disciplines. Slide 81 shows the value of preview on real game data. Our editor currently plots native values, and the separate game proves appearance and motion. The generated code and editor are local implementations.
