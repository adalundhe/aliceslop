# The wards of Saint Orra

## Rain on a moving street

[Rain in the street](RainAndStreet.md) follows the invisible downpour from climate through simulation, the ear and the camera. Use the [paired visibility check](RainVisibility.md) alongside matched captures. A high particle count does not answer whether the player can see rain.

Design the city around three intersecting networks. Streets should carry people and carts, river berths should exchange goods, and drains pass beneath both. Shipping and cart traffic remain design goals. The first horror cue in a court is the strip of sky where the building has been cut away. The player should be able to follow light or shelter through any of four exits. Below ground the cue is reversed. A practical lamp can reveal the next junction, but a blue horizon through the ceiling is a defect.

This is a working evidence record. Each revision starts with the relevant survey, catalogue entry, observed frame or engineering document. Record where the object belongs, which dimensions are known, which are authored, whose simulation owns it, and which playable view could disprove the design. Follow a change from its source through the generated detail levels, camera and physical boundaries to both a live and a recorded result. A source conflict, failed test or poor frame remains open until rechecked. Do this again as new questions arise.

## Trade and mourning

[Vale, the terrace and the water tables](Streetwork.md) documents the florist, residential joinery, rooflines, gutters and planted graves.

## Research library

| Study | Evidence and applications |
|---|---|
| [Urban fabric](UrbanFabric.md) · [built passages](Mews.md) | Survey drawings, mews, waste removal, housing sections, iron galleries, doors, bridges and service routes. The house fronts are cut by actual through passages. |
| [Plants and trades](PlantsAndTrades.md) · [plant meshes](Botany.md) · [field corrections](FieldNotes.md) | Period prints, equipment and botany, plant proportions, commercial and funerary use. Look at the pail lining and the silty ledges where iris clumps meet the wall. |
| [Rock doves](RockDoves.md) · [comparative biology](Wildlife.md) · [braking and blocked landings](Flight.md) | Anatomy, feeding and departure, tail and wing limits, braking, occupancy and witness tests. These are local, stylised animals. No inference of human reaction time. |
| [Shelter index](ShelterIndex.md) · [receiver implementation](City.cpp) | Bounds, conditioning, original shelf and roof failures, exact overlap predicate and adversarial samples. |
| [Rendering and simulation review](IdTech.md) | Historical engineering comparison. The city uses bounded streamed data, explicit ownership and a stable publication order for play and replay. |

The cited studies keep their own dates and source fingerprints. They describe their respective stages of the work. Use the records below to tell an open issue from a later intervention.

## Section from the choir to the river

Distances are authored centimetres unless a historical unit or metre figure is stated. Plan axes are world +X east and +Y north. One block spans 50 m. The game uses a fictional river and an accelerated climate.

| Feature | Measured from geometry | Failure to look for |
|---|---|---|
| Chapel gallery | +384, 24 rises of 16 at a 32 run | A ceiling or floor claim on the wrong side of a stair. |
| Street | 0, access across x 500–1524 at y 560–880 | Filling the opening with pavement at play distance. |
| Lily Quay | top −57, bed −257, underside of bed −281 | Free objects hitting an invisible pedestrian barrier. A dry reading just below the waterline. |
| First passage | −512 after 32 steps | Overlap with municipal services. A visible sky beyond the barrel. |
| Second flight | Start at x 2300, y 880. The river-side soffit steps to −307 after y 1570 | Its former roof at −157..−131 cut through the basin over the last 510 cm. Check both walls at x 2130 and 2470. |
| Deep collector | floor −1024, runoff −1023.9. Interior span 480, spring 164 above floor. A 122-wide channel joins the four branches. | Loss of a junction on streaming. An outdoor fog layer behind an underground lantern. |

The census in [RiverTest](tests/RiverTest.cpp) calls the same land-use classifier as the generator. For the 20 × 15 km rectangle it returns 86,337 terraces, 14,479 courts, 5,332 burial grounds, 401 quays, 13,446 chapels and five main landmark parcels. This is 120,000 parcel addresses. It reveals too much repetition, especially the chapel frequency. It says nothing about the number of interiors that can be entered. Two independent court crossings are exercised by [MewsTest](tests/MewsTest.cpp). The river test checks every generated longitudinal join and samples mesh, navigation and submerged contacts at five locations.

