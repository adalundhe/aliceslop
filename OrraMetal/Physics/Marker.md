# Parish marks at the crossing

In the Foundry08 review sheet, the opening approach shows a blank low rectangle beside Vale and a taller pale strip by the opposite rail. Both retain that read in the bright storm frame. The low one is actually two clear panes. The other has a solid ceramic tablet. Neither can take a decoration attached to the ground. Their supports, head and infill can separate.

## Construction evidence

I read object descriptions and list entries. I inspected the earlier gameplay sheet directly. There is no fresh rendered comparison here. No source imagery was copied, generated or used as a texture.

* [London Museum NN16217, St Lawrence Jewry, 1860](https://www.londonmuseum.org.uk/collections/v/object-59700/boundary-mark/) and [7181, St Mary Woolnoth, 1864](https://www.londonmuseum.org.uk/collections/v/object-59766/boundary-mark-parish-boundary-mark/) measure 270 × 220 and 275 × 215 mm. The parishes marked who maintained paving, lights and cleaning. That gives the paired street objects a purpose. Those marks are cast iron, normally carried on buildings or paving. The upright pair in Orra is invented. Its 240 × 140 mm tablet is distinctly narrower.
* [Historic England 1492718, Lambourne coal duty post](https://historicengland.org.uk/listing/the-list/list-entry/1492718) identifies a clipped square shaft, a shield near the neck and a pyramidal cap on a white painted post. [Ashley guidepost 1492582](https://historicengland.org.uk/listing/the-list/list-entry/1492582) has an octagonal base, a tapered upper stage, a moulded cornice and pawn finial. The Ashley date spans the late nineteenth and early twentieth centuries. These posts had different civic uses. Borrow the sequence of forms, with a waisted iron tip, strong roof profile and splayed base.
* [UK Parliament, Pugin tile AFC 002393](https://heritagecollections.parliament.uk/collections/getrecord/HOP_AFC_002393) and [AFC 002389](https://heritagecollections.parliament.uk/collections/getrecord/HOP_AFC_002389) describe oblique shields in blue, buff, red and white inlaid earthenware. [Parliament's Pugin exhibition](https://heritagecollections.parliament.uk/exhibits/a-w-n-pugin/) describes ceramic patterns returning on objects at different scales. Use one original lozenge twice. The low timber carries a raised ochre boss between red and green paint. The tall tablet carries a cobalt centre, a recessed ochre band and pale spandrels on both faces. The game keeps its porcelain substance. The heraldry, pigment strengths and depth of relief are design decisions.

## Piece ownership and wear

[Breakable](../Resources/Breakable.json) and [BreakablePart](../Resources/BreakablePart.json) own placement, member dimensions, material and identity. [FractureStreet](FractureStreet.hpp) and [FractureScene](FractureScene.hpp) own residency, contacts and release. [Marker](Marker.hpp) builds independent closed shells centred on each opaque member. Cut stone catches light above a darker damp foot. One of the split blocks is darker than its neighbour. Paint thins to warm wood on exposed mouldings. Rust collects in the iron throat. Smoothed timber, oxidised iron and glazed ceramic retain their respective substance response. The low marker stays transparent through both openings. The exposed household-scale ornament is on the support below them.

These are fixed workshop finishes. There is no new damage process, simulation time, impact effect, lighting function or coating override. Leave oil slicks to real deposits. Dust and soot cannot explain every wet highlight. Profiles cut back corners of the existing physical boxes. In particular, a close graze can meet the supporting collision box just outside the narrower shaft. Preserve that distinction in contact review.

## Binding for Physics

Load `marker::table().corners` once. The 25 slots use 132 corners × 48 bytes each, 158,400 bytes in total. Resolve `marker::slot(id)` for fixed and released bodies. It recovers the authored site from the persistent ID even after the piece travels. Zero keeps the existing path for glass, unrelated objects and particles. Derive the submitted index separately from the slot. Multiple pieces can share one carving while keeping distinct surface histories.

Read `slot * marker::stride + vid` in both depth and colour. Each corner carries member-local centimetres, an outward unit normal and a linear pigment multiplier. Use the same physical rotation and previous pose as for the box. Apply pigment to albedo before live surface layers and aerial transport. Never tint the atmospheric term. Preserve the two analytic glass volumes, their depth handling and their identities.

| Variant | Opaque pieces | Real opaque triangles | Existing volume quads | Padded opaque triangle submissions per pass |
| --- | ---: | ---: | ---: | ---: |
| Glass | 10 | 328 | 2 | 440 |
| Porcelain | 11 | 348 | 0 | 484 |

These are construction counts. Each inactive triangle repeats one final corner. The 350 limit holds for real surfaces. A fixed-stride submission still runs the old number of vertex invocations, including that degenerate tail. No speedup, frame time or visibility gain has been measured.

## Reject before publishing

The staged [MarkerTest](../tests/MarkerTest.cpp) checks both designs against the real fracture patterns. It checks every seam centre against both opaque surfaces, exact outer limits, closure, signed volume, winding, normal length, padding and glass exclusion. It removes a face and strips the reverse of the enamel as controls. A synthetic opaque tablet release checks the retained slot, disappearance from fixed geometry and an origin shift. This exercises CPU data only.

Repeat the original approach under ordinary gaslight and during a storm. At arm's length verify the two ceramic faces and actual relief inside the pale edge. After a release reject a duplicate fixed silhouette, a shadow in the old opening, a stale surface mark or a motion streak from a different piece. Confirm that unmarked debris still uses the ordinary path. Check the broad shot first. If the dark timber loses its boss or the clear opening disappears against paving, the original failure still needs work.
