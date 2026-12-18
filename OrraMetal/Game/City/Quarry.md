# Cut stone, timber and slate in the rain

## What the light reveals

On [Bell Street at frame 179](../Previews/Reviews/Environment/Quarry14.mp4#t=2.98), the tops of the paired lights have the same thin circular rim. The glass is one colour from lead to lead. A bright diagonal crosses three different materials with very little change. The roof on the left and the masonry above the shop now show differences in grain, but that does little to give the glazier, carpenter and mason distinct voices. At frame 32 a long bright patch in the right lane still hides the joints.

The [reference short](https://www.youtube.com/shorts/s3DwDbwzRVQ) at 10.21 s separates wet leaves from a vine and bus corner. At 13.48 s a broken silver stripe runs up the windscreen, the side mirror catches a different glint and grass hides the bottom step. At 20.05 s a few short bright strokes sit in dark water under reeds. The player changed size after loading in several probes. Only unobstructed views informed the comparison.

* In [the storm sequence at 76 s](https://www.youtube.com/watch?v=Z-hNpb8Ugq8&t=76s), 76.45–76.55 s, a small bright face edge holds in warm mist. At 235.02 s a fire on one side of a wet street leaves a darker path down the centre. At 238.75–239.08 s larger plates and tiny wall reflections resolve independently. At 288.10–288.28 s steps remain dark under a partly obscured arch. A menu at 463 s was excluded. By 467.00–467.28 s bright flecks disappear against step edges, with the most active area behind a structure on the right.
* In [the long performance edit](https://www.youtube.com/watch?v=Xzz3ggHOXro&t=651s), 10:51.53–52.03, a small head turn moves a catchlight while the room holds. At 39:48.32–48.89 a ring catches the light while folds stay quiet. The top was obscured. At 1:28:39.88–40.19 the corridor has blue returns interrupted by darkness. The player obscured the bottom edge. An advertisement near 6:13 was excluded.
* In [Requiem](https://www.youtube.com/watch?v=_YLpaWRjx6c&t=496s), a broken glass edge reads as the flare lifts at 8:16.36–.64. The lower right flare almost swallows the face at 21:57.83–58.30. At 43:10.75–11.04 a cool window appears on the dark tabletop above the controls. The 3:47 sample was an advertisement.
* At [2:26.91 in Syndicate](https://www.youtube.com/watch?v=AipoSjA0HwM&t=146s) bright stones give way to mud. A tree masks the junction, posters break the hoarding and successive arches frame different depths. A cart and gravel are visible at 2:32.51.
* In [The Last of Us Part II](https://www.youtube.com/watch?v=vF9sgdznCwE&t=4803s) at 1:20:03.49–.97 and 9:02:54.33–58.22 look at dark water, a narrow boat rim and windows above the warehouse. The middle sample near 5:02:15 buffered black. At [1:22.91 and 1:30.13–.39 in Saint Denis](https://www.youtube.com/watch?v=khqOUYvepN8&t=82s) the gravel, grass and barely visible fence have different responses around a lamp. In [the city drive](https://www.youtube.com/watch?v=EgSPSMqYBYw&t=1045s) at 17:25.13–.52 a passing vehicle obscures the sign reflected in the road. Pools of amber remain well apart across the dark centre. A double image at 17:28.79 limits interpretation.

These observations guide where to build structure and where to leave space. The compressed pictures cannot supply material constants, weather rates or exposure times.

## From the yard to the surface

[The six substrate layers](../Art/Foundry/quarry.py) are built in Blender using the existing [CC0 scans](../Art/Surfaces.md) and original construction masks. [The source manifest](../Art/Foundry/Quarry.sha256) pins the inputs. The dimensions below describe the game, in centimetres. Scan density is a reference for choosing a repeat distance. The wall and the tile course are authored sizes.

| Stock | Reference and interpretation | What to inspect |
| --- | --- | --- |
| Fired brick | [Brick Wall 005](https://polyhaven.com/a/brick_wall_005) at roughly 14.2 px/cm for 2048 px gives a 144 cm repeat | The mortar stays aligned with the brick relief. Shadowing of the joint survives a change of frontage colour. |
| Retaining wall | [Castle Brick 01](https://polyhaven.com/a/castle_brick_01) at about 13.7 px/cm would repeat near 150 cm. Here the heavy revetment spans 337 cm over 20 courses. | The 16.85 cm course has a different scale from the material on an arch. |
| Board | [Wood Floor Worn](https://polyhaven.com/a/wood_floor_worn) at roughly 10.2 px/cm gives 200 cm | The long direction follows an actual edge even on a sloping brace. Short cross-sections fit between two plank seams. |
| Slate | [Museum Wales, Countess Deg](https://museum.wales/collections/online/object/618dd0d2-e7d8-318f-b7c4-950fe9a33bdc/) records 20 by 10 inches. [Welsh Slate coverage](https://www.welshslate.com/roofing/architects-and-specifiers/slate-coverage/) describes setting out. | For a chosen 10.16 cm headlap, the gauge is (50.8 − 10.16) / 2 = 20.32 cm. Eight widths with 0.5 cm joints and ten courses give a 207.2 by 203.2 cm chart. Stagger the seams across the roof. |
| Stone and track | Centres of [Stone Tiles](https://polyhaven.com/a/stone_tiles), dressed with interrupted tooling, grit and an independent soil texture | This is a stand-in for split slate microstructure as well. There is no measured quarry sample from the fictional district. The 450 cm track mask leaves the slope and the volume of water to the street solver. |
| Iron | [Rusty Metal 02](https://polyhaven.com/a/rusty_metal_02), adapted with separate pigment, oxide, relief and roughness | Observe the exposed lip, damp foot and sheltered side separately. The glaze cannot turn the whole casting into chrome. |

[USGS, effects of acid rain on buildings](https://pubs.usgs.gov/gip/acidrain/5.html) describes dark crusts on sheltered carbonate stone. This informs the separation of soot and rain wash. The result is an authored state of repair. It does not simulate atmospheric chemistry.

The [pack reader](Quarry.hpp) checks identity, dimensions and payload. [Stock](Stock.inl) supplies the actual face direction, the [finish](Quarry.metal) evaluates that chart, and [the building graph](Graph/BuildingSkin.json) feeds native code. The two arrays use slots 45 and 46. Paving relief, water transmission and the street mass balance remain separate.

## Checks and open defects

Quarry14B used a corrupt identifier, a changed byte and a truncated library as negative controls. Metal samples of the fine and coarse mip levels differed by no more than 0.635 of an 8-bit step. Four upload windows yielded 34,506 board triangles, 1,184 oblique grain edges and 7,669 longitudinal origins. Wall, slate, carved returns, water and linked emitters were checked separately. Two probes at the same sloping roof showed CPU shelter and a different optical result within a centimetre of the surface. At ±1 cm they agreed. This is a precision limit of the packed exposure map.

The [Quarry14 film](../Previews/Reviews/Environment/Quarry14.mp4) is a scripted 3840 × 2160 capture with software rays on build 6936bd73. The 180 images and 144,000 stereo samples establish a three-second recording. GPU durations were 55.942 ms median, 74.853 ms p95 and 94.385 ms maximum. Every frame exceeded 33.33 ms. The matching live test returned zero presentation timestamps for all 108 callbacks. It had a median GPU duration of 93.258 ms. There is no confirmed presented interval. The Street Studies reader exposes the ungraded native recordings and the per-take status separately.
