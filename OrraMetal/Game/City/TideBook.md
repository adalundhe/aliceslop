# At the ferry steps

## A walk across the basin

Play [Basins22](../Previews/Reviews/Environment/Basins22.mp4) and [Harbour19](../Previews/Reviews/Environment/Harbour19.mp4) in [Street Studies](../Previews/Reviews/Environment/StreetStudies.html). Both follow the same inputs, yaw .84 at site 9 in the calm 2180 weather fixture. Both end at world cm (10617.9, 2567.5, 0). Select the earlier run as the left side, pause and advance by one picture. Changes in player, material and lighting builds also affect the comparison.

| Picture at 60 Hz | Look for | What still fails |
| --- | --- | --- |
| 15 and 40 | On the far quay, a closed brick arch, vented shutter, strapped doors and barred return replace the row of near-identical gates. | Most uprights end in the same bright point. Repeated pale sills make one broad band. |
| 78 to 85 | The sling crosses the left edge and the ochre mark stays in full view on the crate. | Paint crosses board gaps as a single clean shape. The hull has almost no readable change at the waterline. Stalks emerge at regular intervals. The pigeons show a blunt, misaligned purple head and unusually pale breast in flight. |
| 90 to 100 | The visible bird folds down at the right. Look back to the light over the coping. | A nearly uniform blue-grey return, missing small contact shadows under the rail and an abrupt change in the groom dominate at normal viewing size. |

[Harbour19 at the bridge](../Previews/Reviews/Environment/Harbour19-Quay/0008.png) and the [sewer](../Previews/Reviews/Environment/Harbour19-Sewer/0008.png) show the storm from traversal starts. The hard copper return on the back of the hair, black watercourse and lack of a readable sole shadow remain defects. The physical team separately sampled both submitted heels on a different frozen quay build, frames 35–39, with absolute separation under .04 mm at frame 37. That constrains one heel correction hypothesis on their build. It cannot establish foot placement through this walk.

## Receipts and limits

All figures below come from native 3840 × 2160 exports at 60 Hz scripted time with software rays. A 30 Hz frame has 33.33 ms available. Command durations exclude display pacing. No live minimum is established here.

| Run | Build | Frames | GPU median / p95, ms | Over 33.33 ms |
| --- | --- | ---: | ---: | ---: |
| [Parish16](../Saved/OrraMetal/Environment/Parish16.log) · storm | 9152f69d | 120 | 55.276 / 88.674 | 120 |
| [Harbour19](../Saved/OrraMetal/Environment/Harbour19.log) · basin | 0da8f0ad | 108 | 23.063 / 26.079 | 1 at start |
| [Basins22](../Saved/OrraMetal/Environment/Basins22.log) · basin | 776d1d5b | 108 | 23.823 / 27.612 | 2 at start |

The last take had one cold publication. Of 210.108 ms of host work, 80.173 ms went to terrain, 32.065 to binding, 43.084 to rays and 36.407 to skyline. No walking stream boundary was crossed in this take.

