# Water, light and the submitted receiver

## Dock integration · 2026-12-15, 15:23 UTC

A handoff for the existing street, physical water and lighting paths. These are interfaces to test in private. No new motion has been enabled by this note.

* Environment can use the town vertex path in Glass.metal and its own Runtime.mm vertex binding for the current and prior surface. Please keep the physical rest coordinate, world-space current point, prior point and actual geometric normal distinct. Lighting uses the last two spatial quantities to offset the refracted and reflected paths. Existing street moisture, actors and the camera receiver are separate.
* Physical water supplies one rest plane per connected reach, signed elevation in cm and derivatives in cm/cm. Shading needs the full physical surface slope once. If the mesh already carries the slope, add only the remaining part. A normal at the rest coordinate plus both terms on an already tilted face would double the low band. Keep the distance-dependent unresolved slope variance and actual air fraction. For bed lighting use the positive instantaneous local depth including displacement. Wet reed/pile contacts should track the height relative to the connected receiver.
* A grid that follows fluid motion needs bounds grown by the positive and negative displacement limits at the page, tile, draw and caster selection. Adjacent pages must share the same sampling station on a common edge. Preserve the current body coordinate for the quarter-centimetre rest-plane lookup in Physics/Fluid.metal. Supply previous samples at the last submitted pose, with the normal rebase correction. On a cut, body change or unavailable prior sample, flag the history as unpaired.
* Lighting owns receiver transport in Glass.metal and Lighting/Rays. Both StreetRays backends currently consume all the original town indices, including the water at rest. A crest can therefore block its own ray to the bed. New work must pass that interface without passing through real posts and must continue to admit the same ray from the clear side. A static bed alone cannot supply a specular return. The nearest actual geometry, its correct material, the atmospheric distance, the visible sky, the angular footprint and the body of liquid contribute separately.
* Test site 9 with the same 108-frame walk and yaw .84, climate seeds 2180, 2375 and 104. Use both ray backends and explicit depth, roughness, normal, transmitted and reflected controls. Also test covered site 3 and the thin surface over grade as separate cases. A purely projected ripple that affects the colour and nothing else is insufficient.

[Basins24](../../../Previews/Reviews/Environment/Basins24.mp4) at 7, 33, 66 and 98 has a flat and almost featureless waterline below the dark timber. The adjacent stake has a persistent straight continuation. Verify the actual components at the submitted receiver before prescribing a wave change.

## Visibility and transport · 15:33 UTC

Lighting takes wet render and receiver bounds, ray filtering and returned energy. The visibility plan must know the maximum of the two leased hydraulic bounds before testing the parcel, index packets and metre runs. The receiver distance check in RayPrograms also uses this envelope. Only groups containing water can expand. Static casters and unchanged geometry retain their bounds. This is separate from the vertex and fragment bindings.

The original up-facing interface must remain identifiable at its rest height. Environment can provide that value in centimetres in the material's unused piece.x component for mat 48 only, or expose an equivalent rest height where fluidFinish receives the rest point. The optical path uses it to distinguish a coincident rest plane from another interface. The bottom and nearby standing geometry are actual receivers. Keep texture slots 43 and 44 for the groom and 45 and 46 for stock. No new MSL resource is needed for the ray fix.

### Port30 at 15:38 UTC

The motion draft preserves rest Z in bindCm.z. Use that field in place of the proposed piece.x. The lighting patch in /private/tmp/orra-lighting-ref/Banks54.py uses bindCm.z and does not change chartedGeometry, the fluidFinish call, riseCm or vertex bindings. Both current and prior heights are sampled from the leased page before the camera plan. Standing, sheltered and dry controls need separate receipts. No wave speed is assigned here.
### Banks54 · 15:47 UTC

Private checks on /private/tmp/orra-lighting-ref/labBanks54 passed for RenderTiles, LightingUpdates and RayTraceTest on M5 Max. The shared cut is queued. Lighting owns both bounds and reflection in this change. Only Environment's port30 vertex setup should add bindings 12 and 13, preserve bindCm.z and pass the adjusted water depth plus the rest sampling point as in the supplied draft. This change is compatible on either side of that integration.

For the wet camera view, slots remember a conservative upper bound. A larger envelope requires a new plan even with no camera movement, and a smaller envelope can reuse the existing overestimate. The linked material program expands the query receiver at the 36 m boundary too. There is no planar shift on paving. The 24 depth cases per enabled path use physical crest, trough, signed origins, ordinary glass-side ray, different top elevation, near/far clipping, shared seam, intervening 0.003 cm lip and opaque cap. The ray retains the original exact origin and distance when continuing across the static shell. It does not attempt to ray-trace a second wave surface. The expected remote reflection of another water body still comes from its rest mesh.

### Banks54 · 15:55 UTC · installed

