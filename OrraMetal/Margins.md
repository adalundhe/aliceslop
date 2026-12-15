# Volunteers on the outer kerb

In the Churchyard07 review sheet the pale edging is a nearly continuous line from Nell's feet to the gate. A few upright tufts stand singly in the short turf. The identical gap between turf and gravel pulls the eye along the road while the ground beside the nearest plots reads as one soft band. This observation concerns the earlier four-frame sheet. There has been no review of the new geometry in motion.

## Evidence and departures

* [BSBI Fermanagh, greater plantain](https://fermanagh.bsbi.org/plantago-major-l) records rosettes on disturbed, compacted ground, especially by gates, lanes and roadside verges. A small woody rootstock holds the growing point at the surface. [PlantNET, Plantago major](https://plantnet.rbgsyd.nsw.gov.au/cgi-bin/NSWfl.pl?lvl=sp&name=Plantago~major&page=nswfl) gives 4–20 cm blades, 20–100 mm across. This informed broad, low, folded leaves meeting the exact dark soil seam. A whole near rosette has six leaves, each approximately 5–8 cm wide. The 7 cm spread of their bases is an exaggeration for legibility.
* [BSBI Fermanagh, ribwort](https://fermanagh.bsbi.org/plantago-lanceolata-l) describes narrow leaves usually 10–15 cm long, 2–3.5 cm wide, sometimes much longer. Flower stalks rise 10–60 cm or more with dense terminal heads typically 0.7–5 cm long. The second clump is upright, with 2–3.3 cm blade widths and yellowing margins. A neighbouring 19–38 cm spike leans away from the rosette. Its warm collar and brown tip suggest the old flowering head. The broad and narrow plants are a mixed patch. Individual longitudinal ribs and flowers are unresolved.
* [Caring for God's Acre, Managing Churchyards and Burial Grounds, A2](https://www.caringforgodsacre.org.uk/wp-content/uploads/2020/11/CfGA-ACTION-PACK-FOR-WEB.pdf#page=15) recommends a roughly metre-wide short strip beside paths and varied sward elsewhere. The irregular clumps reflect incomplete cutting around damaged edging. They intentionally depart from a fully maintained verge. The brief contemporary guidance cannot establish nineteenth-century groundskeeping practice.
* [The Conservation Volunteers, stone aggregate paths](https://conservationhandbooks.com/footpaths-introduction/surfacing/stone-aggregate-paths/) distinguishes rolled fines from coarse substrate. Its Type 1 grading gives breaks at 10, 37.5 and 75 mm, with most material passing 37.5 mm. The 24–51 mm chips here are a few exposed fragments along the outside edge. Finer stone belongs in the surface grain. The placement and dark shale colours are art choices.
* [USGS Professional Paper 1143, Silwood Lake, England, p. 28 of the PDF](https://pubs.usgs.gov/pp/1143/report.pdf#page=28) relates wind exposure to the transport of litter from tree crowns and flags uncertainty in estimating the source. This is a lake study. It supplies no measured pavement drift field. The four creased leaves in each patch use a shared, perturbed heading to suggest an earlier gust. They retain their resting pose through changes of weather.

## Construction

The insertion helper takes one Garden.inl path. It leaves the paving, soil UV tags, grain, collision, grave plantings, ledger offerings and yew code intact. Two temporary offsets in Mason retain the installed kerb rows until the margin pass. The helper reads the positions back from the mesh after the world transform. Interpolation follows the actual 48 straight segments on each side, including the gate splay and wear offsets. The reusable yardEdge routine accepts any level, increasing-X seam and a clear planting interval. Only the two cemetery edges are bound here. No new dependencies, materials, contacts, timers or per-frame work.

The intervals are centred opposite plots, leaving cross-passages and lamp feet clear. On each side eight low rosettes and seed stems hold the long silhouette. The near pass adds narrow clumps by the crack and another 23–40 cm farther into the grass, fallen leaves and small chips inside the edge. Each sprig and stone is closed. Litter uses four upward faces with physical folds. The root and one edge touch the plane, and no face lies flat on it.

| Scope across both sides | Close triangles | Street triangles |
|---|---:|---:|
| Rooted leaves | 1,344 | 288 |
| Seed stems | 192 | 96 |
| Windfall | 256 | 0 |
| Loose stone | 384 | 0 |
| Total by construction | 2,176 | 384 |

The figures replace the earlier margin pass. Planted ledgers, yew collars and the permanent terrain are separate. The fixed number of patches follows the burial rows and may still look too regular from the gate. Review the cadence at walking speed and the disappearance of small chips across the detail boundary.

## Checks for integration

MarginsTest.cpp uses the same city linkage as YewTest and expects the soil UV change. It reads both sides of two streamed burial grounds, including a distant western parcel. It finds the 48 rendered kerb segments per side from indexed triangles. Near roots must include 176 on the seam and 64 farther into the turf. All 64 street roots and the 16 seed tips must also appear in the near mesh. The 1 mm tolerance allows for float rounding near the map boundary. The test displaces one stem by 15 mm and removes a seam to check rejection. It also checks bounds, normals, closure, the profile at distance, route travel in both directions and the absence of coplanar ground triangles. No build, test or render was performed in this staging pass.
