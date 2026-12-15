# Flowers from Bell Street

Pale and madder lilies stand in the flower seller’s buckets. One or two stones in each row of the grave garden carry the same kind of cut flower, still fresh or curled and brown. At Lily Quay a different plant breaks the waterline in narrow fans, leaving the working berth open. This is static scenery. The state of each offering is seeded at generation and does not advance with time.

## What failed and what changed

In the historic [Bell Street O strip](../Saved/OrraMetal/street-o-review.png), the flowers merge into the bars a few steps from the opening view. The source gave them iron stalks, two nearly coplanar petals and a leaf attached only to an arbitrary point below the flower. The [AC90e quay strip](../Saved/OrraMetal/study-Ferry-Quay-AC90e-0-368.jpg) shows a long, uninterrupted waterline. Compare current output in both directions at ground level. Both strips predate this pass.

[Botany.inl](Botany.inl) builds closed, indexed blades with a central ridge, darker underside, two width samples and optional split tip. Each cut leaf starts on the stalk. The bucket sits at the top of the sill, Z 77 cm. Irises root 4 cm below the surface at the inner edge of the west and southern kerbs. Their tops stay clear of the bridge and east berth. Widths, heights, pigmentation, placement and density are art choices. [NC State's trumpet lily](https://plants.ces.ncsu.edu/plants/lilium-longiflorum/) informed the white flared flower and [yellow flag](https://plants.ces.ncsu.edu/plants/iris-pseudacorus/common-name/yellow-flag/) informed the waterside clump and long narrow leaves. These were textual references.

All three sites use Mason, City streaming, StreetRanges and the existing opaque District surface 40. No added material slot, alpha cards, emissive petals, per-frame generator or collider. The LOD 1 quay and graves retain each main leaf and flower centre but omit the three fine inner parts of each bloom. The shop retains them. Small vegetation ends with the parent scenery at LOD 2. There is no individual leaf transmission, wind response, damage, snow load, interactive harvest or seasonal simulation. Bent volumes can still intersect neighbours. Check hard highlights, faceted leaves, pitch-black petals, edge shimmer and the LOD 2 disappearance in motion.

## Review targets

I inspected the existing sample strips, without audio or full-speed playback.

- [Bloodborne, 8–19.5 s](https://www.youtube.com/watch?v=YwxnFXoAqZQ&t=8s) shows irregular bright stalks framing a much quieter path. The silhouetted bank reads as a mass. Reject an even picket fence of solitary stems. [Syndicate, 12.65–14.85 s](https://www.youtube.com/watch?v=AipoSjA0HwM&t=12s) shows the canopy shadow reaching the roof before the canopy obscures the transfer. Keep the playable bridge clear.
- [Lies of P, 13–24.5 s](https://www.youtube.com/watch?v=YJ-0aMgsKig&t=13s) groups dark containers against illuminated rectangular panels. [Resident Evil Requiem, 153–164.5 s](https://www.youtube.com/watch?v=dRWvuTGzhyA&t=153s) retains a narrow edge on the large vessel beside a very small practical. Check the gaps between plants against the florist window and the dull side of the bucket away from the gas lamp.
- The [project's prior Death Stranding 2 study](DeathStranding.md) describes leaves breaking the foreground at 15:27–29. This is secondary evidence for this pass. No Red Dead scene was available in these strips.

[BotanyTest](tests/BotanyTest.cpp) inspects submitted geometry for openings, duplicated edges, degeneracy, normals, material channels, footprint, missing data and retention of flower centres. Check the west side of parcel (2, 0) at local (2170, 1600), the centre of the bridge at (2500, 2535), and the offerings in parcel (−199, 3) from (2500, 2570). Repeat at the next detail boundary. No rendered quality or timing follows from the mesh checks.