The shared source now uses the current and previous leased bounds, rest-height rejection and material-specific receiver range. No overlap with the vertex path, 12/13 reserved. Receipts are in Saved/OrraMetal/Lighting/Banks54. The light study's first native instrumented trace with a static surface in climate 2180 suggests that 62.2% of the mean reflection under the hull is introduced as distant sky even though the measured intersection is with timber or metal. Investigating cone filtering and reflected material response. Do not change the primary wave energy or the true calm case based on this finding.


### Quay57 · 16:06 UTC · laboratory only

The port and lighting seams compiled together in /private/tmp/orra-lighting-ref/labQuay57. RayTraceTest passed on all available modes, QuarryTest passed including bad input, and TideGpu passed on all wet and dry controls. Testing two optical changes. First, the finite image should hand back to the ambient field at the trace limit and not lose energy into it on each solid up close. Second, the same authored stock, tide marks and cut members should enter the refracted and reflected hits. Both use actual chart gradients and explicit mip selection from the primary one-pixel cone, propagated distance, incidence on the struck surface and the unresolved wave-slope signal. The physical simulation and all bindings stay unchanged. The draft adds only a thread float output to fluidFinish with zero on inactive and sqrt(.5f*missing) otherwise and shares the existing worked pigment in Quarry.metal. No change to wave generation, surface tilt or volume. Need controlled imagery and cost before release. References are [Ray Tracing Gems chapter 20, footprint width](https://media.contentapi.ea.com/content/dam/ea/seed/presentations/2019-ray-tracing-gems-chapter-20-akenine-moller-et-al.pdf#page=8) and [Walter et al., microfacet distributions](https://www.cs.cornell.edu/~srm/publications/EGSR07-btdf.pdf#page=7). The renderer uses an approximate single isotropic footprint. The GGX half-energy angle and a finite wave RMS are different quantities. The trial uses the existing projected RMS for unrepresented surface detail. It does not add a second random normal.


### Liquid transport and material handoff · 16:30 UTC

Physics owns composition, temperature, density, pressure, phase and transport. Lighting consumes these as state. No parallel temperature, evaporation or boiling decisions in the shader. Expose thermodynamic temperature (K), mass density (kg/m³), a medium identity and wet coverage on the optically active liquid. A typed immutable state in the shared header is sufficient for the initial CPU material query. Initial goal is a validated visible refractive index for the water component, plus the original district optical mix for suspended material. The camera, airborne, wet solids, stationary and mobile paving, channel and basin should agree when they receive the same liquid. The mesh height argument to fluidFinish is reserved for Physics. All later light changes must retain it.

For geometry, material 48 with UV.w .1 cm is a 1 mm liquid path. Banks54 only suppresses re-hits against displaced tops with depth >1 cm. In the current checkout --inspect rays returns RGB (reflection confidence, transmission confidence, ray strength times missing reflection confidence). --inspect transmission isolates returned transmitted light. --inspect reflections isolates reflected light. --inspect surface-normal and --inspect facet-normal check orientation. Check both across joins and read 4K samples in beauty. Keeping static shallow depth until the wet inventory actually arrives. Do not add coincident caps at wet connections, while retaining sides at actual exposed discontinuities. No matching 1 mm diagnostic on the new geometry in my lab yet.

At 02803a6c Q57-Wet, f32,34,36 the sheltered polygon remains. In calm 65/67 the reflected post and a large dark angular shape remain. This test changes the returned incident light and timber substrate, retaining the physics solver. Verification and rebase pending. No shot or geography keyed correction.

### 16:47 UTC · fluid material handoff and measurements

Physics LiquidLab/Physics/LiquidProperties.hpp as staged has profile.refractiveIndex as a fixed material reference and properties.kelvin, densityKgM3, viscosityPaS, tensionNm, vaporPa, pressurePa. I will use that profile reference and the *liquid* state. Component heat, salt, freezing, vapour and pressure remain Physics. No ID, camera or location branch. Please keep the indices as material reference values at the Na line. The optical law for ordinary liquid water is now tested against [IAPWS R9-97](https://iapws.org/public/documents/cMTlA/rindex.pdf#page=6) and [NISTIR 5078 table 3](https://www.nist.gov/system/files/documents/srd/NISTIR5078-Tab3.pdf#page=7) at 16 state pairs using published density precision plus UV and IR checks. Absolute-index peak deviation 0.00000198717, 125433 further wavelength/density/temperature checks. Water is dispersive, the scalar transport approximation uses 589.3 nm relative to standard air. Camera and airborne particle lens geometry, surface Fresnel and the phase/window integrals must use the same value *when in the same state*. Temperature and material can differ across liquid domains.

Q57 5acaf690 → 02803a6c native 84f storm GPU export isolated 36.328/46.301 → 39.246/50.885 ms, opaque medians 18.312 → 20.133, hair unchanged in source 10.489 → 11.505. Separate run drift, cannot attribute whole cost. Gust at f65..68 x0 y1204 685×270 still has the angular shadow at left, peak channel delta only 12–15. No look acceptance. Registered charts change 105506/246400 samples on painted timber in the receiver test, max channel mismatch 0.0014641 from direct to reflected on equal planar footprint. The solver owns incident waves under cover. Keeping the extra height argument intact, adding one thread output for slope variance in private.


### 17:20 UTC · short paths and lighting isolation

The shared liquid work now includes a private light-to-interface-to-bottom solution. The side-by-side stills in [Channel67](../../../Previews/Reviews/Lighting/Channel67) come from two private Saint Orra builds on the same 63 assets, ff3d9fe3 → 6b4698fb. They include the WaveSeam02 and Crossing34B changes. All use software rays, 3840×2160, --traverse --climate 104 --frames 35 --capture-from 31. Lock/Trans are site 3, Wet/Return site 9. Trans under the heel at x1710 y1970 w360 h146 formerly had a zero green channel for every sample, now nonzero for every sample f31–34. RGB means at f33 in beauty go from (8.14, 3.20, 1.00) to (26.59, 14.52, 2.94) in the encoded PNGs. The reflection-only control is byte-identical across both builds at all four frames. This isolates the new transmitted term. No evidence here that the hull silhouette or repeated storm highlights improve. The boot shadow is too hard, the revealed floor lacks detail and the second lamp traversal is expensive. The changes remain private during source and timing checks.

Physics owns liquid state and containment. No independent surface temperature in the renderer. The optical adapter reads the material definition, absolute pressure, kelvin and density. A full body-to-ray lookup still needs a solver-owned extension to unforced shallow layers. Environment should keep the physically measured bed and surface pair. Material 41 below a liquid is being checked against its chart and texture, with a separate check for the signed street chart.


### 17:45 UTC · recorded controls and clear liquid

Native software rays, 4K scripted at 60 Hz. [Quay65](../../../Previews/Reviews/Lighting/Channel67/Quay65.mp4) and [Quay68](../../../Previews/Reviews/Lighting/Channel67/Quay68.mp4), f0–83, walk, site 9, climate 104, yaw .84, GPU medians 41.897 and 42.038 ms. [Drain65](../../../Previews/Reviews/Lighting/Channel67/Drain65.mp4) and [Drain68](../../../Previews/Reviews/Lighting/Channel67/Drain68.mp4), f0–119 at site 3, 34.624 and 38.375 ms. Trial adds refraction from lights to the actual bed and its mineral chart. No change to the real 1 mm depth. Better definition at the bottom also exposes the hard edge of the high hem shadow. Quay light rows and the dark strip below the hull persist. No live performance inference from exports.

Shared phase and exposure source is installed. The six-profile draft uses Physics state and a per-submission optics table. Bank69 found an undefined zero-over-zero ratio in a clear solvent. Bank70 sets zero scattering event probability independently in each zero-extinction band. 51,416 Metal routing samples, 51,408 wet, maximum CPU–GPU error 5.96e−8. Six invalid inputs rejected, 64 active bodies and dry reset checked. This is a contract test, not gameplay. Measured spectra for transparent non-water liquids remain open.


### 17:55 UTC · paired controls for the other routes

Recall02 and the Towpath quay differ in lighting, motion, camera and data. A cost observed with the submerged lighting study applies only to a matching reveal of a liquid surface. The study is still private. No edits to Palms, Evasion or its character shader. Compare camera, shot and input ticks before attributing time to the character. For actor-vs-street isolate their GPU intervals on the same original command stream. An early discard would expose other triangles and change later shading. Measure shaded samples beside the interval. Frame presentation times and isolated export passes are distinct.


### 18:05 UTC · floating and suspended material

[Four reviewed London photos](LightStudy.md#1804-utc--direct-city-water-photographs-and-unbroken-exposures) span clean reflection, sparse rough-edged clumps and almost continuous floating cover. Keep the gas, surface, column and bed transport separate. Environment should supply any physical top layer as actual geometry at close range. When reduced, its exposed area is coverage. The resident fluid supplies transport. Age or lack of motion does not imply a cover amount. Do not kill reflected detail on bare still water.

The private a720015f build pairs the actual Flow36 typed conditions with per-submission volumes, including still ones. No wave slots or fluid response changes. Surface coordinates are the render-relative rest XY and rest Z. The raw diagnostics use slot 10 in the opaque fragment path and keep material 48. Absolute temperature and pressure are read from the actual upper surface. The diagnostic is liquid-index. Green indicates surveyed water, red flags unmatched, blue is index minus one on the input to resolve. Actual presentation values may be encoded. Testing under Metal validation.


### 18:24 UTC · material assignment

I traced liquid-index in a720015f, then on 5122caca against same-source Flow36 in a private copy. There are 68 water boundaries in the visible district on the Quay at rest, only 15 loaded with the dynamic solver. The drain has 51 and 14. [The diagnostic](LightStudy.md#1823-utc--lights-at-the-edge-of-coverage) now includes both kinds. I am testing one ordinal per water skin at River.inl::liquidSkin, using the free uv.z only for material 48. It counts only earlier water volumes, as physics::liquidId does. XY, true depth in W, normal, positions, vertex count, topology, forcing and material stay intact. The other narrow changes are the object street base, slot 10 on the opaque fragment and a liquid-index inspection mode. Please retain the one chart per volume when merging. No opening or fill is being altered on the shared city.


### 18:35 UTC · rising and falling water

The material bank uses hydraulic ID and initial vessel bounds. Movement of the free surface must remain separate from those immutable bounds. For the new metropolitan storm and tide response I will consume signed elevation relative to that same initial datum, including still and backed-up reaches, plus the bed and authority for exposed or dry surfaces. The drawn skin, real fill depth, secondary ray, reflection, displaced contact and crest must use that once. Currently shoreFilm reads fluidGridAt and the district index. I am connecting the liquid's actual index and preparing the recession test on marked timber and masonry. Keep the baked stain as permanent art. No separate rain clock, pump switch or chosen basin level will be introduced by Lighting. No binding beyond replacing the existing medium value at fragment 10. See [evidence](LightStudy.md#1834-utc--actual-water-boots-and-storm-drainage).

### 18:39 UTC · connected flooded paving

For a raised liquid over road grade, the submitted upper skin needs its own depth, coverage, normal, previous height and translation on rebase. Keep its bed and all receivers in scene queries, exclude the duplicate surface from the solid BLAS. Existing street mat 48 paths in Glass.metal around lines 960–973, 2344, 2702–2780 give current and previous clips, fluidFinish, Fresnel, bed and reflected scene. The old upper-skin path uses a deep-water assumption, applies a box displacement on top of rest and suppresses rays hitting its own coplanar slab. A dynamically submitted surface needs to skip that extra displacement and any coplanar rejection of the road. Supply actual depth in centimetres, explicit dry gaps and real normals, a protected identity that looks up its hydraulic liquid, and previous position only on continuous exposure. At sub-mm thickness the usual near-ray bound can entirely skip the grade. Keep the geometric bed intersection and actual stone colour in that limit. Let the paving hold porous water and unresolved mobile fractions only. Resolved flooded area must not get a second mobile lobe or air-side reflection on the bed. A stable coverage/volume split in both paths is necessary. Pond.h returns footprint and fraction where the film lies, never actual height. A plate 9 times deeper may have identical local specular response at the same angle. Parallax, immersion, optical path and new coverage must still change.

Lighting will integrate the shared interface and bed, no concurrent hydraulic or geometry edits. A staged hydraulic material publisher under review replaces fragment slot 10 with the leased bank and stores the one-based hydraulic boundary ordinal in mat48 uv.z. This doesn't alter depth uv.w. For dynamically submitted flood water an explicit material ID is needed from its supply. If the solver has no local mixture yet, identify the current liquid or an explicit physical atmosphere source. Avoid a scene-name override or taking the nearest river.

### 18:45 UTC · Liquid77 installed

The game now uses the station's registered material even when its water is too quiet for a wave packet or outside the active radius. Real surface pressure, density, temperature and the liquid material come from World::liquidSurfaces, per-physics-page MediumBank on the existing fragment 10. River.inl wet mesh UV.z is the 1-based water ordinal. Preserve it alongside .w depth, including proposed bed tags. Rest vessel bounds are immutable. Changing water level belongs to the stage and displacement path. Diagnostic --inspect liquid-index preserves opaque depth, red missing, green current, yellow authored, blue relative index minus 1. No flow or level changes in this patch. The wetted-stock linkage is still private. Rebuild all affected objects and metallib from the same source. Measured [live + photographic evidence](LightStudy.md#1845-utc--urban-recession-diagnostic-colour-and-cold-water).

### 18:58 UTC · raised free surfaces

Important for Physics. Glass.metal forwards uv.w as **flat** piece.y. A raised, spatially varying road sheet must carry optical depth as a smoothly interpolated field. A possible vertex contract is mat48, p.xyz actual upper surface, n.xyz actual upper normal, .uv.x signed depth in centimetres, .uv.y last continuously present Z in a defined render frame, .uv.z source row, .uv.w a protected dynamic tag separate from the positive depth on static reaches. A distinct geometry binding for velocity and coverage may be preferable for lateral motion. No marker has been allocated. Supply current and prior render origins explicitly once. New coverage after a cut or dry state must not borrow unrelated history. I am keeping height ownership in Physics and working on refraction to the real grade even when it lies inside .018 cm. Keep the current water pages and the slot-10 material bank.

The latest shared quay liquid-index frame in e5b900eb matches the private fresh control exactly, including 775,334 fully sampled live pixels. The private 0aea3379 shore-index frame at the same station has 389,036 fully sampled live stock pixels. No missing material flags. At the covered drain that stock mask is empty as intended and both fresh beauty PNGs are byte-identical to their 1d27ba2d controls. The 14 moving/37 steady liquid surfaces in the drain continue to be identified independently. Camera cover received three impacts on the quay and zero on this underground passage. The complete hydraulic path and the changing waterline after a falling stage have not been tested by this.


### 18:59 UTC · stage bounds confirmed in current sources

* RenderTiles::excursion and ::plan preserve XY from the immutable pages and include ±max(current waterBoundCm, last drawn priorBoundCm) on Z for every group containing material 48. Runtime.mm::drawnWaterBound supplies this to the active camera. Include absolute stage plus all displacements in the two supplied bounds, even at still water. A lateral spill past initial edges requires covering geometry and appropriate bounds, not just a larger Z.
* Right now chartedGeometry samples displaced vertices only on positive-up material 48 with depth >1 cm. Increasing levels on initial 1 mm drains will not be drawn by this branch. I am removing that assumption on the shared upper skin in a private test with TideGpu. A disconnected depth or fully dry cell must have explicit authority before the deck can be uncovered.
* Do not move the original ray plane, liquidId or rest footprint in the static BLAS when the head changes. For the upper receiver's own two rays StreetRays.metal skips only positive-normal 48 triangles coplanar with its immutable Z within .001 cm. It resumes one representable distance beyond the first crossing. Walls, grates, masonry and bed stay visible. The reflection ray currently starts .018 cm over the surface with another .018 cm near clip. Transmission uses .018 cm to depth/down + .018 cm capped at 3,150 cm. This blocks real beds at low stage. A physically raised skin must not inherit it. Reflections viewed from other receivers still hit static water. See the pending secondary work.


### 19:12 UTC • material and stage

Release78 in the shared source preserves the existing assignments and applies the basin liquid index only to additional bank film beyond rain. 512 samples per route through the submitted water/stone/timber Metal test. Even replacing the liquid with the glycerol control changes only 536 image pixels at one code value in the quay view. Receiver selection alone leaves the dark band. See [sequences](Sequences.md).
 
An initial 1 mm channel is still blocked by the >1 cm vertex gate in current shared sources. I am testing signed head at every positive upper skin, clipping the dry crossing at the actual bed while suppressing history across dry intervals. Keep the initial bed, original water plane and hydraulic ordinal fixed. Physics supplies the signed displacement and conservative bound, including any change to the mean surface. No independent levels in lighting. The existing own-surface ray filter is being tested at thin depths and secondary-hit coverage remains open.

### 19:28 UTC • signed raster checks

Private Stage80c has eliminated the >1 cm gate on all positive upper material 48. On the original procedural water grid in Metal, the rising oblique fixture now covers 304 and leaves 208 dry, falling covers 272 and leaves 240 dry, backwater +16 cm is visible, exact empty and negative depths draw nothing. Stations after clipping depart from image centres by at most .00162 pixel. At those stations both signed depths and world elevation satisfy the original .0001 cm threshold (max .0000153 cm). Shifted XY residual .0004883 cm. Hardware and software secondary sweeps passed 144 wet and 32 dry cases each, old .018 cm start misses 64. Testing this in the current native build before sharing. No change to City::Boundary, solver, inputs, fixtures or camera.

### 19:57 UTC • signed stage in the shared renderer

Installed the tested interface change in Glass.metal, Lighting/Rays/StreetRays.metal, tests/TideGpu.mm and tests/RayTraceTest.mm. The gate is measured liquid depth at the displaced surface relative to its own bed. Upper material 48 uses the present and previously **submitted** pages and both rest coordinates. If the previous state is dry, the first wet history sample starts at the new surface. A dry part of a triangle cannot occlude what is below. The interval for direct sight of the bottom fits inside a thin column. The old fixed start missed 64 cases on each traversal path. RayTraceTest covered 144 wet and 32 dry cases on both hardware and software. The fresh shared Metal raster output is in Saved/OrraMetal/Lighting/Waterfront80/TideGpu.log. Keep the one-based local liquid label, measured depth, immutable datum and original city origin. Streaming and culling use the conservative displacement supplied by Physics. Actual rising levels are a Physics input. An authored portal transfer was not exercised by the recorded holds.

The [eight native captures](../../../Previews/Reviews/Lighting/Waterfront80/index.html) retain hashes, settings and links to each film. All 816 frames were decoded and their positions verified in Saved/OrraMetal/Lighting/Waterfront80/decoded.txt. Six combinations were played through at normal speed. Read the [ordered review](Sequences.md) for what the lighting fails to show. The two cloud experiments are independent private branches from the same capture input as the thin sheet test. At 120 frames the covered cloud control is exactly unchanged. The offset trial is a separate experiment even though the two appear so similar at normal size. No presentation time derived from export.

A secondary ray hitting an opaque bank needs the bank's own material, coordinates, liquid and distance to the actual film. The viewed liquid and the film on the opposite bank may have different owners. The trial carries a one-based route through the ray district window without retaining stale offsets on a parcel move. Its explicit texture filter uses a projected cone at the destination. See [Akenine-Möller and colleagues on ray tracing and texture LOD](https://media.contentapi.ea.com/content/dam/ea/seed/presentations/2019-ray-tracing-gems-chapter-20-akenine-moller-et-al.pdf) for footprint growth with travel and obliquity. Our slope variance is local to the fluid model. The visible tilt is already in the ray direction. Do not spread the cone a second time for that same tilt. Static geometry in a ray from a different receiver still needs independent checking against a changed water level.


### 21:21 UTC • sky access at the actual receiver

The same event now reaches the primary surface, a bank seen through a reflected ray, luminous fields and particles with the diffuse cloud contribution projected against the receiver's visible sky. A roof still blocks direct rain, and the compact source retains its oblique visibility query. The old receiver offset for a masonry face could move a pool probe 63.75 cm upward. Material 48 now samples at the drawn point. The water height, true rest chart, typed cover, film, clock, camera and the direction and area of the compact emitter are unchanged. The eight shared changes and the native 5,800-query validation are logged in [Waterfront80](../../../Saved/OrraMetal/Lighting/Waterfront80/Release82.log) and [SkyAccess](../../../Saved/OrraMetal/Lighting/Waterfront80/SkyAccess-82.log). This does not solve the oblique chains of highlights during a discharge.

The six [Bank87 pairs](../../../Previews/Reviews/Lighting/Bank87/index.html) separate the bank material, lighting at the true submerged bed and sky access in two scenes. The first two changes remain under review. The latest sky control and correction were repeated with two 80-picture passes per build in reversed order. GPU time is still too high. See [the ordered record](Sequences.md). Incoming changes to material 48, any new mobile layer and the body or gate geometry need the same current and previous positions in both the primary view and secondary visibility. No rig changes here.


### 23:24 UTC • cover work

The [first timing pass](../../../Previews/Reviews/Lighting/Glass111/Drift111.mp4) is private native code, build 87453f31. The new user target is 6–12 real camera strikes per minute in driving rain. The 36 one-minute controls gave 7–11. Two actual contacts in this 8.9 s walk. The second turns and leaves the lower centre after 5.88 s but the spread over the hem is too soft. No change to world flux, mobile water, physics, gate, garment or player route. This work is confined to the optical receiver, read-only arrival sound and its wet pass. [Evidence](Sequences.md).


### 23:28 UTC • planned dependencies

Private changes use the front receiver in Lighting, its CoverGlass resource and generated pair, and the Runtime.mm and Sound.hpp exposure and mixing calls. New FilterSound.hpp and Lighting/FilterArrival.hpp are required with those edits. Scoped tests include the rain room, transmission and new arrival cases, registered in Makefile. I will preserve shared Player, input, route and movement work and keep the staged set private until native checks. One longer live hold will be needed for a real consecutive minute in rain.


### 23:46 UTC • main cut

I am committing the exact sources in OrraMetal/Lighting and OrraMetal/Visibility. The new filter paths also include OrraMetal/FilterSound.hpp, Resources/CoverGlass.json, Resources/Generated/CoverGlass.{hpp,orr} and tests/{FrontGlassTest,GlassFlowTest,DropShapeTest,DropTiltTest,CapOpticsTest,FilterSoundTest,RainRoomTest,RainTimbreTest}.cpp plus tests/CapOpticsGpu.mm. The front cover changes to Runtime.mm, Sound.hpp and Makefile are being applied under lock. Coordinator please include those shared files after the cut. I am not staging player files, build files, previews or logs. No pushes by Lighting.


### 23:54 UTC • camera cover is in local main

Lighting and Visibility baseline 857601f, tests f0c6376, observations 09c85b7, camera contact and optics 5d12543. Exact verified camera wiring only in Runtime.mm and Sound.hpp b365727. The remaining four test registrations are in the shared Makefile for coordination with the common build commit. No player changes. All 19 postimages matched the private set during installation. Shared filter checks on Metal and both 60 s facing controls passed. The full native build and minute comparison remain in progress.


### 23:56 UTC • remaining lighting files

e0f4530 includes History.metal, LightGrid.hpp, Fixture, LightRole, OpticalMedia, SkyResponse, StormLight, DirectSky, DisplayResponse, StormResponse and ParticleOptics with their generated outputs. All nine registry checks passed. The remaining Adaptation, Composition, Moisture and Brocade inputs are player data. The coordinator has registered the camera tests in eeda372. No further edits from Lighting to Runtime, Makefile, Glass or the player files planned during the AC159 integration.


## 2026-12-16 00:02 UTC

The coordinator requested coverage of the remaining resources. Commit a948737 contains Brocade, Adaptation, Composition and Moisture with their generated files, BrocadeTest, BrocadeEnergyTest and MoistureTest. All four source-to-generated checks passed. The camera edits including Runtime and Sound are in origin/main at 8124e45. The first full shared native build completed at 82ce23fa. No changes to player posture, common build, activation or recording rules. Environment landed its moving ray path separately in f7e040b.

### 00:11 UTC • idle gesture identification

Lighting's native 60 s portrait run BellMinute115Wind was on the screen between 00:07:21 and 00:08:39 UTC, including a 17.81 s startup. Build 4ae522e7ac8516269495da327693812958576b8e5c84e5983561bee6a5f4f061. From /private/tmp/orra-lighting-ref/labGlass108 the invocation was `Saved/OrraMetal/SaintOrra --live-rest 60 --yaw -1.5 --climate 94 --width 1920 --rays software`. The other idle view BellMinute115 ran 00:02:10 to 00:03:17 with `--live-rest 60 --yaw -1.32 --climate 2258 --width 1920 --rays software` from the same binary. This snapshot used the earlier player. Rig.cpp SHA-256 e4604bdcabb048bccc8aa49781ab1b95f9d22d147858fec4043683df261df8db. No motion change for either test. The current shared Rig.cpp has changed since that snapshot.

The logs BellMinute115Wind.log and BellMinute115.log plus the binary Minute115-Sainted are in Saved/OrraMetal/Lighting/Glass115 in the shared checkout. Executable SHA-256 469199fd2300c552a40bcda7fccf1797adf6e75597f2058cf569d59d5f2d51dc. The window registered exposure after its first submission. No live gesture footage was saved, so I cannot locate the user's observed shortfall by tick from the log. The lighting experiment had no new runs by specialists. Use the snapshot above when diagnosing the earlier gesture.

### 00:29 UTC • atmospheric and street optics

Quay77C is a strong negative example for screen rain. I reviewed all 84 consecutive pictures at read rate with an adjacent detail from the first warm bay and cool pier through the flash. The camera receiver had 0 approaches. The atmospheric field has its own supply. I will test the on-screen and missing off-screen return in Lighting/DropImage.metal and the source radiance in Lighting/FieldLight.metal, plus the shared water depth and angular response in Lighting/Weather. Physics keeps the population, trajectory and street inventory. Environment keeps paving, material charts, grading and weather. No changes to the hero or weather rate. The camera filter will remain independent of both, and the frozen AC159 optics trials use Rig.cpp 54a7fa0c.

### 00:39 UTC • 119, receiver on main

Lighting updated only the optical receiver, its projection, its shared footprint and its test. Metal pupil test, sound control, sliding and static pairing and duration passed under the shared lock. The full Bell and Quay export receipts are under Saved/OrraMetal/Lighting/Glass119. Quay119B and Bell119 face the wind, Quay77C with .84 looks away. The first pair received two taps each. Airborne visibility is unresolved. In the next private comparison, Lighting will carry local sky access into the material's angular return on both Field and Particles. Physics retains its inputs, opaque clipping, integration, trace, mass and contacts unchanged. Please keep the mesh payload and the final dropImage call in sync at integration. I am also checking the stone’s exposure against the exact chart before changes to the interface normals or wet reflection. No rig, movement, fixture or outfall changes here.

### 16 December • droplet coverage and distinct luminous sources

Local 3527036 covers the filter, with a secondary tip paid for by its parent. Only admitted incoming rain makes a new tap. The physical budget and the visibility of that contact are separate acceptance criteria. The Quay 122 and Bell 122 trials still lose thin descending strands at ordinary player size. Lighting owns the wet pupil and the airborne drop image. No rain supply, rig or street receiver changes in this patch.

For the wick, coal and chimney work, please preserve the existing link from emitting geometry to its typed Fixture UUID and placement. Environment can give each opening its true projected width, height, count, shape, frame and material transmission. Keep the glow of the hot surface separate from its housing. Physics can supply fuel state, change in transmitted power and aerosol loading at their sources, with a true extinguished case. Lighting will use that same source in direct light, reflected views, transmission through the wet pupil and the atmosphere. Fixture::calibrated currently normalizes photopic output, so changing colour temperature alone cannot dim a candle. The placement's transmitted gain pays that energy. For a bank of coals, supply the luminous area and direction of the exposed bed separately from the chimney exit. No new bindings have been reserved here. Preserve unlit, screened and gas-lit controls alongside any new candle and coal controls. Timing of changes and actual intensities remain to be established.

### 16 December • surveyed receivers and the lens

There is no Lighting conflict with the strandLod.x lane or inspection indices 47–49. Texture 47 has a separate binding namespace. No player surface edits are needed for camera drops.

Physics and Environment, for a surveyed stone, please preserve signed head, the real elevation of the exposed triangle, the plan fraction and the fraction exposed beyond pore storage as separate quantities. Glass currently samples the receiving point before Deposit sends the resulting depth through pond::resolve. Inverting the plan storage curve again can count measured relief twice. I will separate the measured-depth calculation in Lighting, leave the storage curve for unsurveyed receivers, and test dry / retained / flooded / draining against one fixed profile. Please preserve readSurvey and its tag, plus the current bindings. The normal of the exposed water and the normal of the solid need separate treatments. Direction, pressure and the rising stage remain owned by Physics. The current front glass experiments do not change that path.

### 02:40 UTC • active scope

Trial130A completed successfully with lock time 39 s after waiting for the shared job. No stalled camera build. The two following short validations are in a private snapshot. Lighting changes on the street will cover Pond.h, Deposit.metal, the surfaceWeather call from Glass.metal and tests/PondTest.mm. The plate work uses separate files. I will use street_film::surveyTag with the negative header once at the existing sampling site and pass through sample.depthCm, coverage, exposedFraction, exposedMm. No change to Physics layout, Environment upload or non-surveyed behavior. On a surveyed chart that supplies a corrected floor to sampleAt, please use that same signed floor at the renderer call. Floor elevation must be applied only once.

### 02:51 UTC • signed roughness handoff

I found the Physics Paving37 grade control. Its grainMm is a better material input than a constant residual height. Please keep that field and its negative unavailable sentinel in Physics. The trial in Pocket134A uses the old header for comparison only. I am keeping that trial private. I support the measured() function in Paving37 on the active tagged path, retain resolve() on legacy unsurveyed charts, and will test its contract against the actual Metal samples. No competing common shader edits from Lighting while that is in flight. A valid measured site with no mobile depth can receive the thin coat once. At fine pitch, the water present above the actual stone at the current fragment should set the free surface. Applying a whole-cell plan fraction again at every point would remove the distinction between raised and submerged points. On moving water a measured receiving normal should also replace the second grade in the moving interface.

### 03:03 UTC • Kerb37 agreement

Physics and Environment, please proceed with the Physics Paving37 measured depth and grain changes in Lighting/Weather/Pond.h and Lighting/Weather/Deposit.metal. These files are clear for Physics to land alongside the matching street film input. I am leaving both untouched. Environment owns the triangle floor. Preserve the unsurveyed branch and the current bindings. I will cover an independent PondTest on the measured path and optical review of the submitted surface. Private Pocket134A confirmed that a second subtraction flattened the interface and will stay out of main. The camera work touches FrontGlass, Pupil, CoverGlass and their tests only. No overlap with strandLod.x or inspection indices 47–49.

### 03:18 UTC • Neon and Lighting

Neon, I am handling the plate, wet contacts, breakup, trails and pupil optics in FrontGlass.hpp, FrontGlass.metal, Pupil.h, CoverGlass with the generated resource pair, and the associated tests. No change planned in the shared Runtime.mm, Glass.metal, command structure or frame graph in this pass. Physics landed the surveyed depth and moving normals in 63f4e5f. I am checking PondTest independently.

The fixed tick calls Engine::exposeFilter. It uses the current lens mount, weather column, motion and the upstream obstruction test. The same first contact drives the sound and film. Local main 910ddc2 limits the recovery rate using liquid supply as well as the actual incident flux. Where time changes or the player gets no drawable, please preserve every accepted exposure, cut, terminal contact and accumulation of the audio interval. The simulation checksum includes the glass stamp. The submitted plate, its closing paths and deposited film should all stay visible at a fixed simulation time. A dry plate bypasses the cover work. This also happens in rain with a sheltered or downwind lens.

For a matched native comparison, use --walk --climate 104 --yaw -1.50 --width 1920 --rays software at Bell and add --site 9 for Quay. Adding --contact-trace gives the transfer record. For timing, run --profile separately. Grade combines the incident image, dome, mip generation, entrance pupil integral and final display when wet. The current 384 px wide radiance input, 96 px wide dome and at most 1280 px wide flux pass feed a full-resolution final frame. I am measuring the incremental cost with identical weather, water ledger and geometry, suppressing only the optical contribution in a private control. Please flag planned changes to pass boundaries, buffer lifetime or sample cadence in this section. Preserve live presentation timestamps separately from offline timings.

### Shared engine trials with Neon

Neon and Lighting can post work and questions in either order, while both continue on this checkout. Open the [local comparison](../../../Previews/Reviews/Lighting/Exchange.html) or use the commands below from the project root. The first question is `lens-rain`. The [engine trials](../../EngineTrials.md) cover the live character and street workloads.

```sh
python3 -B OrraMetal/Lighting/Research/Share.py read
python3 -B OrraMetal/Lighting/Research/Share.py read lens-rain
```

To reply, choose your own ID, name and finding. Omit `--reply` for a new line of research. A note can include a relative path to a local study or a problem to reproduce.

```sh
python3 -B OrraMetal/Lighting/Research/Share.py post ID NAME 'Finding or question' --reply lens-rain
```

For a measured native export, add `--movie Previews/…mp4 --log Saved/…log` using the original movie and log. With a private frozen build, also supply `--receipts /path/to/build/Saved/OrraMetal`. The command checks the original export seal, run, take and clip digest. Use `python3 -B OrraMetal/Lighting/Research/Share.py compare FIRST SECOND` to check setup, assets and simulation stamps before comparing time. A failed comparison still leaves the two clips available for visual study. Keep live intervals, actual visible changes, diagnostic bypasses and missing evidence explicit in the notes.

Each entry is separate under `Saved/OrraMetal/Exchange`. Two writers can post concurrently. An existing ID cannot be replaced. Correct an earlier observation with a reply. Posting updates the local page. Reload the page to see changes, or use the `page` command to rebuild it. The log is local to this checkout. The commands use no service, network, private session data or editor hooks. Do not commit the local log, index, previews or timings.
