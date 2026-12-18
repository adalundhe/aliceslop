# Character review · native Saint Orra · 14 December 2026

Work in progress. This log covers the standalone game in OrraMetal. The playable subjects, study camera and diagnostic views all use the same generated meshes and renderer. A study animation samples the choreography. Use the game encounter to judge contact, misses and interruption. The review movies are under [Previews/Reviews/Apparitions](../Previews/Reviews/Apparitions). Earlier takes in Previews may be removed by their owner. The build records, frame numbers and crop sheets live under Saved/OrraMetal.

## Visual targets

Separate comparisons of the following stills informed this review. A still gives composition, reflected light, material character and relationships of scale. It cannot establish frame timing or tissue properties.

- [Requiem corridor](https://assetsio.gnwcdn.com/resident-evil-requiem-the-girl-1.jpg?auto=webp&fit=bounds&format=jpg&height=2048&quality=85&width=2048). The bent shoulders surround a forward skull. A long loose hand eclipses a small cold window. A warm lighter is an independent source. Look for an unmistakable threat in silhouette, cold rims that break over swollen and sunken planes, and a motivated pool of warm light.
- [Lies of P furnace](https://cdn.mos.cms.futurecdn.net/J5bSUyJnJ9y4tKMi4eBVbN-1024-80.jpg). A very dark block of moving machinery holds a few sparks against a glowing chest behind old ribs. Keep the hot material deep. The steel on the outside has to read through edge and reflected light.
- [Bloodborne bridge](https://static.fandomspot.com/images/08/48784/13-bloodborne-large-beast-fights-where-skill-weapon-struggle.jpg). A ragged far arm and claws low in the frame give an asymmetrical reach against the towers. Large negative spaces hold at play distance. Repeated smooth piping and even spokes fail the comparison.
- For Nell only, the [Death Stranding 2 close shot](https://image.jeuxvideo.com/medias-crop-1200-675/175032/1750323157-534-card.png) has shaded eyes with small glints and broken light on lips and nasal ridge. [Grace in Requiem](https://static.android.com.pl/uploads/2026/03/RESIDENT-EVIL-requiem_20260303223407-scaled.jpg) has shaded sclerae, a bright wet margin, mottling across the planes and loose wisps rising at the ear. The [Lies of P portrait](https://www.shoshosein.com/sites/default/files/personnages/lies-of-p/cesarini-antonia.jpg) shows side-lit creases, discontinuous luster on the temple curl and deep occlusion within a folded dark ruff.

## Earlier rejections

- AC39–40 were inherited. AC41 (57919ae0c8cb) showed the second and third Players of this group for 420 frames each at 1080p60. GPU median / p95 was 7.467 / 7.960 and 7.031 / 7.687 ms. Neither read as a living structure.
- AC42 (4f0fee169717) tested the hand choreography. AC43 (ba8ba22a5c28) exposed separate ribbons, circular spots, cap penetration, a button-like white eye and a jaw gap. At frames 239 and 248 a study angle hid the profile. The next pass moved that camera.
- AC44 (7bd0d18d869a) failed. The scalloped edge and bonnet still suggested a jester. Remove the bonnet and keep the skull uncovered. In the same build Nell’s 324 and 317 frame portraits showed a dead highlight response, a sharp drop in skin detail under the ear, flattened temple locks and uniformly yellow lace. Close shots frequently exceeded a 16.67 ms GPU budget at 1920 × 1080. The diagnostic buffers are under Nell-Original-AC44. These are dry native Metal views.
- AC45 (9c74150b92d0) showed a bare head, still molded and evenly shiny. The Balcony's previous single-eye read, tubular lips and repeated projections failed. The embedded player camera still needs independent inspection against the elevation of the attacking hands.

## Surface authoring

[Blender generator](../Art/orra_surface_studies.py) and [editable scene](../Art/Orra-Surface-Studies.blend). Cycles on Apple M5 Max with the Metal device, using native nodes. The 512 and 2048 studies preceded the four 4096 fields OrraStratum, OrraLividity, OrraLamella and OrraFracture. Saved/OrraMetal/Surface-45c contains channel and seam checks. Use rest space to project the fields across changes of orientation. Check again on a moving cheek, an extended finger and a foreshortened corner of hard stone. A seam test in texture space cannot establish the final density, roughness or relief on any of those forms.

## AC46 · 970a81d7e912 · 1920 × 1080, 60 Hz

Seven verified clips in Previews/Reviews/Apparitions. All use the build above. Only Pursuit exercises ordinary input and encounter contact. These were exported, and reviewed at sampled frames. No live presentation claim.

| Movie stem | Frames | Finding |
| --- | ---: | --- |
| Applause-Skull | 135 | 0, 69, 131. Jaw asymmetry and eyelid recession carry the face. Reject the evenly stepped brow trenches, ear seams, carving along the cheek and straight throat. Broad wood grain persists across the changing planes. |
| Applause-Pursuit | 401 | 54, 105, 131, 215, 264. One hand hides behind Nell, the fist leaves an open tunnel, the press clips the top of the view. The second hand needs a lateral cue and the camera needs room for the arc. |
| Apology-Close | 249 | 0, 85, 166. The handle and round skull suggest a bauble. Rigid circles of bright eyes and a tidy open mouth still read as a carnival toy. Reject. |
| Apology-Flight | 336 | Inspect again after the face and pressure changes. |
| Balcony-Masonry | 324 | 0, 126, 233, 309. The thin bearing leg is recognizable. Repeated curved members carry nearly identical visual weight. The massive pier and the face both vanish. Reject. |
| Balcony-Profile | 255 | 2, 130, 245. The orbit is submerged in the framework and the cantilever silhouette runs into the background pillars. |
| Ferry-Review | 272 | 0, 124, 260. The passengers repeat a little mask on a long tube. The round, evenly saturated prow looks inflated. The leg spread is clear in profile but the front overlaps. Reject. |

The closest visual match is Ferry and Apology. Both have several screaming heads radiating from a single structure. They must separate in solid silhouette and through different load paths and timing. The present passenger scale and glowing prow alone do not resolve the problem.
## AC47–60 • return for another pass

Nell is judged separately in the [face and reaction record](FaceReview.md). The AC47 fragmented market arch, AC50 walking arch and AC55 first inverted figure fail for different reasons. The first has no readable focal shape. The second cannot communicate danger. The third drops below the paving and loses its opening to a camera collision. Reject the red fan, the pursed human face and the dry boat-on-foot. The revised four need separate motion and material languages before another silhouette test.

The Last Applause survives a distant read as two hands with a quieter centre. The extended skull and hair obscured that centre. The [current study](../Art/Anatomy/Applause/README.md) keeps a single living eye and removes volume above and behind it. The vulnerable side faces the returning hand. At close distance check skin gathering into the fingers, the split over the extensor and the unloaded palm. Check the miss landing independently of a receipt. AC57 went 1.24 mm under the surface. AC58 gives 0.86 mm clearance on the missed press. That solves one floor test. It does not establish a convincing hit.