### What determined the shape of the water

- The [London Museum account of the Fleet](https://www.londonmuseum.org.uk/collections/london-stories/lost-rivers-the-fleet/) traces how an open watercourse became a drain. The [Institution of Civil Engineers](https://ice.org.uk/what-is-civil-engineering/infrastructure-projects/london-sewer-system) describes the downstream interceptor network. The [construction record](https://www.londonmuseum.org.uk/collections/london-stories/how-bazalgette-built-londons-first-super-sewer/) puts the brick demand at 318 million. These inform the layered route and continuous masonry. Saint Orra has a regular grid and shallow runoff. It lacks a surveyed hydraulic gradient and pumping cycle.
- The [Crossness archive record OP04620](https://historicengland.org.uk/education/schools-resources/educational-images/crossness-pumping-station-bexley-greater-london-op04620) documents the ironwork and the three south-bank interceptors. [Metropolitan Board archive OP04627](https://historicengland.org.uk/images-books/photos/item/OP04627) connects ornamental lamp design with construction of the Victoria Embankment in 1864–70. Repeated iron straps carry the conduit lamps. The large machinery of the pumping station belongs at a lift in the drainage system, never in every small passage.
- [Warwick Avenue bridge](https://historicengland.org.uk/listing/the-list/list-entry/1248413) has an open iron rail on a single span with stone piers. [Westminster Bridge](https://historicengland.org.uk/listing/the-list/list-entry/1066172) combines pierced Gothic work with heraldic details. The [Engine Arm aqueduct](https://historicengland.org.uk/listing/heritage-gateway/results/record/ab886a86-ad01-497d-984a-c731328e1cfa/MBL2620) documents pointed openings in iron construction. Our traffic deck uses a repeated frame of ten paired lights at 148 spacing, stepped pier caps, alternating copper bosses and a clear width governed by a shared edge. These are new dimensions and patterns.
- The 198 reaches run from x 108.05 to 9,991.95 m at y 17.50–33.20 m. Each parcel owns one water volume. The two halves of a given road bridge use the same half-width of 422, 470, 518 or 566. The bed continues underneath. A low road deck at −24 leaves 33 cm above still water. The central plank deck has just 27 cm. This connects water, **without a navigable route for vessels**. A raised crossing or moving span needs separate engineering. The other 203 basins remain separate.
- The [Canal & River Trust dimensions guide](https://canalrivertrust.org.uk/boating/go-boating/planning-your-boat-route/waterway-dimensions) distinguishes draft, craft beam and overhead limits. The [London route sheet](https://canalrivertrust.org.uk/media/document/eBXHiF8lXmIO7kiz_aey4Q/oX5e5rTWz7Va6EiXq4cusQFbQzcLgEGijSAaaW9RUuo/aHR0cHM6Ly9jcnRwcm9kY21zdWtzMDEuYmxvYi5jb3JlLndpbmRvd3MubmV0L2RvY3VtZW50Lw/018a4c42-a0cb-78ad-b3f1-bf9feb9357d1.pdf#page=2) lists a 4.45 m beam. The existing 4.30 m moored lighter has only 15 cm difference in that comparison and no claim of actual passage.
- [Royal Museums Greenwich NPC9038](https://www.rmg.co.uk/collections/objects/rmgc-object-1178792) catalogues the 1883 sheer, plan and body drawings for a 65 ft coal lighter at 1:24. At 19.812 m this exceeds the berth width. The in-game 7.92 m craft is a small local carrier. The [part-decked half hull](https://www.rmg.co.uk/collections/objects/rmgc-object-67372) dates around 1913. The [London Museum steel model](https://www.londonmuseum.org.uk/collections/v/object-736161/model-barge-model/) represents a later post-war type. Keep these time differences visible in design decisions. Neither model establishes the exact profile of a Victorian timber lighter.
- [Science Museum Group wooden box with iron fittings](https://collection.sciencemuseumgroup.org.uk/objects/co155741) records wooden panels, black-painted iron straps and protected edges. [London Museum tillet block](https://www.londonmuseum.org.uk/collections/v/object-68095/tillet-block/) records export marks applied to textile bales. Do not transplant marks to a generic crate without a cargo history. [Doré and Jerrold's 1872 dock views](https://www.londonmuseum.org.uk/collections/london-stories/shadowy-dock-scenes-gustave-dore/) give a visual research lead for tackle, load density and the arrangement of activities near warehouses. These catalogue readings are separate from inspected game frames.

### Urban silhouettes and practical lighting

The [St Pancras archive DD97/00138](https://historicengland.org.uk/images-books/photos/item/DD97/00138) describes a 689 by 240 ft roof, approximately 210.01 × 73.15 m. A station shrunk into one 50 m lot loses the scale of that precedent. [Kew's Palm House](https://www.kew.org/read-and-watch/palm-house-secrets-facts) opened in 1848 and drew on ship construction. [Floral Hall](https://historicengland.org.uk/listing/the-list/list-entry/1357231) has a radial fan above six double-height bays. [Covent Garden's opera house](https://historicengland.org.uk/listing/the-list/list-entry/1066392) preserves the 1857–58 design amid later additions. Separate performance spaces, public arcades and service courts when expanding. Test the projection of individual roof panels using the actual imported mesh. Only upward triangles with at least 0.5 m² horizontal projection and all vertices at least 220 cm high enter the current receiver list. Fine broken glass, narrow strips and imported small roofs can leak.

The [Tufton Street listing](https://historicengland.org.uk/listing/the-list/list-entry/1491049) distinguishes the nineteenth-century standard from a later lantern. [Historic England's gas heritage study, pp. 2–3](https://historicengland.org.uk/content/docs/education/explorer/your-gas-heritage-local-study/#page=2) shows period design vocabulary. Our four tapered glass faces, corner irons, copper lip and hood replace a side plate that completely hid the source along one axis. Light energy and source centres stay with the existing lighting system. This is a fictional enclosed utility fitting. A sealed collector and an open street make different ventilation demands.

For the interrupted east view consider [Stephenson Bridge](https://historicengland.org.uk/listing/the-list/list-entry/1392489), whose crossing distinguishes cast iron road spans from masonry approach arches. [Mill Place accumulator and chimney](https://historicengland.org.uk/listing/the-list/list-entry/1065116) give an octagonal paired silhouette tied to hydraulic power at the docks. The official listing and later risk register disagree on its date. Preserve the uncertainty. The useful idea is a recognisable building with a job.

## Weather, exposure and persistence

[Air over the estuary](WeatherField.md) records the current wind, humidity, heat, cold, optical pulse and delayed thunder. The table below preserves the pre-storm control.

[Heathrow's 1991–2020 normals](https://www.metoffice.gov.uk/research/climate/maps-and-data/location-specific-long-term-averages/gcpsfhrgk) give a January mean maximum of 8.42 °C, mean minimum of 2.68 °C, 6.8 frost days, 58.83 mm of rain and 8.15 knots mean wind at 10 m. The latter is roughly 4.19 m/s. These are modern regional constraints, with no claim to reconstruct street-level weather in Victorian London. The [Met Office sleet explanation](https://weather.metoffice.gov.uk/learn-about/weather/types-of-weather/snow/sleet) describes partially melted precipitation. The [fog definition](https://weather.metoffice.gov.uk/learn-about/weather/types-of-weather/fog) uses visibility under 1 km. The game field is dimensionless and its rendering still requires a measured visibility test.

A local [weather timeline](Exposure.hpp) accepts elapsed time. The opening is still until a front can first affect a receiver. The direction of primary light then eases through the change from moon to sun. The 72-minute repeating day and six-minute front repeat are authored pacing. Weather does not continue while the application is closed. The 18 °C dry opening and rapid plunge to −3 °C within minutes deliberately exaggerate the range. A more seasonal state model and drying driven by incident radiation are open work.

| Seconds from start at Bell Street | Earlier exterior sample before moving storm cells |
|---|---|
| 100 | Full rain, 9.56 °C |
| 144 | 0.76 sleet and 0.24 snow, −0.29 °C |
| 174 | Snow, fog 0.98, cover 0.57 |
| 215 | No falling precipitation, residual snow and wet surfaces |
| 270 | Second liquid shower |
| 2180 | Dry daylight |

These offsets are explicit review fixtures. The normal timeline starts at zero. Disk input tapes reject alternate initial weather. The outer atmosphere remains available when a roof shields only the receiver. Coating uses relative liquid uptake of 1, 0.63 and 0.18 for rain, sleet and snow. Those are tuning coefficients. There is no measured fabric uptake claim. The absorber and the sky must not both add melt. The [weather tests](tests/ClimateTest.cpp) sample a full day, front translation, phase bounds, doorways, the upper surface of a roof, an imported theatre, eviction and an independent copy of the local clock.

## What belongs to a place and what can change

The city generator reads [Atlas](Resources/Atlas.json). The map is a fixed 300 km² rectangle with a one-metre address space and 50 m construction parcels. One atlas record sets the extent, seed, parcel pitch and three distribution parameters. A landmark, an approach, a wall or a physical boundary can be looked up without an entity. Static geometry still includes a procedural kit and the existing district mesh library. The atlas identifies the rules for this city. It does not give every source mesh in that kit its own resource yet.

[Guerrilla's tools pipeline overview](https://www.guerrilla-games.com/read/creating-a-tools-pipeline-for-horizon-zero-dawn) describes connected tools in an open-world production. The useful test here is whether editing a source survives compilation and reaches the visible result. [RFC 9562 §§4 and 5.4](https://www.rfc-editor.org/rfc/rfc9562.html#section-4) informed the use of UUIDv4 records and canonical octets. Keep a record's identity stable across edits. Use the geometry digest and compiled product checks separately to detect a stale mesh. The shared compiler produces compact binary records and typed constants from the same source. These systems bind the native constants. They do not open a separate file for each instance in play.

| Source | Immutable record | Runtime state and visible result |
|---|---|---|
| [Atlas](Resources/Atlas.json) | SaintOrra · c917c486-ec4d-4fcc-8605-b6246ddd1a7e | Signed static address, source parcel and detail level. The renderer and physics apply their own visibility and contact tests. |
| [Bird](Resources/Bird.json) | RockDove · d2aa1779-2b89-4b51-8769-e53f807a31e3 | Attached memory retains the base pointer, individual sites, alert, feeding and current flight. Instinct uses the [Roost graph](Graph/Roost.json) and the local weather. Removing feathering removes its draw. See the [decision record](Flock.md). |
| [Yew](Resources/Yew.json) | Churchyard · f1807e54-a3be-40b8-9081-65df7c1b90c9 | Crown retains the base pointer and four bud frames per near tree. The [Canopy graph](Graph/Canopy.json) returns an angular response to the local crosswind. Trunk, rigid branches, contact and distant sprays stay static. See the [tree study](Yew.md). |

The environment sends observations and wind through the entity's typed effect. Memory and instinct forward a value in that order. A failed delivery cannot publish a partial set of flight changes. The local solver samples occupied bird territories at 120 Hz to retain landing and braking timing. The simulation still offers elapsed time and observer location at each active step. Empty territory returns before any bird work. A plant needs no independent clock. Only a new crown or a changed weather revision requires another bend calculation. Daylight changes can invalidate that revision even when a particular tree has calm air. No full-world update list exists. Bird memory currently lasts for the active territory. A return after eviction creates a new occupant.

### Evidence for the western burial grounds

[Highgate's registered landscape](https://historicengland.org.uk/listing/the-list/list-entry/1000810) describes the recessed path, stair flights on opposing sides, the outer path and retaining terrace with views. A visitor's view of the same central tree changes with level. [West Norwood](https://historicengland.org.uk/listing/the-list/list-entry/1000851) documents a roughly 100 m approach before its fork, mixed trees, grass access to graves and a hydraulic lowering system to a 2,000-place undercroft. Today's sealed catacombs reflect later demolition. [Kensal Green](https://historicengland.org.uk/listing/the-list/list-entry/1000817) joins a low, roughly 25 ha cemetery to a canal boundary and distinguishes the main gateway from another entrance about 800 m away.

A whole 50 m parcel is only a quarter hectare. Garden-scale plantings and a direct aisle fit this block. One hundred such parcels would equal Kensal Green's listed area. Treating one repeating block as a metropolitan burial ground fails on scale, slope, routes and use. The next district test should follow one visible tree through two levels, leave by a different path and return along the water. The current crossing and existing sewer below it do not establish that connection. None of these records determines the in-game tree stiffness or cemetery frequency.

## Static data, effects and iteration

See the [static tile implementation study](StaticBoundaries.md), [the shared key](StaticTile.hpp) and [the numerical oracle](tests/TileTest.cpp). Three hundred million half-open integer metre addresses cover a signed 20,000 × 15,000 grid. A loaded address can reference several heights. The physical surface directory accounts for overhanging pieces and both sides of closed contact edges. A request over an empty tile does no registry work. The 50 m parcel remains the batch for procedural construction. It covers 2,500 distinct metre addresses. Only the resident physical neighbourhood is materialised. The weather accelerator uses a separate coarser bin cache with an exact geometry predicate.

[Apple’s concurrency guide](https://developer.apple.com/library/archive/documentation/General/Conceptual/ConcurrencyProgrammingGuide/OperationQueues/OperationQueues.html) and [dispatch documentation](https://developer.apple.com/documentation/dispatch/dispatch_apply) informed the join. The [shared jobs API](Jobs.hpp) gives independent cache slots to workers, with at most eight transient meshes assembled per batch. The owner uploads the immutable results in row order. [CityTest](tests/CityTest.cpp) fails a partial upload, retries and compares the old and new district. A critical caveat is that generation still waits for each batch. Worker execution alone does not guarantee a seamless stream.

The [Guerrilla talk](https://www.guerrilla-games.com/read/Nodes-and-Native) and [presentation notes, especially pp. 21–33](https://d3d3g8mu99pzk9.cloudfront.net/BryanKeiren/Bryan_Keiren_Nodes-and-Native.pdf#page=22) show why typed data, semantic validation, code generation and execution are distinct stages. The source here is an editable graph. The game runs the generated C++ and keeps branch conditions out of an interpreter. Native compilation alone does not establish the quality or reach of an editing tool. Keep a record of which graphs were actually exercised.

The [Effect onboarding guide](https://effect.website/docs/v4/onboarding), [effect type](https://effect.website/docs/v4/getting-started/the-effect-type) and [error distinction](https://effect.website/docs/v4/error-management/two-error-types) informed the C++ delivery contract. A message is an immutable description with a success type, an error type and required services. Entity components contribute in declared order. No other channel forwards these messages. The world owner validates the complete reply set before publishing. Unexpected programming defects must still fail visibly. The [Box2D discussion of body events](https://box2d.org/documentation/md_simulation.html#autotoc_md_BodyEvents) and [Epic's event-driven tree discussion](https://dev.epicgames.com/documentation/en-us/unreal-engine/behavior-tree-in-unreal-engine---overview) reinforce the need to separate changed input from ongoing numerical work. No third-party engine code or assets were imported.

## Reference review and failed comparisons

Only the listed contact sheets were inspected in this pass. The sources are reference works. None of their geometry, textures, character art or recordings enters the game.

| Material | What was checked | Implication for this build |
|---|---|---|
| [Bloodborne 01:21–01:32.5](https://www.youtube.com/watch?v=4yGjXXaTrhE&t=81s), study-4yGjXXaTrhE-81.jpg | The turn retains dark roof joints and an interrupted crown against snow. | CourtSnow02 loses too much of the dark middle distance. A white patch alone says little about how snow gathers. |
| [Syndicate 00:12.65–00:14.85](https://www.youtube.com/watch?v=AipoSjA0HwM&t=12s), study-ridge.jpg | Pale coping and moving tree shadow keep the lower transfer readable. | The arch approach has depth, but the two long plain walls hide the side choices until late. |
| [Lies of P 00:13–00:24.5](https://www.youtube.com/watch?v=YJ-0aMgsKig&t=13s), study-YJ-0aMgsKig-13.jpg | Inset warm surfaces sit behind columns with separate bases. Clutter gathers by edges. | Bell Street lacks wear, trades and debris tied to actual drainage. The clean central lane reads as a set. |
| [Resident Evil Requiem 02:33–02:44.5](https://www.youtube.com/watch?v=dRWvuTGzhyA&t=153s), study-dRWvuTGzhyA-153.jpg | A dark vessel reads from narrow highlights. Panelling at a doorway separates two scenes before a cut. | Replacing solid lamp sides improved legibility, yet the utility pipe reads as an evenly shining bar. The quay still needs material detail. |
| [Death Stranding 2 15:27–15:29](https://www.youtube.com/watch?v=-ApWCtAuKcI&t=927s), [previous project notes](DeathStranding.md) | Secondary observation of overlapping leaves, a lighter middle distance and ridge. | The water plants remain too uniformly vertical. This pass did not independently screen that sequence. |
| [Red Dead Redemption, 2010 New Austin notes](https://www.rockstargames.com/newswire/article/o349k552o87k88/red-dead-redemption-website-update-explore-the-frontier-of-new-a.html) and [PS3 night scene caption](https://www.mobygames.com/game/46614/red-dead-redemption/screenshots/ps3/509467/) | Publisher description and caption only. The reference concerns routines changing with time across different places. | Bell's shop can shelter passers-by, but its opening and closing, inventory, arrivals and departures still need to change during the day. |

## Native review ledger

Original ungraded captures are under [Environment reviews](../Previews/Reviews/Environment/). Timings are from the application, receipts are under [Environment logs](../Saved/OrraMetal/Environment/). Both passes used M5 Max, 3840 × 2160, 4× MSAA and eight-phase temporal sampling. The live tests ran six seconds with scripted controls. No manual live-input playthrough or continuous 30 fps claim. See [Apple's performance analysis](https://developer.apple.com/documentation/xcode/analyzing-the-performance-of-your-metal-app/) for the distinction between GPU work and the interval on the display. The cold spike alone does not diagnose its cause.

| Build and mode | Presented, drops | Display ms median / p95 / p99 / worst | GPU ms median / p95 / p99 / worst | Peak process / Metal MiB |
|---|---|---|---|---|
| 1fc08f83 dry, BellLive01 | 305 presented, 2 dropped, 304 intervals. 147 over 60 Hz, 1 over 30 Hz | 16.667 / 25.003 / 33.333 / 58.333 | 20.668 / 28.484 / 30.890 / 46.570 | 4,937.1 / 2,631.8 |
| 96792163 rain at 100 s, StormLive02 | 280 presented, 3 dropped, 279 intervals. 157 over 60 Hz, 1 over 30 Hz | 25.000 / 25.000 / 33.333 / 41.667 | 24.283 / 30.656 / 33.104 / 48.540 | 4,938.0 / 2,635.2 |

- [BellFlight01](../Previews/Reviews/Environment/BellFlight01.mp4) has 240 verified 60 Hz pictures. Frames 0, 65, 125 and 239 show the pair, departure of one under approach and the remaining bird. The first version still had abrupt landing deceleration. This was filmed before the braking, local-clock, tile and entity revisions.
- [Court01](../Previews/Reviews/Environment/Court01/0002.png) establishes an enclosed entry, little interior legibility. [CourtSnow02](../Previews/Reviews/Environment/CourtSnow02.mp4) has 180 verified 60 Hz pictures with the storm beginning at review offset 174 s. Inspecting the first and last pictures shows a lit snow strip outside an excessively dark passage. The walk covers only the approach. It cannot demonstrate all four exits.
- [Conduit01](../Previews/Reviews/Environment/Conduit01/0002.png) showed daylight behind a buried barrel. [Conduit02](../Previews/Reviews/Environment/Conduit02/0002.png) shows a continuous ceiling and readable glass lamps from the same mark. Adjacent vault panels now persist one level farther. Beyond the walkable neighbourhood, opaque dark end faces terminate unloaded sightlines at detail level 2. They have no walking or fluid contact. Check seam visibility after travelling beyond a junction. One angle cannot prove every ray is sealed.
- [LilyQuay02](../Previews/Reviews/Environment/LilyQuay02/0008.png) shows a featureless rectangular load, a barely legible boat, repeated cranes and excessively flat water. This evidence predates the cargo revision, the metre index and packetised generation. The subsequent design of a pile-supported landing stage keeps the skiff area and the open-water physics fixture free. The casks gain hoops and bungs, informed by the [London Dock cooper's plane](https://www.londonmuseum.org.uk/collections/v/object-260912/chiv-coopers-box-chiv/) and [customs bung record](https://www.londonmuseum.org.uk/collections/v/object-261215/flogger-coopers-wooden-flogger/). We have no measured timber hull offset table for that object.
- [Static contact queries](tests/TileTest.cpp) matched 6,718 brute-force comparisons with 17,874 visits, including all 6,400 addresses in one 80 × 80 region. [ShelterTest](tests/ShelterTest.cpp) matched 14,949 sheltered and 11,368 open samples over several streams. No claim of checking every metre on foot.

Reproduction uses the shared lock and project launcher. Use fresh output names. Capture receipts must be checked at recording time against the same build. The examples below are suitable for scripted review.

```sh
bash "Play Saint Orra Metal.command" --width 3840 --live-test 6 --climate 100
bash "Play Saint Orra Metal.command" --width 3840 --traverse --site 3 --frames 3 --capture Saved/OrraMetal/Environment/FreshConduit
bash "Play Saint Orra Metal.command" --width 3840 --frames 180 --site 8 --walk --climate 174 --movie Saved/OrraMetal/Environment/FreshCourt.mp4
python3 -B OrraMetal/tests/Movie.py --proof Saved/OrraMetal/Environment/FreshCourt.mp4 180
```

## Verification after component integration

[Bird](Resources/Generated/Bird.orr) and [Atlas](Resources/Generated/Atlas.orr) each compiled to 80 bytes. [Yew](Resources/Generated/Yew.orr) is 64 bytes. [Roof](Resources/Generated/Roof.orr) is 68 bytes. These sizes describe the packed parameters, including headers and checksums. Geometry, poses and textures have their own costs. Recheck after changing a record or compiler. Keep the normal launcher and shared build lock for all work.

- [DoveTest](tests/DoveTest.cpp) originally found that a missing instinct could allow a territory change to survive a failed delivery. During relocation the old flock stays available while new arrivals are provisional. Only after validating the joined replies are departures retired. The test removes a component, repeats in the same territory, then crosses one and two axes. It checks memory count, handles and digest. Failed provisional slots can still advance free-list generations. No replay after an unrecoverable programming error is promised.
- A recycled handle for the same roost may no longer inherit motion from its previous occupant. Checks cover the flight reversal, missing appearance, detached state, null resource, cancelled movement after a blocked landing and 1,900 comparisons against half intervals. In the geometry fixture the maximum radius projected from the root reached 32.57 cm and the flight apex reached 221 cm. These are model outputs.
- [BellSnow03](../Previews/Reviews/Environment/BellSnow03.mp4) on 54818d20 was a scripted three-second walk at weather offset 174 s. The [verification](../Saved/OrraMetal/Environment/BellSnow03.proof) covers 180 consecutive 4K frames at 60 Hz and 144,000 stereo sample frames. Frames 0, 59, 120 and 179 show the birds initially on the right, then an open lane, wet track, gate, and shop windows. The birds leave the sampled view early. Snow coverage is too even and the trace underfoot looks broad. The [renderer report](../Saved/OrraMetal/Environment/BellSnow03.log) gives 18.085 / 19.409 / 23.071 / 42.744 ms median / p95 / p99 / maximum GPU times, 4,968.8 MiB process and 2,595.7 MiB Metal peak samples, and 8.279 s including export. No restream occurred during these three seconds.
- [BellLive03](../Saved/OrraMetal/Environment/BellLive03.log) and [BellLive03b](../Saved/OrraMetal/Environment/BellLive03b.log) timed out before any submitted frame on 4ae1fed4 and 54818d20. No display intervals were measured. Neither these runs nor the encoded output establishes continuous 4K30.
- [LilyQuay03](../Previews/Reviews/Environment/LilyQuay03/0008.png) at 2180 s shows the panelled slung case and casks on a side stage. The open central water now reads through to the bridge. Its flat tone, limited reflections, repeated rail posts, sheer warehouse fronts, and barely legible vessel still fail the visual comparison. Row spacing and detail reduction are visible in the [churchyard](../Previews/Reviews/Environment/Yew03/0008.png) and [oblique rain view](../Previews/Reviews/Environment/YewRain03/0008.png). The crown silhouette carries through the fog. Faceted sprays, rigid rows and identical headstones made it read as a model.
- [The roof study](Eaves.md) records the separate cause of unstable ceiling pixels. Repeated scans at Bell Street, the choir, two western locations and Lily Quay found zero opposed slate and timber quadrilaterals after the change, compared with 2, 2, 8, 16 and 4 pairs in Lighting's initial scan. The chapel adds 48 vertices and 24 triangles to the central count. It adds no contact. At the quay the 22 stone and earth pairs are inside the iris shelves, where stone meets packed soil below the water. The 32 opposed glass wedges in the Bell Street fanlight remain a potential reflection defect. A coincident-face count alone cannot establish visible instability.

### Churchyard response to the review

The [Kershaw monument](https://historicengland.org.uk/listing/the-list/list-entry/1263197) is identified as an Alfred Waterhouse work of about 1864. Its pink and grey granites and prominent roof suggested the pitched cap. The [Stevens monument](https://historicengland.org.uk/listing/the-list/list-entry/1064983) combines a stepped base and a tapered shaft. The [Staveley tomb](https://historicengland.org.uk/listing/the-list/list-entry/1389209) joins Portland stone, urn and obelisk. The [Rodocanachi memorial](https://historicengland.org.uk/listing/the-list/list-entry/1064992) uses corner pilasters and a coped top. These are readings of the register. They do not supply a measured section for the smaller objects here.

[The marker kit](Monuments.inl) uses [four authored stone records](Resources/Monument.json) for colour, trim and crown height. The ring cross, pitched head, taper and covered urn retain different outlines at the second detail level. Pilasters and the small holder are reduced at distance. Each ledger retains its 141 × 256 cm ground envelope. The upper camera and contact bound follows the cap height. The box is deliberately conservative around narrow finials. Blank tablets still need weathering and lettering specific to each site. Row alignment and the paving remain overly uniform.

### The repaired roof in the rendered image

Lighting repeated the nine-frame view at 3840 × 2160 on 9a9a3e3c. I read the pixels at (2150, 225) in all nine original PNGs from each pass. [Material](../Saved/OrraMetal/Lighting/L07h-Materials/0008.png) stayed at RGB (27, 90, 68), [depth](../Saved/OrraMetal/Lighting/L07h-Depth/0008.png) at (184, 184, 184), and [colour](../Saved/OrraMetal/Lighting/L07h-Normal/0008.png) at (11, 16, 22) except a green value of 15 on frame 3. The nearer gable closes this sightline. The former wood/slate switch no longer occurs at this sample. There are other rendering changes between the builds, including ray tracing, so this is local confirmation only.

### Receipts for the subsequent churchyard pass

- [Markers in the rain](../Previews/Reviews/Environment/Monuments04/0008.png) on dcd28118, 3840 × 2160. GPU median 20.019 ms, p95 49.520 ms. [Receipt](../Saved/OrraMetal/Environment/Monuments04.json) and [timings](../Saved/OrraMetal/Environment/Monuments04.log).
- [Churchyard walk](../Previews/Reviews/Environment/Churchyard04.mp4) on dcd28118, 3840 × 2160. GPU median 13.658 ms, p95 15.167 ms. [Receipt](../Saved/OrraMetal/Environment/Churchyard04.proof) and [timings](../Saved/OrraMetal/Environment/Churchyard04.log).
- [Water with hardware rays](../Previews/Reviews/Environment/Quay04-hardware/0008.png) on dcd28118, 3840 × 2160. GPU median 42.106 ms, p95 98.762 ms. [Receipt](../Saved/OrraMetal/Environment/Quay04-hardware.json) and [timings](../Saved/OrraMetal/Environment/Quay04-hardware.log).
- [Water with software rays](../Previews/Reviews/Environment/Quay04-software/0008.png) on dcd28118, 3840 × 2160. GPU median 18.016 ms, p95 55.848 ms. [Receipt](../Saved/OrraMetal/Environment/Quay04-software.json) and [timings](../Saved/OrraMetal/Environment/Quay04-software.log).

These are offline samples. The [live retry](../Saved/OrraMetal/Environment/BellLive04.log) is independent of the movie.

## Foundry08 environment review

The [environment atlas](EnvironmentAtlas.md) links the native street, court, river and sewer controls to original records and game references. Live presentation missed 33.33 ms on 126 of 132 intervals. Rain streaks, repeated paving and weak distant depth remain failures. Character movement and input are unchanged in this environment pass.