[Live promenade](../Saved/OrraMetal/Environment/Live-Promenade19.log) on 8882e8c9 finished at (10085.44, −159.99, 0) cm with a peak of 540 cm/s. The first window took 195.84 ms of CPU time. Subsequent 25 m publications took 17.05, 31.23, 39.13 and 55.55 ms. Of 885 command durations, 876 exceeded 33.33 ms. Median 45.342 ms and p95 76.812 ms. The logged window was unexposed and all 885 presentation callbacks had zero timestamps. No valid presentation interval. See [MTLDrawable presentedTime](https://developer.apple.com/documentation/metal/mtldrawable/presentedtime). The [Horizon streaming talk](https://d3d3g8mu99pzk9.cloudfront.net/AstridHuntjens/Streaming%20the%20world%20of%20Horizon%20Zero%20Dawn.pdf#page=34) is useful for separating preparation from publication. Our meter grid and actual cache misses need their own timing.

## Structures, access and working parts

The physical precedents are selective. The numbers for the game refer to its own generation and tests. None of these measurements is a claim of visual parity.

* [Bankhall grade II warehouse](https://historicengland.org.uk/listing/the-list/list-entry/1268289/) and the [Middle Warehouse photograph](https://s3.britishlistedbuildings.co.uk/lbimg/101/208/653/101208653-386449-800.jpg) guided the grouping of loading bays. The hoist occupies one working line. Other openings have a different job or have been closed. The original design reuses the same arch register across return walls.
* [Pont Street](https://historicengland.org.uk/listing/the-list/list-entry/1474998) and [Wellington Place](https://historicengland.org.uk/listing/the-list/list-entry/1488223) document cab shelters, including later examples of the type. The [green shelter photograph](https://historicengland.org.uk/etl/1474998/324711eb-64fd-4259-abbb-a8af27f16451.jpg?autorotate=true&height=500&rmode=max&quality=80&upscale=false&format=webp) shows grooved boards, notices, a dark roof and a louvred top. In Orra the seven 104 cm bays and three 80 cm end bays enclose a stove, kettle and two independent routes. The [stand survey](../Saved/OrraMetal/Environment/Prospect23/RankTest.log) found 50 across the 300 km² plan. At parcel (2, −1) the stand is at (12530, −240, 0) cm and the exterior vent at (12218, −411, 435). Each slope receives 11.6328 m² in plan. A signed second site at (−133, −112) checks both entrances. [Distant chapel tests](../Saved/OrraMetal/Environment/Prospect23/ProspectTest.log) check actual geometry and clear ground. These changes came after Basins22.
* The [1896 account of incandescent gas lighting](https://0x0.la/survivorlibrary/library-fuels/the_incandescent_gas_light-its_history_character_and_operation_1896.pdf#page=73) informs the distinction between the burner, mantle and lantern enclosure. The gain curve and failure schedule are authored game data. The [two-minute service test](../Saved/OrraMetal/Environment/Ignition21/GasServiceTest.log) delivered 4,672 changes to 11 independent heads, at most three at one time. There were 240 matching jumps in time. Unlinked sources retained their output. These are component and eye-response results.
* The copper facing of each ladder rung extends 2 mm beyond the iron. A separate physical strip preserves the inner clearance. Both six-sided contact and empty-gap tests matter. The [metre index check](../Saved/OrraMetal/Environment/Band21/CityTest.log) checks two sets of 12. The [birds’ approach test](../Saved/OrraMetal/Environment/Landing23/DoveStepTest.log) measured up to .00024 cm of planted toe drift during short relocation, with both directions and an interruption. It leaves the neck and feather appearance question open.

## Field notebook

Direct visual samples taken in the in-app player with audio muted. The observations describe the images. Video frames alone cannot determine material properties, weight, impulse or response times.

| Reference | Sampled time | Reading for Orra |
| --- | --- | --- |
| [The Last of Us Part II rain](https://www.youtube.com/watch?v=vF9sgdznCwE&t=15916s) | 43:10.17–.27, 4:25:16.67–.77, 8:50:06.21–.31 | The same flooded street. The gunwale and shoulder catch a narrow return. A few cables run past masonry, and the trees hide the regularity of the different windows. The player resized during the samples. The scrub bar covers the lower edge of the last one. Look for the thin break at the hull and the dark below it. |
| [Cyberpunk rain](https://www.youtube.com/watch?v=EgSPSMqYBYw&t=2116s) | 35:16.18–.59, 3:55:15.12–.55, 7:19:08.87–09.31 | Warm pools behind the bars and grating, interrupted blue foreground patches, then kerb silhouettes against three green pools. There are large quiet areas between accents. Excluded an ad on a later seek. |
| [Bloodborne](https://www.youtube.com/watch?v=tzWLaQjMhPw&t=2591s) | 43:00.99–01.27, 43:11.12–.42, 3:32:16.23–.60, 6:51:54.79–55.12 | Low splashes, recess of a grille, broken cool line at the brown pool, then chipped jambs beside a planted step. The overlay limits foot observations. |
| [Resident Evil Requiem](https://www.youtube.com/watch?v=_YLpaWRjx6c&t=394s) | 6:25.65–26.22, 6:34.42–.83, 23:30.85–31.36, 42:21.13–.26 | Wet iron around an opening. A coil interrupts the lattice of stairs and pipe. Timber scuffing comes forward as the light moves. The final passage has a worn jamb around a very dark grille. |
| [Death Stranding 2](https://www.youtube.com/watch?v=Z-hNpb8Ugq8&t=216s) | 1:31.26–.66, 3:36.21–.66, 3:40.20–.54, 7:54.02–.22 | Rail at the left, fire catching iron at a kerb, local light on treads, then a small warm return. Use the scale and spacing of the metal details to assess the previous broad compass. |
| [Red Dead Redemption 2](https://www.youtube.com/watch?v=khqOUYvepN8&t=1807s) | 30:07.93–08.22, 4:39:16.86–17.15, 7:37:02.16–06.39 | Thin divisions at the fireplace and small glints in barred windows. The framing matters as much as the luminous opening. |

## Casting and carpentry

The earlier Bell Street compass left broad, bright triangles over the paving during the strike. See [the matched crop](../Saved/OrraMetal/Physics/L33Wedge.jpg). The [sixteen covers in London](https://commons.wikimedia.org/wiki/File:Coal_hole_16_covers.JPG) include interlocked raised faces, ridges, holes, cloudy lights and grit lodged at the perimeter. The [star cover](https://commons.wikimedia.org/wiki/File:Coal_hole_cover_star_pattern.jpg) has rubbed edges, dark crevices and a small pit by the central key. These are reference photographs. The geometry of the ward mark was modelled from scratch in Maya.

The [measured 35.5 cm cover with 41 cm frame](https://www.lassco.co.uk/product/a-victorian-cast-iron-coal-hole-cover-an-operculum/) informs the size at cellar footways. [Boulnois, 1883](https://www.gutenberg.org/cache/epub/55935/pg55935-images.html) describes smaller permitted apertures in some streets. Town inspection covers in the game have a different use and a larger casting. The Blender workbench plates inspect the editable model only. The actual test is whether the socket, rubbed rim and surrounding stone still read as the light crosses the player's path.

The [USDA Wood Handbook, chapter 16](https://www.fpl.fs.usda.gov/documnts/fplgtr/fplgtr282/chapter_16_fpl_gtr282.pdf) describes weathering, checking at grain ends and local discolouration around iron. [SPAB on doors](https://www.spab.org.uk/advice/doors) is a conservation guide. These sources suggest following rain routes and real joints, and retaining a different history for a refitted deal. They provide no universal age-to-colour conversion.

The [index survey](../Saved/OrraMetal/Environment/Ward23/StreetIronTest.log) counted 13,446 ward plates, 15,131 drains and 14,796 cellar covers across 120,000 parcels. The survey found all nine states, including intact seats. It enumerates placements. Loaded mesh tests independently checked both active distances in signed districts. The 53.25 cm ward face is set between −9.30 mm at the recess and +1.03 mm at the high point. At Bell the mesh grew by 9,794 triangles across all loaded covers. The 138 fixtures and hydrology controls stayed in place. Compare [near](../Previews/Reviews/Environment/Foundry/Sealnear.png), [oblique](../Previews/Reviews/Environment/Foundry/Rimnear.png) and [street](../Previews/Reviews/Environment/Foundry/Sealstreet.png) workbench views with the [Maya master](../Art/Foundry/Meridian.ma) and [Blender fitting set](../Art/Foundry/Fittings.blend).
