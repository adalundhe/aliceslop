# Receiver selection and spatial lookup

## Why selection changes

[The surface ledger](Surface.hpp) stores up to 1,024 physical records. A limited display list used to select the 32 closest to the simulation focus regardless of which way the camera faced. In [the paired reproduction](../tests/SurfaceLensTest.cpp), 32 marks behind the eye occupy all slots and displace both the visible contact on a moving piece and the visible town contact. This is a presentation decision. Physical deposition, heat, load, wet grip, damage, rest and persistence stay in the ledger and its consumers.

An older 480-frame, 3840 by 2160 capture logged 879 active records, one rejected transfer and a peak of 847 off the display page. See `Saved/OrraMetal/Lighting/L31-pigment.log`, lines 67–68. Those counts cannot distinguish points outside the camera from omitted in-view contributors, hidden surfaces, or points that did not change a single sample. The sum of isolated GPU pass durations had median 34.143 ms and p95 39.872 ms. This capture predates the change. It neither measures presentation intervals nor meets a 33.33 ms all-frame budget on that metric.

## Which view is authoritative

[Runtime](../Runtime.mm#L1592) builds an unjittered view with a one-pixel guard around all sample phases. The camera pass and [physics submission](Render.inl) read that same projection after the view update, along with eye in render-local cm, focal length in pixels, focus distance in cm, aperture in pixel cm and the current exposure. [The packing path](Coating.hpp) transforms material-space charts through the solved frame into this same origin. [World](../Physics.cpp) routes slot assignment through [Submission](Submission.hpp) after final opaque and transparent instance sorting. Slot zero identifies the town class. Each dynamic sample also requires the current frame slot. A disconnected or unbound moving owner cannot masquerade as town.

[Projective Camera Models, opening discussion and perspective camera](https://pbr-book.org/4ed/Cameras_and_Film/Projective_Camera_Models) explains clipping forward singularities and why a finite aperture spreads defocused points. [Visibility](../Visibility.hpp) owns all six clip planes, including reversed Metal depth. [Lens](SurfaceLens.hpp) supplies a conservative box for the complete accepted disk and normal tolerance. For normal `n`, radius `r`, tolerance `t`, and `u=n/|n|`, extent along axis `i` is bounded by `r sqrt(1-u_i²)+t |n_i|/|n|²`. This follows directly from the [shader’s](Surface.metal) height test `|dot(delta,n)|<t` and the bound on the remaining tangent. A 0.01 cm guard covers chart roundoff. A tilted rim or end of a tolerance slab can be visible when its centre is outside. Exact facing, mask, plane and radial support remain fragment tests. The box does not establish visibility through a wall.

## What happens under pressure

No contrast threshold suppresses an eligible row. The first additional candidate beyond the 32-slot compact page triggers comparison. The [optics table](../Lighting/ParticleTable.hpp) comes from the same UUID-verified resources uploaded for rendering. [ParticleOptics](../Graph/Generated/ParticleOptics.hpp), [ContactFinish](../Graph/Generated/ContactFinish.hpp) and [DisplayResponse](../Graph/Generated/DisplayResponse.hpp) estimate the surviving change in a unit-illumination comparison with and without that single row. Temperature, area-weighted hot emission and pigment come from [the actual deposited mixture](Settlement.hpp). Texture variation, local illumination, specular direction, neighbouring rows and occluders are unavailable at submission. This estimate is used only for ranking.

The perspective area differential at a disk’s centre is `(f/z)² |dot(n,eye-centre)|/z` for square pixels and axial distance `z` clamped to the near plane. Integrating the shader’s squared radial falloff gives `πr²/3`. Their product is an estimated weighted area in pixels. One pixel of sampling support and the finite-pupil spread from [the resolve path](../Glass.metal#L3295) reduce its effective contrast. The steepest indentation slope is `8 depth/(3√3 r)` at `r/√3`. Roughness, metal response, slope or linear display contrast can drive priority. Squared change times the spread area provides the ranking, with stable distance, receiver and signed chart geometry as tie breakers. [PBRT 4, Image Texture, Figure 10.16](https://pbr-book.org/4ed/Textures_and_Materials/Image_Texture) documents the anisotropic footprint issue. Area alone omits ellipse orientation, occlusion and exact partial clipping. A conservative box and projected differential are cheap scheduling approximations, not a filtered pixel prediction.

## Visual review

Reviewed existing contact sheets in `Saved/OrraMetal/Physics` on 15 December 2026 at 11:51 UTC. `CourtWaitRise.jpg` and `CourtWaitRelease.jpg` show moving purple highlights against a restrained warm window reflection. At the supplied scale I cannot establish an enduring mark where the large figure meets the pavement. In `WalkDeck.jpg`, the change from wet paving to the lower water beyond the curb remains distinct. In `Review-tzWLaQjMhPw-6685-2p81.jpg`, the [Bloodborne excerpt](https://www.youtube.com/watch?v=tzWLaQjMhPw&t=6685s) retains localized bright flecks against uneven dark stone. In `Review-WbV29Vn9cGk-15248-5p3.jpg`, a [forest excerpt](https://www.youtube.com/watch?v=WbV29Vn9cGk&t=15248s) loses fine contrast in moving haze. These were frame sheets, not full-rate play. They motivate testing small bright contributors, weak cold marks, movement and partial support independently. They give no forces, masses or calibrated optical parameters. Live and recorded heat, mark coverage, fidelity to the three target games and display frame deadlines require separate verification.

## Isolated controls

```text
surface lens old kept 32 outside, guarded 2 selected 32 outside 0 cm rebase
surface lens old kept 32 outside, guarded 2 selected 32 outside -2500 cm rebase
surface lens guard 7 kept, 4 clipped
surface lens weighted 104.719757 px contrast 0.704246461 hot 30.3378849 tilted 3.96694207 defocused 1.12813985
surface lens 32 selected 847 overflow, hot owner first 5764607523034234903
surface lens wake 4.83336496 cm movement, 2e-07 kg preserved
Surface lens passed
Sliding speed after contact in m/s dry 0.8574114, dusty 0.8600484, wet dusty 0.8692451, nearby 0.8574114
Surface passed delivery, work, dust, grip, frame, bin and capacity checks with 280608 byte ledger
projection first 1.25 cm, signed back -1 cm, clipped support 1.5 cm
projection material 14, uncorrected 0.99000025 cm vs 0.80000001 cm acceptance, normal 1 0 0
projection material 11, uncorrected 1.8676543 cm vs 0.80000001 cm acceptance, normal 0.63863206 -0 0.76951224
projection 126 signed face centres, 20 outside previous depth, 18 unchanged panes, ledger 280608 B
Projection passed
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
Settlement passed. Ledger 280608 B, packet 40 B, lift 112 B, draw 3248 B.
Receiver controls passed
```

## Overflow in the submitted view

A second pre-change trace, `Saved/OrraMetal/Lighting/L33-Storm.log` lines 67–68, contains 786 active marks and at most 754 off the compact page. The 180 frames were 3840 by 2160. Their isolated GPU pass sums had median 52.080 ms and p95 68.919 ms. The 36-frame companion `L33-Cover.log` had no active marks. Its GPU median was 31.658 ms and p95 was 40.837 ms. Lighting, atmosphere and camera differ between these captures. Subtracting those timings cannot isolate chart cost. The earlier 879-record witness and this holdout justify preserving more than 32 eligible marks. The captures do not show how many marks actually subtend visible pixels.

The production [upload](SurfaceUpload.hpp) stores every eligible chart up to the physical ledger’s capacity. A view with at most 32 eligible rows takes the direct one-word mask path, including when other rows lie outside the guarded view. An empty submission invalidates both index headers without clearing all row storage. If more than 32 rows remain, [the atlas](SurfaceAtlas.h) becomes authoritative for the entire view. A row never contributes through both paths. The compact rank calculation remains available to a size-limited observer requesting a summary. The complete submission bypasses the comparison and discards no eligible contribution for its score.

### Reference checks and alternatives

- [Teschner et al., Optimized Spatial Hashing for Collision Detection of Deformable Objects, p. 3](https://matthias-research.github.io/pages/publications/tetraederCollision.pdf#page=3) floors coordinates after division by cell size and computes an enclosing box before cell assignment. We use that subdivision idea for finite support. A matching bucket is only a candidate. We retain unit conversion, plane, normal and radial acceptance at the receiver.
- [Le Grand, GPU Gems 3, section 32.1.2](https://developer.nvidia.com/gpugems/gpugems3/part-v-physics-simulation/chapter-32-broad-phase-collision-detection-cuda) bounds cell overlap by two cells per axis when the width encloses each primitive. A point query with immutable rows does not require the chapter’s concurrent collision response passes. One pass tests an ordered range without modifying the receiver ledger.
- [Olsson, Billeter and Assarsson, Clustered Deferred and Forward Shading, authors’ abstract](https://research.chalmers.se/en/publication/161725) groups samples by properties such as 3-D position and orientation. The abstract explains why position can distinguish surfaces a screen tile combines. Our case already has a solved world point and a submitted owner. A 3-D point lookup spans opaque and refractive geometry without a second image-space classification. This design does not assume the paper’s performance results. [FineLights](../Visibility/LightBins.hpp) provides a local precedent for contiguous source ranges. [Wet-lens masks](../Lighting/Pupil.h) offer an alternative two-level bitset, but a 4,096-by-32 mask array alone would consume 524,288 bytes before row storage.
- [Apple GPU feature tables, pp. 7 and 10, note 4](https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf#page=10) distinguish the 4 KiB inline `setBytes` size from a buffer resource. Both production and [the GPU control](../tests/SurfaceMetalTest.mm) use a single `MTLBuffer` at slot 9. [Apple’s Metal shader Tech Talk, address spaces](https://developer.apple.com/videos/play/tech-talks/111373/) describes the access pattern that favors device storage for per-thread address variation. This motivates a `const device` buffer for row-dependent gathers. The smaller direct path and empty path need matched timing on the target hardware. Neither a universal speedup nor a supposed 64 KiB buffer cap follows from those sources.

### Bounds, aliases and order

Use a signed lattice with 8 cm pitch anchored to the render origin. For disk radius `r`, measured normal `n` and height tolerance `t`, the length of the normal component is at most `t/|n|`. Its orthogonal complement is no longer than the shader’s accepted tangent. [Packing](SurfacePacking.hpp) uses spherical reach `sqrt(r²+t²/|n|²)+0.01` cm for cell admission. Even at the accepted extremes `r=t=2` cm and `|n|²=0.5` this is below 3.475 cm. At the accepted coordinate limit of 10 million cm, binary32 spacing is one cm. Rounding either bound by half a cm leaves a diameter below one 8 cm interval. At most eight references are needed. Oversized support, invalid append, unordered IDs and capacity pressure all have explicit rejection paths.

The simple prime-XOR used for the earlier coarse one-metre bitset maps `(-1,-1,1)` and `(1,1,1)` to one bucket. For an odd multiplier `m` the unsigned XOR of `m` and `-m` is `0xfffffffe`. Two such changes cancel. The small path’s exact geometry checks already reject unwanted surfaces. Large buckets benefit from preserving the three signed coordinates together. The expanded key packs 11, 11 and 10 low bits, salts coarser regions and preserves each axis parity. A frame-slot addition and an odd multiplication permute those keys. The eight potential cells of one row remain distinct, including across region edges. The top 12 bits choose a bucket. Its lower 20-bit tag and 10-bit row index sort by tag then by the stable order in which the physical ledger visits receivers and signed sites. The shader lower-bounds that tag before testing rows. A full 32-bit alias is still possible across slots or regions. Exact owner, facing, height and radial checks reject those aliases.

Frame slot zero retains the shared town category. The scene shader has no per-triangle collision receiver ID. Coincident town surfaces with identical normals and depth therefore remain indistinguishable. A missing dynamic slot has a distinct invalid sentinel and a reported unbound count. Moving glass and opaque members acquire their slots only after [Submission](Submission.hpp) resolves the two draw orders. A physically coincident stack of independent contributors can require scanning all true matches. The lookup avoids a frame-wide scan at every ordinary fragment, without imposing a hard cap that silently deletes such matches.

### Review of existing imagery

At 12:01 UTC, the `Poise105.jpg` and `Skirt101a.jpg` sheets showed changing boot exposure against the same bright paving seam. Support was partly hidden by cloth in one view and visible in the closer one. The local [Syndicate](https://www.youtube.com/watch?v=AipoSjA0HwM) sheet near 5.98 s and [Shadows](https://www.youtube.com/watch?v=xsEZiv8DMfo) near 7.1 s show a roof edge and a transition across a bank respectively. The projected surface angle changes rapidly as the camera follows the figure. In `Review-kbqaoR0BZqA-56881-7p62.jpg`, distinct plank boundaries stay visible under an oblique moving silhouette. These observations motivate preserving signed support and per-receiver registration through origin changes and changing visibility. Their resolution does not establish whether an individual centimetre-scale coating should alter a final recorded pixel.

### Spatial comparisons

```text
atlas inclined cold 879 rows, 3225 refs, 0 unbound, 1962 sorted checks 4478 real hits, max 45 tested
atlas inclined hot 879 rows, 3230 refs, 0 unbound, 1962 sorted checks 4842 real hits, max 45 tested
atlas true coincident overlap and exact hash collision 879 rows, 878 refs, 1 unbound, 4 sorted checks 878 real hits, max 878 tested
atlas signed region corners 879 rows, 7032 refs, 0 unbound, 1000 sorted checks 7032 real hits, max 8 tested
atlas 1024 co-located moving owners 1024 rows, 8192 refs, 0 unbound, 1025 sorted checks 1024 real hits, max 1 tested
Atlas passed 110624 B upload, 8208 B host scratch
```

### Moving receiver upload

```text
Upload passed 439 moving glass / 440 wet wood, signed rebase, retirement, return, stale clear, 113872 B
```

### Compact, crowded and empty Metal controls

```text
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 1.1922748e-07
Chart mode 0 active 0 index words 0
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 1.1922748e-07
Chart mode 1 active 879 index words 3516
Contact finish CPU/Metal 2765 cases (746 coated 2019 clear), max norm error 3.2347534e-06
Chart mode 2 active 879 index words 3516
Contact finish CPU/Metal 2765 cases (0 coated 2765 clear), max norm error 0
Chart mode 3 active 0 index words 0
```
