# Contact deposition, retention, cooling and removal

## Scope and ownership

An airborne representative can stand for many real grains. On landing, mass and excess sensible heat belong either to that carrier or to a material chart on a receiver. Choosing how bright or numerous its drawn particles look never changes those quantities. The original [surface model](SurfaceResearch.md) accepted pre-captured dust, held one scalar and scoured it on slip. That representation could neither distinguish cold soot from a luminous grain nor prove that a destination had capacity to accept a lifted packet.

The new [parcel, receipt and lift](Settlement.hpp#L17) keep five solids distinct. [FieldKind](FieldKind.h) supplies a transport identity separate from the [bulk material](Types.hpp) slot. A profile in [Settlement.json](../Resources/Settlement.json) references an immutable [AirGrain](../Resources/AirGrain.json) UUID. A surface [Instance](Surface.hpp#L120) borrows its receiver's finish Resource and owns one mutable patch. Every occupied bin is identified by its profile and stores kg, excess J and effective radius in m. A chart stays keyed to the same receiver across attachment, release and re-entry. [Jolt's material and contact architecture](JoltContacts.md) informs the distinction between transient contact constraints and retained material.

[Commit::deposit](Coating.hpp#L81) resolves a local chart, the matching mechanical entity or shared static coating entity, shelter and the instantaneous film. [Entity::send](../Entity.hpp) dispatches a typed immutable [Request](Surface.hpp#L465) to the Layer. The read service supplies the prior ledger. The [ordered commit](Surface.hpp#L340) verifies its revision and fingerprint before consuming mass or asking the carrier pool to reserve a lift. All proposals fit in fixed arrays. This follows the [Effect description and execution model](https://effect.website/docs/v4/getting-started/the-effect-type). The proposal carries no writable registry or callback. A stale, missing or unsupported receiver returns the original payload. The static surface field and released solids share the same path.

## Capture evidence

- Li, Dunn and Brach’s [normal-impact experiments, Fig. 5](https://academicweb.nd.edu/~pdunn/www.dunnpapers/99LDBjas.pdf#page=1) report a change in restitution at low incident speeds around 0.5 m/s for their steel microspheres. Their [oblique-impact data, Fig. 4 and discussion on pp. 586–587](https://www3.nd.edu/~pdunn/www.dunnpapers/00LDBjas.pdf#page=5) include rebound below the normal-incidence capture speed. This rules out using the normal component alone. Their steel spheres and laboratory targets do not supply scene coefficients for ash, char or soot.
- [Seizinger et al., §2.1.3, Eq. 4](https://www.aanda.org/articles/aa/pdf/2012/05/aa18855-12.pdf#page=3) give the contact mechanics scaling for sticking velocity. With fixed material and mass proportional to radius cubed the radius exponent is −5/6. They also distinguish a predicted speed near 0.1 m/s for micron silica from a reported experimental value around 1.2 m/s. We use the exponent as an adjustable approximation. A silica calibration cannot provide a universal capture speed.
- [Paajanen et al., Figs. 5, 6 and 8, §5](https://users.aalto.fi/~asf/publications/jcollint.pdf#page=4) measured oxide adhesion by atomic force microscopy. Particle and surface asperity geometry affected the regimes of meniscus formation. [Fécan et al., pp. 149–152](https://angeo.copernicus.org/articles/17/149/1999/angeo-17-149-1999.pdf) discuss capillary cohesion and threshold soil moisture in arid wind erosion. These experiments motivate distinct dry and wet responses. Neither determines a universal factor for our receivers. The normalized liquid film is an exposure input distinct from atmospheric relative humidity, absorbed pore water and snow.
- [Tian et al., authors’ abstract](https://pubmed.ncbi.nlm.nih.gov/24605758/) report 0.4–10 µm house dust on five floorings, at 2 and 8 g/m², 40% and 70% RH. The measured resuspended fraction varied from 10⁻⁷ to 10⁻⁴ per walking step. The humidity response depended on the floor type. [Independent walking experiments, authors’ abstract](https://pubmed.ncbi.nlm.nih.gov/31343373/) likewise address environmental sensitivity. We use this evidence to reject a fixed launch amount per frame or footfall. Sliding-contact removal at substantial work is a distinct process. The game coefficients below are provisional and require separate calibration before use for human footfalls.

The [editable capture graph](../Graph/GrainCapture.json) consumes real radius, relative normal closing speed, tangential slip and the film at impact. For a profile reference radius r₀ at the geometric mean of its authored size interval, let B interpolate linearly from 1 to wetBinding. Then

```text
vc = captureMps × (r₀/r)^(5/6) × B
fraction = clamp((4/3) × (1 − (closing² + obliquity × slip²) / vc²), 0, 1)
accepted kg ≤ min(incoming kg × fraction, unoccupied kg)
```

The transition represents unresolved variability within a packet. It grants full retention below half the threshold speed and none at or above the threshold. The sole receiver budget is nominal patch area times its [finish capacity](../Resources/Surface.json). Every species competes for it. The returned [Receipt](Settlement.hpp#L22) divides heat proportionally. Capacity pressure leaves a remainder on the moving carrier. A rejected flight is still the responsibility of its collision producer. The graph handles arrival at a solid surface, leaving settling velocity, airborne drag, transit and free-liquid exchange to their respective source systems.

| Authored profile | Capture m/s | Slip weight | Wet factor | Scour ratio | Launch m/s | Wet linear brightness |
|---|---:|---:|---:|---:|---:|---:|
| Dust | .38 | .25 | 2.7 | .92 | .84 | .68 |
| Soot | .95 | .18 | 3.5 | .29 | .56 | .78 |
| Ash | .35 | .35 | 1.8 | 1.2 | .70 | .52 |
| Ember | .19 | .44 | 2.1 | .54 | .37 | .65 |
| Spark | .22 | .35 | 1.65 | .61 | .48 | .69 |

## One work and mass budget

[Pair delivery](Coating.hpp#L104) subtracts claimed fracture work, apportions half the remaining pair loss to each endpoint and preserves the measured sliding fraction. Only sliding can lift grains. A support at rest, a normal-only load or a fully claimed collision cannot source a flying particle. For sliding work W in J at one endpoint the [lift proposal](Settlement.hpp#L208) starts from

```text
fraction = 1 − exp(−W × scourRatio / (areaM² × scourJm² × B²))
release cost = ½ dm × vc²
available launch work = ½ dm × launchMps²
```

This is an energy-bounded design surrogate. The measured separation energy for each actual grain, asperity and wetting state remains unknown. If the proposals would exceed W, all species share one reduction before any reservation. Removing less than one representable decrement of the source bin cannot produce a new carrier. Excess heat accompanies accepted mass. Attachment and launch work are distinct from carried heat. The skin receives the balance. Ambient flow, wind erosion and equilibrium fallout do not produce independent ledger-side withdrawals.

The emitter accepts a whole species offer or declines it. It must synchronously reserve from its existing pool and must neither throw after reserving nor recursively mutate the ledger. The ledger rejects recursive commits. Refused mass and heat stay on the solid and no launch work is debited. Accepted mass updates held and removed counters. A newly generated delivery after an earlier commit is a new event and remains the caller’s responsibility. The original direct surface API can explicitly transfer pre-captured dust to and from a caller using its returned kg without creating airborne matter. The World entry uses reservations for moving carriers.

## Cooling by event time

[Rahimi Borujerdi et al., Table 1, p. 2360](https://www.fs.usda.gov/psw/publications/weise/psw_2022_weise004_borujerdi.pdf#page=5) list char apparent density 350 kg/m³, true density 2333 kg/m³ and specific heat 1.1 kJ/(kg K). The shared ember resource uses the apparent density for representative porous pieces. Their moisture row gives conductivity 0.596 W/(m K). [NIST, thermal conductivity of gases, air row at 300 K](https://tsapps.nist.gov/publication/get_pdf.cfm?pub_id=926438#page=1) gives 26.4 mW/(m K). The [NIST graphite table, Butland and Maddison fit](https://webbook.nist.gov/cgi/cbook.cgi?ID=C7782425&Mask=2) provides a temperature-dependent alternative. Graphite and char are materially different, so this model retains a shared constant heat capacity through flight and settlement.

[Lienhard and Lienhard, A Heat Transfer Textbook, Eq. 8.31](https://bpb-us-e1.wpmucdn.com/sites.mit.edu/dist/6/1810/files/2024/04/AHTTv600.pdf#page=447) derive the limit Nu on the sphere diameter equal to 2 in stagnant fluid. Thus h = k/r. The [NIST CODATA table, Stefan–Boltzmann row](https://physics.nist.gov/cuu/Constants/Table/allascii.txt) supplies σ = 5.670374419 × 10⁻⁸ W/(m² K⁴) to the shown precision. The following [loss approximation](Settlement.hpp#L108) uses a uniform spherical grain, surface area over volume 3/r and one coefficient per event interval.

```text
Kₐ = 273.15 + airC
Kᵣ = max(Kₐ, reference hotK)
k = lerp(0.0264, 0.596, 0.25 × wetness)
hᵣ = σ × emissivity × (Kₐ + Kᵣ) × (Kₐ² + Kᵣ²)
Q(t) = Q₀ exp(−3 (k/r + hᵣ) t / (ρ cp r))
temperature = Kₐ + Q(t) / (m cp)
```

Q is excess sensible heat in J, t is elapsed simulation time in s and cp is J/(kg K). The partial wet area of 0.25, frozen radiative coefficient and fixed conductivity are modeling choices. The ratio of remaining energies composes over equal-condition subintervals. The approximation neglects contact resistance, forced convection, vapor formation, combustion, substrate storage, ignition and internal thermal gradients. Changing the ambient reference without a contact preserves stored excess heat. A warm grain in a newly wetted spot sees its last sampled film for the elapsed interval. Instantaneous pigment response uses the supplied current film. A sheltered patch and a porous interior cannot be inferred from rainfall intensity alone.

Time is sampled on delivery and read-only display or diagnostic queries. The [retained bins](Settlement.hpp#L121) carry a shared date for the last thermal event. A true mass exchange posts the cooling debt for all bins on the patch. A read calculates the current value on a copy. A refused transfer keeps the original thermal date, so the next successful commit can account for the full interval exactly once. Pending cooling therefore belongs in a comparison of total deposited heat with committed cooling, carried heat and the current read-only remainder. There is no global aging loop. Frozen rigid poses in the dormant archive have no displayed coating until re-entry. A later read still uses elapsed simulation time for deposited heat.

## Appearance, cost and interpretation

- [Spectral optical properties of soot, abstract and results at 550 nm](https://acp.copernicus.org/articles/25/6407/2025/acp-25-6407-2025.html) report mass absorption coefficients of 1.0 to 4.6 m²/g and mass extinction of 1.4 to 5.1 m²/g as the elemental-carbon ratio changes from 0 to .79. The extrapolation for pure elemental carbon is 7.9 m²/g absorption. The transport profile is a nominal aerosol model. Aerosol extinction on a floor is an approximation and varies with compaction, substrate, wavelength and particle aggregation.
- [Smith et al., §4.4.2–4.4.3 and Fig. 5B](https://research.fs.usda.gov/download/treesearch/23978.pdf#page=13) contrast black deposits with highly reflective mineral ash. [Jensen, Legakis and Dorsey, introduction and Fig. 1](https://graphics.ucsd.edu/~henrik/papers/egwr99/rendering_wet_materials_egwr99.pdf#page=1) show how surface and internal liquid can darken or brighten materials depending on lighting. Our authored linear tints and wet brightness are proxies for diffuse surface color. The existing lighting and weather systems remain responsible for directional reflection and specular water.

The [display reduction](Settlement.hpp#L264) computes projected area as 3m/(4ρr). The mass-weighted harmonic mean radius preserves the sum of projected areas when unequal grains of one material merge. It cannot preserve a full thermal distribution. Within one bin the temperature is the heat-capacity-weighted mean. Across bins we evaluate [Lighting’s spectral table](../Lighting/Incandescence.h) at each temperature above its 800 K threshold and sum emitted linear RGB weighted by emissivity and projected coverage. A single mean temperature would suppress a few hot sparks in cooler material. The shader receives one premultiplied linear emission and coverage per stamp. This moves the nonlinear optical calculation out of the fragment loop. The thermal table includes a luminance shoulder, so its output is in bounded game light units.

Each species uses the greater of its projected coverage and its optical depth estimated from mass extinction. The legacy pre-captured dust contribution retains its linear coverage law. Remaining uncovered area is attenuated by exp(−depth). [ContactFinish](../Graph/ContactFinish.json) computes the local color, metallic and roughness response. [Surface.metal](Surface.metal) retains the zero-candidate rejection, exact dynamic owner check, town category mask, facing, slab and radial limits. Only positive-weight deposits can add emission. A squared radial falloff on a disc integrates to one third of the disc area, so dilute projected emission uses three times that weight. Overlap and local saturation cap coverage at one. Mean area is consequently approximate at high cover, clipped edges and oblique samples.

One [stamp](SurfaceFrame.h) now holds 64 bytes with two half4 payloads for cold response and area-weighted emission. The 32-row page is 3,088 bytes and the [draw record](SurfaceDraw.h) 3,248 bytes. Extremely weak radiance can round away at half precision. Neither the page selection nor the emissive approximation feeds back into kg, J or grip. The simulation ledger still holds up to 1,024 material patches and the display retains the closest 32 candidates. A full ledger refuses previously untracked sites. It cannot yet evict a long-abandoned patch or reconstruct individual airborne grains, and does not persist across process restarts.

## Checks and limits

- [Arrival](../tests/SettlementTest.cpp#L34) varies species, size, normal impact, obliquity and wetness. [Rejections and capacity](../tests/SettlementTest.cpp#L70) cover missing and stale targets, bad dimensions, non-finite and negative inputs, a hot partial load, reversed time and full refusal.
- [Optical response](../tests/SettlementTest.cpp#L136) checks RGB through the existing CPU contact graph, a cold control, wet and dry cooling, emissive area, two temperatures, repeated lazy reads and unequal radii. Its output is numerical. A GPU image is still required to establish visible contrast.
- [Removal](../tests/SettlementTest.cpp#L202) checks unresolved withdrawals, shared work under shortage and nested and repeated deliveries. [Paired transfer](../tests/SettlementTest.cpp#L271) exercises a live Registry, static receiver, moving member, rotation, origin shift, all-work fracture, normal-only compression, refusal, partial acceptance, re-entry and deterministic replay.
- The [visual rejection criteria](SurfaceResearch.md#visual-rejection-criteria) still apply. Challenge the recovered coat under the same dry and wet lighting in interactive play and a fresh recording. Reject duplicate mass, a permanent uncooled ember, glowing cold ash, static energy left behind a moving receiver or visible popping from the candidate cap. Only a measured whole-scene run can assess the requested minimum 4K frame rate. The isolated component tests establish neither that performance nor quality parity with the reference titles.


### Prior image evidence

[The Site 9 BellRain07 still at frame 30](../../Previews/Reviews/Environment/Site9-BellRain07/0030.png) shows narrow streaks over dark, broad pavement, a strong rail silhouette, warm lanterns and a smooth stretch of water. I see no separately legible granular contact trail on the pavement. The [older Quay-P08 log](../../Saved/OrraMetal/Physics/Quay-P08.log#L37) reports 2,902 solid contacts, 679 water contacts and zero active coating sites. [The older BellRain07 run](../../Saved/OrraMetal/Environment/BellRain07.log) also reports zero active sites. Rain alone should not create a soot deposit. These earlier runs cannot validate the new transport path. Quay-P08 exceeded 33.33 ms on 28 of 120 GPU frames and BellRain07 reported a 66.582 ms median, so the requested frame-time floor was unmet in those captures. Neither result isolates the contribution of physical surface response.

[The Death Stranding 2 reference at 3:40](https://www.youtube.com/watch?v=Z-hNpb8Ugq8&t=220s) was described by the coordinating reviewer as showing warm local light, nearby sparks and dispersed material. [Lighting’s report at 3:29 and 3:43](../Lighting/Research/LightStudy.md#L12) independently records separation of the showers and lit surfaces. I did not inspect that external clip directly here. The local comparison should show separated material responses through motion at actual receiver positions. An unobserved heat packet, a shared whole-object tint or a full-width glowing strip cannot substitute for a physical contact.


### Sensitivity to an unresolved contact

A [local contact sheet of Resident Evil Requiem, 2:33 to 2:44.5](../../Saved/OrraMetal/study-dRWvuTGzhyA-153.jpg) taken from [the source at 2:33](https://www.youtube.com/watch?v=dRWvuTGzhyA&t=153s) shows the lit edge of the counter and dark upright container holding their positions over several samples before a cut. That stillness gives a small isolated movement context. It is a visual reason to protect settled material from screen-relative motion, spurious release and warming a whole chart at once. Still samples cannot establish material thresholds.

A compact bin has a further limit. [The subpixel radiance model in Sensors, §2, Eq. 1–4](https://www.mdpi.com/1424-8220/8/4/2695) gives a useful precedent for combining separate radiances by fractional cover. Its thermal infrared instrument and remote landscape supply no calibration for the visible material in this game. Using the shared char density, a spherical 0.75 mm radius grain weighs about 0.61850 mg. Seven cold and one 1,430 K grain of that size together fit a wood patch of radius 2 cm at 4.948 mg of 8.796 mg capacity. If the latest grain remains thermally distinct, its projected emissive fraction would be 0.001265625, worth approximately 0.02568 area-weighted red under the spectral table. If the eight grains share one species bin at 18 °C ambient, instantaneous equilibration gives 433.506 K and zero emission. This is a calculated limiting case. The older captures cannot establish its incidence. If a mixed-bed reproduction in play justifies the added state, preserve a separate newest hot mass and heat, keep previous heat in the bulk and debit each lift once against the same total. There is no basis for raising brightness across cold deposits.

### Isolated verification

The existing surface controls and the new transfer cases ran in the same isolated Apple Clang C++20 unit as all 35 rigid groups at `-O3 -Wall -Wextra -Werror`. A separate tiny Metal kernel compiled the real surface function and shared layout with safe math and warnings as errors. It did not render a scene. Repeated transfer produced the same values and final ledger digest.

```text
Surface passed delivery, work, dust, grip, frame, bin and capacity checks with 247840 byte ledger
settlement cap 8.79645995e-06 kg, 3.86648617 J captured and 0.370882942 J refused
settlement ash R 0.4015149 damp 0.3978793 soot 0.02099609, projected 0.0054000002, glow 0.10955811 dry 5.7756901e-05 wet 0 after 0.25 s
settlement shared 9.99999999998e-11 J, candidate dry 2.31949064e-07 kg wet 3.30942051e-08 kg, cooled 0.742309292 J
settlement transferred 4.0554654e-07 kg at 7.58434739e-08 J, 0.239779853 J carried, 0.13204437 J cooled
Settlement passed. Ledger 247840 B, packet 40 B, lift 112 B, draw 3248 B.
```

## What filled the Promenade surface ledger

[Live Promenade 19, lines 41–63](../../Saved/OrraMetal/Environment/Live-Promenade19.log#L41-L63) recorded 2,880 simulation intervals and 885 submissions. Four glowing outlets were present at shutdown. The [moving carrier balance](AirCargo.hpp) recorded 40,104 births, 17,872 incidences, no emission refusal, no lift and 0.000995207 kg retained. This is the same retained amount reported by the [physical coatings](Coating.hpp). There was no shear work, free rigid body, fracture birth, moving debris contact or paving inflow in this run. Recorded carrier input of 0.407560219 kg includes gas and multiple phases. Much of that mass can expire or remain in motion. The difference from settled mass does not measure loss. None of 885 presentation callbacks showed a valid presentation time. The earlier build's 45.342 ms median and 76.812 ms p95 GPU command lifetimes cannot establish a 30 Hz floor.

The earlier summary combined three unrelated limits. The physical store held exactly 1,024 addresses. Its reported 13,437 denials combined the full-store check with an individual material cell's holding limit. The store performed that check before testing the response of a fast incidence. Simply subtracting the count from all contacts would include deflections that would never have stuck. Finally, 778 off the compact page was a maximum over submissions. It cannot tell us how many accepted deposits were rejected by storage, clipped outside the lens or visible in a presented image. That route did not report species or substrates separately. Its exact breakdown is unrecoverable from the old log.

### Follow a physical offer

1. [City outlets](../City.cpp) create hearth and brazier markers. [Outlets](Outlets.hpp) reads immutable [FieldOutlet](../Resources/FieldOutlet.json) records through the current placement, duty, exposure and graph. A 12 Hz source interval converts vapour from g/s and soot, ash and embers from mg/s to kg per release. A fresh light publication carries no retroactive supply. Four hot sources need not be the only sources.
2. [Supply, trace and ordered completion](AirCargo.hpp) preserve each carrier's mass and excess sensible heat. Sweeps use a constituent radius and relative motion in the receiving frame. A release late in the interval has less flight time. [Jobs](../Jobs.hpp) joins all immutable collision results before the sequential deposit calls. One returning carrier can offer its remaining mass more than once. Uncaptured matter can scatter, leave the resolved volume or retire. A re-offer is never another birth. Condensate is outside the five loose [grain profiles](../Resources/Settlement.json), even though actual condensation can change the visible plume.
3. [Commit](Coating.hpp) resolves a live receiver and material before sending the existing typed effect. [Boundary](Boundary.hpp) explicitly maps stone to limestone, and iron, glass and wood to their own bulk slots. [The default collider](Types.hpp) starts as limestone. No lookup may substitute stone for a missing receiver or a material with no finish. The [bound member](Members.hpp) keeps its chart identity on detachment. A new entity handle on restoration does not create a new chart.
4. [The response graph](../Graph/GrainCapture.json) and [landing transaction](Settlement.hpp) first evaluate size, relative speed, obliquity and wet binding. A zero capture returns the full kg and J without requesting an address. A physically saturated cell still rejects eligible mass. Only a viable new record can fail for lack of storage. All unaccepted mass and its associated energy travel back in the receipt. A rejected deposit cannot cool an old sample or wake a sleeping contact.
5. [Service counters](SurfaceService.hpp) distinguish attempts from positive captures, repeated cell merges, partial retention, nonsticking contacts, physical saturation, no eligible family, missing receiver, invalid input, storage pressure and denied wear events. Counts by carrier and by resolved receiving material describe the same transactions. Do not sum both views. The sums of offered kg or J across incidences may count a bounced parcel again. Only actual captured fractions transfer ownership. The [airborne balance](AirCargo.hpp) closes the original, one-time supply. The display log marks addresses as occupied, including dormant ones.

### Retention, order and memory

The [physical ledger](Surface.hpp) stores at most 65,536 exact records. The implementation uses a sorted two-level directory over dense member-local records. The key includes the district or member identity, signed cell coordinates quantized by contact radius and face direction. A typical broad face has a radius of 2 cm. A smaller element uses its own available span. Repeated same-key delivery retains the first location and combines mass by species and harmonic radius. Heat changes on successful exchanges. A display query cools a copy from its last thermal event using the recorded ambient conditions. Perfectly cold material remains mechanically present. No clock, view decision or storage pressure can make it disappear. There is no automatic wash-off or wind loss for motionless solids in this model.

Each page holds 64 sixteen-bit slot references. Overflow splits one page in half. A single sorted directory holds no more than 2,048 page references. The hardware allocation, page split order, carrier list order and sorted key order are different concepts. A change re-identifies its destination by the receiving site at commit, after the revision and digest guards. A different insertion order in an equivalent snapshot cannot redirect an offer to another private slot. [The audio planner](../Runtime.mm) copies a world before its sequence. No per-contact or per-draw ledger copy was added. A copy reserves space once and duplicates only the occupied rows and their index. The checks below count C++ payload bytes, excluding allocator metadata, operating-system page granularity, render buffers and the rest of the world. They are not process memory or timing measurements. No binary resource format changed. In-memory simulation copies retain the history. This does not add an on-disk save format.

[Resident submission](Coating.hpp) iterates the smaller of the physical inventory and live receiver set. The large-inventory path merges sorted static and fixed members with at most 256 current rigid addresses. It never walks entire earlier districts. [Visibility](SurfaceLens.hpp) rejects conservatively outside the guarded volume before doing a thermal read. [The observer](SurfacePacking.hpp) retains all visible charts through 1,024 and invokes the existing optical ranking only for genuine overflow. The earliest material-chart order resolves exact ties. The selected rows return to that physical order before mapping opaque and transparent instance addresses. Slot 9, the hash directory, per-fragment support and Metal layout are unchanged. Extremely dense visible regions can still exceed the draw budget. The physical history remains intact. Co-located support and many visible records on one broad active surface can still be expensive. These capacity choices require a current production profile.

### Sources reviewed for this change

- [Weidling, Güttler and Blum, Figs. 4–5](https://arxiv.org/pdf/1105.3909#page=7) record separation, sticking and fragmentation across a velocity and mass range. Their microgravity aggregates from 0.5 to 2 mm are dissimilar to ash arriving on a city floor. They support retaining distinct physical outcomes, with no numerical transfer of their velocities into the project.
- [Dorsey, Pedersen and Hanrahan, discussion around Fig. 2](https://graphics.cs.yale.edu/sites/default/files/dorsey_flow.pdf#page=3) distinguish uptake rate from the receiving material's capacity. Maintain that distinction between potential capture and local holding mass. A computer storage limit is a third quantity, and a full cell supplies no evidence that the next particle will stick.
- [Bayer and McCreight, §4, splitting a page and Fig. 4](https://rtheunissen.github.io/bst/docs/references/1972_bayer_mccreight.pdf#page=5) describe page-local insertion and splitting at capacity. The fixed universe here permits a single directory rather than general tree-height growth. [C++ sequence capacity requirements](https://eel.is/c++draft/vector.capacity) permit reserving payload without constructing those elements. Successful reservation excludes reallocation during insertions up to that capacity.
- [Jolt's cached-contact path](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L842-L882) distinguishes reuse from a cache capacity failure. [The continuous path](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L1442-L1466) separately marks a persisted contact and can request its settings again. A transient pair cache is insufficient as the owner of persistent mass after its pair separates.
- [The isolated service test](../tests/SurfaceServiceTest.cpp) checks pressure, merging, heat, changing entity generations, a physical outlet, copy independence and sorted visibility against an independent full sort. [The atlas test](../tests/SurfaceAtlasTest.cpp) keeps the actual 1,024-row upload and signed-cell controls. The two capacities are now explicitly different.

12:50 UTC visual review. In [Harbour19 Quay](../../Saved/OrraMetal/Physics/evidence-review-Harbour19-Quay-0008.png.jpg) a suspended box and both boots have dark silhouettes, with lamp reflections across a distinct curb. A mark bound to the box must follow it and cannot land on that pavement merely because the projections overlap. [The low-light foliage reference at the 6.8 offset](../../Saved/OrraMetal/Physics/Review-WbV29Vn9cGk-15224-6p8.jpg) obscures the foreground contact while [the snow sequence at 2.14](../../Saved/OrraMetal/Physics/Review-4yGjXXaTrhE-81-2p14.jpg) separates a red moving accent from bright snow. These contact sheets cannot show the mass that stayed at either surface. They do not verify the new code or the Promenade view.

12:59 UTC. [CourtR86](../../Saved/OrraMetal/Physics/CourtR86.jpg) shows a violet signal near the large figure’s shoulder and head as the body folds toward the ground, then a visible offset between the contact area and signal. The light gives no physical receiver ID. [The 1.31 offset of the field comparison](../../Saved/OrraMetal/Physics/Review-7dFIJdptVR8-87-1p31.jpg) shows a central bright event, widely scattered warm particles, sparse residual points and a second event. [Harbour31](../../Saved/OrraMetal/Physics/Harbour31.jpg) shows fairly stable speckling on the far right of the paving as the body moves forward. The images are too coarse to establish whether those specks are material, reflections or planted details. A meaningful in-engine check must pair a real local contact and its chart ID with the same rendered pixel before and after camera movement. An emitter count alone cannot establish this.

The first reserved-size check failed because padding in the two SIMD vectors and chart layout consumed the room meant for the index. The full chart now uses the same three-float vector storage as [resting support](RigidSolver.hpp). Position, orientation, radius, depth and all masses and heat values keep their precision. The 16 MiB check still includes the reference directory, the full physical store and leaf space. This bound is for one ledger payload, excluding allocator overhead and the render buffer.

The second check reached the full 65,536 placements and failed a visibility assumption after the independently sorted IDs and points already matched exactly. Each of two receivers had 1,320 eligible rows against 1,024 slots. No per-receiver quota exists. One finish can legitimately occupy all selected rows, and exact town counts must match the independent sorted selection. To test a true mixed overflow as well, a narrower viewport admits more than the capacity in total while keeping each individual count below it. Both receiver classes are then compulsory before and after a signed shift. Separate crops admit only static and only moving material. The original wide, empty and distance-only views remain in the suite.

### Focused checks

```text
Legacy admission 1024. Same fast ash goes Unchanged to Full without capture. Returned 1e-08 kg 0.005 J
Sliding speed after contact in m/s dry 0.8574114, dusty 0.8600484, wet dusty 0.8692451, nearby 0.8574114
Surface passed delivery, work, dust, grip, frame, bin and capacity checks with 96 byte ledger
traction radial 0.080000006 to 0, torsion 0.25999999 to 0.18000001, warped rejected
traction demanded raw 0.999998569, balanced 0.810000062, alternative 1
traction threshold wet 0.25640869, stable 0.2514087, moving 0.2614125
traction material 12, 4 vulnerable points, wet expected 0.25943255 m/s measured 0.25943258 m/s
traction demanded raw 0.999998927, balanced 0.809999824, alternative 1
traction threshold wet 0.277668, stable 0.272668, moving 0.28267181
traction material 13, 4 vulnerable points, wet expected 0.23322402 m/s measured 0.23322399 m/s
traction local notices 4, dust speed 0.000541307032 m/s, cache 460856 B
settlement cap 8.79645995e-06 kg, 3.86648617 J captured and 0.370882942 J refused
settlement ash R 0.4015149 damp 0.3978793 soot 0.02099609, projected 0.0054000002, glow 0.10955811 dry 5.7756901e-05 wet 0 after 0.25 s
settlement shared 9.99999999998e-11 J, candidate dry 2.31949064e-07 kg wet 3.30942051e-08 kg, cooled 0.742309292 J
settlement transferred 4.0554654e-07 kg at 7.58434739e-08 J, 0.239779853 J carried, 0.13204437 J cooled
settlement transferred 4.0554654e-07 kg at 7.58434739e-08 J, 0.239779853 J carried, 0.13204437 J cooled
Settlement passed. Ledger 96 B, packet 40 B, lift 112 B, draw 113872 B.
surface lens old kept 32 outside, guarded 2 selected 32 outside 0 cm rebase
surface lens old kept 32 outside, guarded 2 selected 32 outside -2500 cm rebase
surface lens guard 7 kept, 4 clipped
surface lens weighted 104.719757 px contrast 0.704246461 hot 30.3378849 tilted 3.96694207 defocused 1.12813985
surface lens 32 selected 847 overflow, hot owner first 5764607523034234903
surface lens wake 4.83336496 cm movement, 2e-07 kg preserved
Surface lens passed
atlas inclined cold 879 rows, 3225 refs, 0 unbound, 1962 sorted checks 4478 real hits, max 45 tested
atlas inclined hot 879 rows, 3230 refs, 0 unbound, 1962 sorted checks 4842 real hits, max 45 tested
atlas true coincident overlap and exact hash collision 879 rows, 878 refs, 1 unbound, 4 sorted checks 878 real hits, max 878 tested
atlas signed region corners 879 rows, 7032 refs, 0 unbound, 1000 sorted checks 7032 real hits, max 8 tested
atlas 1024 co-located moving owners 1024 rows, 8192 refs, 0 unbound, 1025 sorted checks 1024 real hits, max 1 tested
Atlas passed 110624 B upload, 27680 B host scratch
Upload passed 439 moving glass / 440 wet wood, signed rebase, retirement, return, stale clear, 113872 B
Working set 248708 B after 1024 of 65536 charts
Ledger 65536 occupied 15926558 B reserved 16003072 B header 96 B, same on copy. Four deflections, one saturated, one admission and one work refusal
Glass linked, detached, rotated, dormant and restored. Wood, iron and stone stayed separate
Cross-copy effect addresses matched across opposite insertion orders
Views 1320 static + 1320 moving, kept 0 static + 1024 moving, both required 0
Views 0 static + 0 moving, kept 0 static + 0 moving, both required 0
Views 840 static + 870 moving, kept 267 static + 757 moving, both required 1
Views 300 static + 0 moving, kept 300 static + 0 moving, both required 0
Views 0 static + 270 moving, kept 0 static + 270 moving, both required 0
Views 1320 static + 1320 moving, kept 0 static + 1024 moving, both required 0
Views 1320 static + 1320 moving, kept 511 static + 513 moving, both required 0
Views 840 static + 870 moving, kept 267 static + 757 moving, both required 1
Selected 1024 of 2640, matched sorted reference on wet, moving, hidden and signed views. Packing 27680 B
Four dry braziers 1824 births 3622 incidences, 1097 captures, 223 merges, 2525 bounced, 0 saturated, 0 storage refusals, 0.0014354304015 kg 513.60998187 J retained
Surface service passed
```

## Moisture at the receiving patch

### The missing transfer

A roof prevents direct loading by rain. Lateral runoff can still change a street under that roof. [Sheet sampling](StreetFilm.h) already returns the liquid and retained fraction at a point through open faces. [The rigid grip watcher](Grip.hpp) already uses it. The earlier [coating commit](Coating.hpp) saw only the exposed weather and retained wetness on movable bodies. This made a wet street and a dry sheltered patch indistinguishable at exactly the point where released particles could reach both. It also gave an exposed dry cell the wet-weather response.

Use the same identified contact throughout. [District](District.hpp) sorts static source identities from tagged city boundaries. [Contact delivery](Coating.hpp) joins this ID once per receiver, before [the typed effect](Surface.hpp). A positive local Z face of the fixed city box may query the street at the physical point in simulation-local centimetres. A valid zero is a dry patch even in wet weather. Outside the signed grid, on missing support or beyond the inclusive ±3 cm tolerance, use the existing weather and shelter rule. Do not transfer street coverage onto a wall, glazing, overlapping scenery, a dynamic prop over the street or a formerly fixed member. The subject of the effect is still the solid. Reading liquid changes neither the physical volume nor the weather account.

[Landing and release](Settlement.hpp) use the climate at the collision. A real contact witness binds position and time to the struck material. Accumulated work without that witness uses the end pose. [Submission](SurfaceUpload.hpp) obtains a single observation at the original site for pigment and [optical ranking](SurfaceLens.hpp), only after conservative clipping. A projected shell does not redefine contact. Inverting a large camera shift can round a small negative coordinate to zero and sample the adjacent cell. Keep the simulation coordinate. Committed packet heat cools using the previous successful event’s stored conditions until the next such event, while a draw cools a private copy. Present wet darkening responds on the next observation. This approximation misses a mid-interval wetting or drying transition between thermal events. No new time loop, polling, extra inventory traversal, evaporation debit, sediment advection or wash-off was added.

### Evidence and limits

- [Gollwitzer and colleagues, experimental setup and Fig. 4](https://arxiv.org/pdf/1202.1750#page=4) tested 2.8–10 mm glass beads and resolved rebound speed against impact speed on 1 mm water or silicone oil films. Their fitted velocity intercept and [Fig. 6](https://arxiv.org/pdf/1202.1750#page=5) thickness dependence motivate letting real wetting affect incidence. No measured glass coefficient calibrates porous ash. The project’s normalized saturation and relative-radius graph omit the explicit thickness-to-diameter and viscosity dependence.
- [Paajanen and colleagues, Figs. 5–6](https://users.aalto.fi/~asf/publications/jcollint.pdf#page=4) measured pull-off forces on silica and titania, with a low-humidity plateau and separate regimes as the meniscus grows. They varied humidity in an atomic force microscope. They did not measure liquid flow under a shoe. Their results motivate qualifying the current wet binding as an approximation. Relative humidity alone cannot identify liquid at the receiving point.
- [Ash settings](../Resources/Settlement.json) give 0.35 m/s at reference size and a 1.8 upper binding ratio. For normal incidence at 0.42 m/s, the [existing graph](../Graph/GrainCapture.json) gives zero at a dry site and approximately 20/27 at saturated coverage. These are authored controls, not measured ash sticking efficiencies. [The focused fixture](../tests/SurfaceFilmTest.cpp) also checks a shared physical ash history before and after wetting, signed streaming, a false wet neighbour after projection, local grade and pressure-work limits. Full-size images, exposure stability and presented frame cost remain separate acceptance checks.

### Image review at 13:08 UTC

[Harbour31](../../Saved/OrraMetal/Physics/Harbour31.jpg) shows a curb between a dark channel and a partly reflective street. A common screen coordinate cannot assign wetness to both. In [CourtR86](../../Saved/OrraMetal/Physics/CourtR86.jpg) the large figure drops toward the paving and the violet signal separates visually from the lowered head. The signal alone cannot localize an impact. [The field sample at the 1.31 offset](../../Saved/OrraMetal/Physics/Review-7dFIJdptVR8-87-1p31.jpg) has brief scattered bright points over much dimmer ground. Contrast with [the low-light 9.39 sample](../../Saved/OrraMetal/Physics/Review-WbV29Vn9cGk-15224-9p39.jpg), where the foreground ground contact is hidden. Neither image reveals landed mass or propagation.

[The studio sample at 4.86](../../Saved/OrraMetal/Physics/Review-4Bk0aj3ecdY-19-4p86.jpg) retains broad foot separation while the trunk drops to one side. In [Syndicate at the 4.02 offset](../../Saved/OrraMetal/Physics/Review-AipoSjA0HwM-4p02.jpg) the trunk starts low at the roof edge, then rises over the feet as the arms separate and the character ascends. In [Shadows at 6.87](../../Saved/OrraMetal/Physics/Review-xsEZiv8DMfo-6p87.jpg) the figure leaves the near roof, spreads the arms with the legs raised and descends toward paving. The overhead camera and lower crop obscure the final support and head direction. No obvious cut is visible within these short samples. The contact sheets are earlier stills. They cannot establish a precise loading sequence, friction, thermal history or parity with a later build.

```text
Covered capture dry 0, no-film 0, wet 0.74074078, resident 1.4814815521e-07 kg
Runoff reached cover at 24 intervals, wet 1, held 1.481481552e-07 kg
Wet/dry linear red 0.52001953 target 0.51999998
Lift dry 5.77948074e-08 kg, wet 1.99821258e-08 kg
Heat lost after 12 intervals dry 0.045825833 J, wet 0.080334225 J
Surface film passed
```

## Which face can carry a sheet

### Reproducing the inconsistency

Wet the supported cell at (−75, 25) cm on a slab spanning X = −100 to 200 cm. Its vertical face at (−100, 25, −1) cm shares the same [addressable liquid](StreetFilm.h) as the pavement. Its ID still denotes the street. The earlier active friction query and [resting load](Grip.hpp) both trusted that ID without the selected box face. The earlier [shear transfer](SheetContact.hpp) rejected horizontal normals but could accept a positive vertical component of an oblique side hit. At a sharp edge, [fine particles](Particles.hpp) and [transported solids](AirCargo.hpp) both kept the local point but omitted the sweep normal from delivery. Normal-free lookup could then choose X even when the trajectory struck Z.

### One material address

[Face selection](StreetFace.hpp) extracts the existing box chart rule. In local centimetres choose the closest plane by absolute gap. A contact normal can select its dominant axis within [the geometric contact skin](RigidGeometry.hpp) of 0.012 cm, equivalent to 0.12 mm. This is a numerical ambiguity band, unrelated to flow depth. Outside that band a stronger vertical component cannot reassign a point on the wall to the top. Tied axes retain the deterministic X, then Y, then Z priority. A missing witness still allows an unambiguous point on the top to receive a directed deposit. It cannot manufacture normal impulse for shear. A rounded moving shape is ineligible as a street boundary.

- [The solver callback](../Physics.cpp) checks the upward face of the exact fixed receiver before consulting the weather-independent sheet. [The dormant margin](Grip.hpp) retains the selected endpoint’s eligibility. A wetness revision cannot wake a side support that has no load on the sheet. The existing atmosphere, body retention and layered-grip paths still apply.
- [The shear kernel](SheetContact.hpp) resolves the tagged B identity by binary search in the already sorted fixed span. A missing receiver or unsupported face returns no impulse. Only the accepted opposite tangential impulses reach water and body. No district scan or per-patch timer was added.
- [The committed trace](Coating.hpp) consumes the local point and directional witness. City geometry uses the axis-aligned [boundary frame](Boundary.hpp). A moving member keeps its original local point contract, since a world normal and an arbitrary later orientation do not identify a moving edge. Cross-body pose acquisition for that case remains incomplete.
- In [Flight](Particles.hpp) the old extra copy of the water location becomes the normal of an intercepted grain. The water consumer still reads the exact entry point through the existing receipt. [Ordered carrier completion](AirCargo.hpp) also forwards the existing normal after worker joins. Three-argument receivers retain their material-only behavior. The final deposit still runs through the same immutable [surface request](Surface.hpp).
- The [focused fixture](../tests/SurfaceFilmTest.cpp) contrasts (−0.6, 0, 0.8) and (−0.8, 0, 0.6) at one sharply defined edge. Both normals have positive Z. Only the former can select the top at the tie. A site within half a skin and one beyond twice the skin constrain the switching boundary. It also drives real active and sleeping bodies, a tangential exchange, signed film motion, dust and ash transfers, and an unchanged liquid interception. [The earlier grip controls](../tests/FilmGripTest.cpp) and [carrier balances](../tests/AirCargoTest.cpp) run unchanged.

### Contact research

[Jolt’s BoxShape interface](https://jrouwe.github.io/JoltPhysics/class_box_shape.html) exposes a position-based surface normal and a separate directional supporting face. In the local source at revision `7eeabd2c0e95f018d55d0c73f4a03027ff1b7949`, [BoxShape.cpp lines 136–166](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Physics/Collision/Shape/BoxShape.cpp#L136-L166) uses closest absolute face gap for the former, while [AABox.h lines 235–264](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Geometry/AABox.h#L235-L264) selects its support axis from the largest absolute component. The [documentation](https://jrouwe.github.io/JoltPhysics/class_a_a_box.html) describes the latter in terms of the requested direction. Local code was inspected directly. Online raw revision URLs could not be opened by the web tool. The two queries have different jobs. Combining nearest geometry with a directional tie inside the existing solver skin is a local chart policy.

[Catto, Contact Manifolds, slides 14–19](https://box2d.org/files/ErinCatto_ContactManifolds_GDC2007.pdf#page=14) describes reference and incident features, the stability issue when nearly equivalent normals exchange dominance, and persistent contact identities from edges. The [later discussion of ghost collisions](https://box2d.org/posts/2020/06/ghost-collisions/) shows why adjacency can matter when multiple faces meet. Here the material decision is per tagged box and existing support tile. It does not rebuild clipping, remove internal edges or smooth normals. Different points on the same 2 cm chart address may merge. The physical relative speed and wetness belong to the actual arrival, while the visible sample stays at its first committed site. Sub-patch saturation across a 50 cm hydraulic boundary remains unresolved.

### Visual review at 13:17 UTC

[Rear105](../../Saved/OrraMetal/Physics/Rear105.jpg) shows a rigid decorative piece turning past dark strands, fabric and the waist. A screen-space overlap gives no material identity. The feet and contact floor are outside this crop. [The dim large-character approach at the 7.15 offset](../../Saved/OrraMetal/Physics/Review-PCEqdq3KZnY-41-7p15.jpg) has a strong red symbol in front of a low figure while the far silhouette moves across partly obscured ground. [The 1.85 offset of the rocky approach](../../Saved/OrraMetal/Physics/Review-RvBYQiG-zv0-26140-1p85.jpg) has bright local illumination low among rocks with dark adjoining faces. Both ask for comparisons at the actual receiver. They supply no ground-water or force calibration.

In [Syndicate at the 4.22 offset](../../Saved/OrraMetal/Physics/Review-AipoSjA0HwM-4p22.jpg) a low torso rises over an inclined roof, arms separating in successive samples as the legs move into the climb. In [Shadows at 2.19](../../Saved/OrraMetal/Physics/Review-xsEZiv8DMfo-2p19.jpg) an upward arm reach and rising head follow the wall. The knees gather below the sloped eave as the body rotates past its edge. The roof partly obscures hand placement and both views lack fine facial detail. No obvious cuts appear within these short sheets. [The studio fold at 9.86](../../Saved/OrraMetal/Physics/Review-4Bk0aj3ecdY-19-9p86.jpg) keeps the feet wide and hands near the floor, while [the low-gait example at 6.01](../../Saved/OrraMetal/Physics/Review-72i8u83MAmA-14-6p01.jpg) changes foot spacing under a crouched trunk. The stills cannot order actual forces, validate the current release, or establish live or recorded frame cost.

```text
Covered capture dry 0, no-film 0, wet 0.74074078, resident 1.4814815521e-07 kg
Runoff reached cover at 24 intervals, wet 1, held 1.481481552e-07 kg
Wet/dry linear red 0.52001953 target 0.51999998
Lift dry 5.77948074e-08 kg, wet 1.99821258e-08 kg
Heat lost after 12 intervals dry 0.045825833 J, wet 0.080334225 J
Edge zero normal, tied, diagonal, skin, underside and true top checked
Shear edge accepted 0.0062879999 kg, lost 1.2937828e-05 J
Dormant side 384 sampled, 0 wet lookups, 0 wake
Dormant top 384 sampled, 1 wet lookups, 1 wake
Joined 3 dust hits and 1 airborne hit with a normal
Street contact faces passed
Surface film passed
film grip tick 0 wet 0.24603315 to 0.29174718 v 0.00020961302 m/s
film grip first coverage 0.24603315 to 0.29174718, speed after 3 ticks 0.000555606966 m/s
film grip tick 8 wet 0.73578399 to 1 v 0.010961287 m/s
film grip tick 16 wet 1 to 1 v 0.089960113 m/s
film grip saturated samples 3, minimum 1.4224522 expected 1.4224498 m/s2
film grip covered records 161 wet 1, downhill 0.11366765 m/s, cache 460856 B
Film grip passed
Multiple products. 29 deposits, 3.66875e-05 kg retained, 405.810691 J cooled
```

## Motion at the first dust contact

[Fracture shedding](FractureScene.hpp) creates dust for limestone. [World](../Physics.cpp) also partitions the secondary budget on other fast separations and passes the same coating receiver to the particle job. [AirCargo](AirCargo.hpp) already offered an incoming normal and tangent speed. [Particles::travel](Particles.hpp) found the relative velocity for the rebound, but its deferred powder transfer contained only a mass and destination. Defaults inside [Coating::Commit](Coating.hpp) then described a stationary arrival. Fast and gentle hits could leave identical deposits.

- Carry both nonnegative speeds in m/s inside each flight result. Measure them before restitution and friction from the same [cast](RigidQuery.hpp) that located the surface. A contact arm in cm becomes metres before the angular velocity term. This avoids querying a later body pose or mistaking a translating panel for stationary ground. The two floats use existing alignment space. The compile-time check bounds the record to 272 bytes on this build.
- After the worker join, [the typed adapter](StreetFace.hpp) passes the pair through the existing powder callback. [The layer effect](Surface.hpp) still commits once. Three- and four-argument consumers keep their original policy. If a receiver rejects the packet, the previously computed rebound remains. Partial retention scales only the remaining radius by the cube root of the mass fraction. The surface never imparts a second impulse.
- Packet mass still comes from the [material resource](../Resources/Matter.json) at 2,410 kg/m³. The atmospheric [grain entry](../Resources/AirGrain.json) represents a different ensemble at 1,980 kg/m³. Emission provides an aggregate radius and no individual grain distribution. Using the geometric mean of the grain radius bounds 15–55 µm gives 28.72 µm for the existing [capture graph](../Graph/GrainCapture.json). Feeding an aggregate radius to that graph would make retention depend on how many grains shared a trajectory. The material density discrepancy and the lack of a grain size distribution for rubble remain calibration limits.
- At that representative radius, the [authored dust record](../Resources/Settlement.json) uses a dry speed of 0.38 m/s and a fully wet multiplier of 2.7. The squared normal speed and 0.25 times the squared tangential speed enter the same threshold. The blend, weighting and moisture coefficients are approximate. The deposition transfers kilograms. It does not add a dry-contact heating model, feed captured momentum into a second body solve or prove conservation at a fragment source that separately retains its rigid mass.

### Measurements and implementation references

[Li, Dunn and Brach, 1999, Figs. 4–5](https://academicweb.nd.edu/~pdunn/www.dunnpapers/99LDBjas.pdf#page=5) measured normal impacts of type 316 steel spheres with commercial diameter ranges of 10–65 and 60–125 µm. Restitution fell as incident speed decreased below about 0.5 m/s and capture appeared among the smaller particles. [Their oblique experiments, 2000, Fig. 4 and adjacent discussion](https://academicweb.nd.edu/~pdunn/www.dunnpapers/00LDBjas.pdf#page=5) found cases where particles continued to rebound even below the normal capture speed. This motivates distinguishing gentle approach from fast grazing. The material pair, apparatus and particle shape rule out treating those measurements as limestone or wet timber coefficients.

[Jolt's velocity interface](https://jrouwe.github.io/JoltPhysics/class_motion_properties.html) and [contact notification timing](https://jrouwe.github.io/JoltPhysics/class_contact_listener.html) distinguish incoming velocity at a contact from solved impulses. Local revision `7eeabd2c0e95f018d55d0c73f4a03027ff1b7949` computes point speed as linear motion plus angular motion crossed with the arm in [MotionProperties.h line 145](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Physics/Body/MotionProperties.h#L145). [ContactConstraintManager.cpp lines 49–55](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Physics/Constraints/ContactConstraintManager.cpp#L49-L55) takes the relative value, including cases with one static endpoint. We use the equivalent pre-response witness with the sign convention in [RigidQuery](RigidQuery.hpp).

### Focused checks

[FineLandingTest](../tests/FineLandingTest.cpp) emits one aggregate packet from 0.00005 J, matches air speed to its initial motion and drives a real rigid support against it. The legacy callback deliberately drops the speed and reproduces complete capture at 4 m/s. The full path compares the retained fraction to an independent calculation. Controls include a gentle 0.1 m/s landing, rapid oblique sliding, a wet and a dry surface, a rotating wooden panel at 10 cm radius and two differently sized aggregates. Every survivor's velocity must match the no-capture control. Retained and surviving mass must sum to the incoming kilograms within three parts per million. [SurfaceFilmTest](../tests/SurfaceFilmTest.cpp) keeps the prior material-only and face-only callbacks and water interception under test.

### Visual review at 13:29 UTC

[The close pass](../../Saved/OrraMetal/Physics/V3Miss.jpg) shows several broad purple bands moving below and past dark hair. These crops do not show the floor or prove that a glowing band hit a particular receiver. [The street in a storm](../../Saved/OrraMetal/Physics/storm38.jpg) has a large transient increase in reflected brightness from the arch to the foreground. A small individual deposit cannot be identified at this size. [The snowy approach at the 4.48 offset](../../Saved/OrraMetal/Physics/Review-rYXFLpczYCg-573-4p48.jpg) contrasts a dark moving figure with a pale disturbed route. It offers no single-particle measurements.

In [Syndicate at the 3.73 offset](../../Saved/OrraMetal/Physics/Review-AipoSjA0HwM-3p73.jpg) the figure is bent low over the eave. Arms brace and a leg comes up under a trunk already beyond the edge. Head motion is hard to separate from the trunk at this distance. In [Shadows at 1.61](../../Saved/OrraMetal/Physics/Review-xsEZiv8DMfo-1p61.jpg) raised arms support the trunk beside the trim and the legs move away from the wall as the head rises. Rear views, occlusion and sparse samples preclude timing a strike or identifying a cut outside these sheets. [The studio fold at 2.82](../../Saved/OrraMetal/Physics/Review-4Bk0aj3ecdY-19-2p82.jpg) shows the feet well apart while the trunk folds and the extended arm nears the floor. [The crouch study at 2.15](../../Saved/OrraMetal/Physics/Review-72i8u83MAmA-14-2p15.jpg) shows changing stance width under several low upper bodies. These short archived sheets supplied a qualitative visibility and support review. They cannot validate a new live or recorded result, mechanical loads or frame timing.

```text
Fine collision moving limestone 4.000 normal, 0.000 slip m/s, wet 0.000, 5.043035e-07 kg, retained 0, expected 0
Fine collision moving limestone 4.000 normal, 0.000 slip m/s, wet 1.000, 5.043035e-07 kg, retained 0, expected 0
Fine collision moving limestone 0.100 normal, 0.000 slip m/s, wet 0.000, 5.043035e-07 kg, retained 1, expected 1
Fine collision moving limestone 0.100 normal, 0.000 slip m/s, wet 1.000, 5.043035e-07 kg, retained 1, expected 1
Fine collision moving limestone 0.100 normal, 1.200 slip m/s, wet 0.000, 5.043035e-07 kg, retained 0, expected 0
Fine collision moving limestone 0.100 normal, 1.200 slip m/s, wet 1.000, 5.043035e-07 kg, retained 0.86468649, expected 0.86468649
Fine collision rotating wood 0.100 normal, 1.200 slip m/s, wet 0.000, 5.043035e-07 kg, retained 0, expected 0
Fine collision rotating wood 0.100 normal, 1.200 slip m/s, wet 1.000, 5.043035e-07 kg, retained 0.86468649, expected 0.86468649
Fine collision moving limestone 0.600 normal, 0.000 slip m/s, wet 0.000, 5.043035e-07 kg, retained 0, expected 0
Fine collision moving limestone 0.600 normal, 0.000 slip m/s, wet 1.000, 5.043035e-07 kg, retained 0.87735248, expected 0.8773526
Fine collision moving limestone 0.300 normal, 0.000 slip m/s, wet 0.000, 2.22249696e-06 kg, retained 0.50230837, expected 0.50230837
Fine collision moving limestone 0.300 normal, 0.000 slip m/s, wet 0.000, 2.77667937e-06 kg, retained 0.50230837, expected 0.50230837
Fine landing passed
Covered capture dry 0, no-film 0, wet 0.74074078, resident 1.4814815521e-07 kg
Runoff reached cover at 24 intervals, wet 1, held 1.481481552e-07 kg
Wet/dry linear red 0.52001953 target 0.51999998
Lift dry 5.77948074e-08 kg, wet 1.99821258e-08 kg
Heat lost after 12 intervals dry 0.045825833 J, wet 0.080334225 J
Edge zero normal, tied, diagonal, skin, underside and true top checked
Shear edge accepted 0.0062879999 kg, lost 1.2937828e-05 J
Dormant side 384 sampled, 0 wet lookups, 0 wake
Dormant top 384 sampled, 1 wet lookups, 1 wake
Joined 3 dust hits and 1 airborne hit with a normal
Street contact faces passed
Surface film passed
```

## Empty surface queries in a crowded view

### Failure and transfer

[SurfaceAtlasTest::coverage](../tests/SurfaceAtlasTest.cpp) places 877 town marks, one moving owner and one retired far owner. The old lookup admits a remote moving query with the *identical* 32-bit key as the crowded town cell. It visits all 877 entries before the slot test discards them. The original shading here is correct. Removing receiver checks to improve cost would be wrong. This constructed collision reproduces unnecessary candidate work, with no claim about the frequency of that key in real views.

[Jolt’s AABox](https://jrouwe.github.io/JoltPhysics/class_a_a_box.html) uses componentwise extrema and inclusive containment in [Encapsulate](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Geometry/AABox.h#L60-L73) and [Contains](https://github.com/jrouwe/JoltPhysics/blob/7eeabd2c0e95f018d55d0c73f4a03027ff1b7949/Jolt/Geometry/AABox.h#L145-L155). [BroadPhaseQuery](https://jrouwe.github.io/JoltPhysics/class_broad_phase_query.html) describes coarse spatial candidates. We adopt conservative rejection before the existing owner, tangent, depth and facing tests. No second physical spatial index or simulation clock follows.

### Invariant and costs

[SurfacePacking.hpp](SurfacePacking.hpp) extends the first insertion pass by taking the union of the **actual inclusive signed cells** of all bound rows. Skipped or retired owners cannot inflate that union. Every cell contributed by a row lies in the box by construction, including oblique marks and those straddling an origin. [SurfaceAtlas.h](SurfaceAtlas.h) computes the identical floor of each coordinate in centimetres divided by 8 before hashing. Missing class, empty index or outside cell returns an empty range. If even one bound would exceed a signed 16-bit cell, the upload disables spatial rejection with a reversed X interval. Clamping would lose real rows. The direct 32-entry mask, sorted candidate order, physical ledger and coating law stay unchanged.

The six shorts occupy the old 12-byte gap starting at byte 45,076. Rows still start at 45,088. The atlas stays 110,624 B and [slot 9](SurfaceDraw.h) stays 113,872 B. One box cannot reject empty spaces between distant groups, and its comparisons and memory traffic can cost more than the work saved in a crowded footprint. Per-owner boxes would increase storage and binding cost. Assess CPU and GPU frame timing on the same run before any performance claim.

### Adversarial controls

[SurfaceAtlasTest](../tests/SurfaceAtlasTest.cpp) compares the same populated page with and without the bound. It checks both volume limits, each coordinate, all eight corner octants, rebased cells, a retired outlier, absent classes, coincident receivers and the original inclined moving pages. [SurfaceMetalTest](../tests/SurfaceMetalTest.mm) checks the direct page, distinct owners, dense overlap, the guard disabled, a (+2500, −2500, 0) cm shift and clearing reused bytes. The probe compares Metal and host ranges and owner hits on 129 queries per populated atlas through slots 205–330, 174 and 0. It preserves independent color, roughness, slope, emission, wet and clean checks. These are compute fixtures. Actual raster visibility, subpixel legibility and sustained 4K presentation remain separate evidence.

### Archived visual review at 13:49 UTC

[Meridian30](../../Saved/OrraMetal/Physics/Meridian30.jpg) shows the same near pavement becoming bright under several light levels while small fixtures sit near both side edges. [The dim interior](../../Saved/OrraMetal/Physics/Review-FjAzNpMYTxw-656-1p87.jpg) at a 1.87 s extract offset shows bright floor detail near the lamp and dark foreground occlusion. They motivate retaining off-centre and moving receivers under changed illumination. They cannot demonstrate the physical source of any bright pixel or support an optical gain.

[Syndicate](../../Saved/OrraMetal/Physics/Review-AipoSjA0HwM-5p28.jpg) at the 5.28 s offset has forward head and trunk carriage uphill, alternating legs and an arm drawing back as the roof crest obscures the far footing. [Shadows](../../Saved/OrraMetal/Physics/Review-xsEZiv8DMfo-1p74.jpg) at 1.74 s shows folded legs at the wall followed by higher arm reach as the head and torso rise toward the eave. The far arm and precise load transfer are obscured. [The studio](../../Saved/OrraMetal/Physics/Review-4Bk0aj3ecdY-19-3p85.jpg) at 3.85 s keeps feet far apart as the bent trunk and head move across them. [The transition sheet](../../Saved/OrraMetal/Physics/Review-Xbtbt5t_NUU-29-6p65.jpg) at 6.65 s juxtaposes narrow and wide supports from multiple angles. Only these sampled strips were inspected. No full-speed contact timing, edit continuity, tissue force, motion change or friction calibration follows.

### Serialized controls

```text
atlas inclined cold 879 rows, 3225 refs, 0 unbound, 1962 sorted checks 4478 real hits, max 45 tested
atlas inclined hot 879 rows, 3230 refs, 0 unbound, 1962 sorted checks 4842 real hits, max 45 tested
atlas true coincident overlap and exact hash collision 879 rows, 878 refs, 1 unbound, 4 sorted checks 878 real hits, max 878 tested
Coverage guard distant cell 877 prior candidates, 0 now, visible 877 town + 1 moving
Coverage signed cells, escaped ranges, unbound and active owners passed
atlas signed region corners 879 rows, 7032 refs, 0 unbound, 1000 sorted checks 7032 real hits, max 8 tested
atlas 1024 co-located moving owners 1024 rows, 8192 refs, 0 unbound, 1025 sorted checks 1024 real hits, max 1 tested
Atlas passed 110624 B upload, 27680 B host scratch
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 1.1922748e-07
Chart mode 0 active 0 index words 0
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 1.1922748e-07
Chart mode 1 active 879 index words 3516
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 3.2347534e-06
Chart mode 2 active 879 index words 3516
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 3.2347534e-06
Chart mode 3 active 879 index words 3516
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 2.770975e-06
Chart mode 4 active 879 index words 3516
Contact finish CPU/Metal 2765 cases (0 coated 2765 clear), max norm error 0
Chart mode 5 active 0 index words 0
Metal cell coverage passed including cleared page and shifted owners
```
