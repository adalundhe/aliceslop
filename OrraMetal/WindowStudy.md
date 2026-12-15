# Window sections in ordinary streets

## What failed

In the earlier Foundry08 Arch view the windows on both banks form pale, uninterrupted patches which read almost as sky. In Terrace there is a blank upper opening above a visibly divided lower window in the court. These observations concern the coordinator's existing game stills. Neither image establishes the ray responsible for a particular pixel. No new capture, generated picture or copied game asset was used here.

The submitted geometry explains the missing divisions. In the previous Mason implementation a detailed lancet spent twelve solid sticks on the ornament, including their buried faces. At street level of detail the same opening got six glass triangles and nothing else. Every upper court opening, most upper rows even on the nearest houses and every attic light passed carved=false. Old distant dark and luminous lights both became plain rectangles. In Glass.metal the unlit transmission branch starts from the atmospheric environment. It can stay there on a miss, at short ray confidence or outside the traced range. These specific openings sit on closed masonry. An exterior sky beyond the rear of such a pane is implausible. The light-transport fix belongs to Lighting.

The nine quay openings carry a second visible problem. C++ signed remainder makes the existing j % 3 != 1 rule illuminate j = -4 through 0, then 2 and 3. The long run on one side survives. Breaking it up with real bars is safe under the present light contract. Relighting the building needs a separate decision and review of the night scene.

## Construction evidence and limits

* Historic England's [Launceston bank, c.1870, NHLE 1187228](https://historicengland.org.uk/listing/the-list/list-entry/1187228) describes two-, three- and four-light openings on one five-bay elevation. A run of transomed ground-floor openings under hoods coexists with different glazing above and a corbelled oriel. This is direct support for changes of subdivision within a coherent workshop vocabulary. The implementation keeps each column's ironwork stable across storeys, a deliberate simplification. It gives smaller attics less ornament.
* The [1876 office at 10 Low Pavement, Nottingham](https://historicengland.org.uk/listing/the-list/list-entry/1270636?section=official-list-entry) puts four pointed sash windows with shafts between differently proportioned upper groups. The uppermost group uses segmental heads. This supports a dressed pointed head on secular premises and a hierarchy of mouldings. The existing pointed outline is retained throughout the new system. It still lacks the range of head shapes in this listing.
* [14 Eastgate Street and Row South, Chester](https://historicengland.org.uk/listing/the-list/list-entry/1376214) has late nineteenth-century canted bays with five leaded lights crossed by a transom and a pair of two-light casements in the attic. The contrast is useful from across a street. The complex canted motif remains the separately authored oriel. The simpler upper light uses the shared gable sill.
* [Great Waltham Village Design Statement, p. 10](https://www.chelmsford.gov.uk/media/qlohvyde/eb-152-great-waltham-village-design-statement.pdf?assetid=32338&servicetype=1&type=0#page=10) describes windows recessed at least 100 mm into brickwork, with separate sub-sills, usually painted timber and some iron. This is local Essex context. The next page also describes flush frames elsewhere. Neither practice is universal. Our 130 mm glass-to-dress interval is a design choice. We project the hood from an existing wall and retain the glass 20 mm proud of that wall. There is no hole through the room shell.
* Historic England's [Stained Glass Windows, figures 7–11 and condition table, PDF pp. 8 and 18](https://historicengland.org.uk/images-books/publications/stained-glass-windows-managing-environmental-deterioration/heag195-stained-glass-windows-jul24/#page=8) records diversion by hoods, flow at joints, interior condensation and corrosion associated with moisture. The interior reveals therefore stay darker and the outer arris gets the light. Some arches have a slightly cleaner replacement block, and sill tone and metal patina vary by opening. These are static construction and maintenance choices. No climate measurement, corrosion rate, new drip particle, living state or exposure proxy is implied.

The heritage observations above come from the official descriptions and publication text. The numbers for Orra's section below are authored. These are original sections using the existing city openings.

## What ships together

The installer replaces the former houseWindow implementation at the end of Terrace.inl, routes both attic forms through it, and changes two unframed paths in Mews.inl and one in City.cpp. No runtime file load is added. In a sandbox run the installer before local formatting and publish all three source files together. CasementTest.cpp links like MewsTest.cpp. Check the existing CityTest count assertion against an independently measured first stream.

The outer wall normal fixes the section. The old glass sits 2 cm in front of masonry. On detailed openings the rebated edge starts at 2.4 cm, the shaded reveal climbs to 10 cm, the dressed plane to 15 cm, and the return turns through 11 cm into the wall. The arch widens by 8–15 cm, proportionally to the half-width. Some heads carry a 19 cm key against warmer springing blocks. A 14 cm sill reaches 23.5 cm, with 2 cm of overlap at the pane foot. Six-centimetre iron stiles project to 7 cm and the transom passes at 9 cm. The fork is at 5 cm, behind the main ironwork. Each visible bar has two returns at the closest level. Vertical bars terminate on the same slope as the pointed glass. Along the court the innermost edge of a 65 cm radius upper opening's sill is 233 cm from the passage centre. The ground arch spring jamb reaches about 175 cm from that centre. The new detailed work starts 448 cm above grade there, beyond the 424 cm cap. Existing lower paired assemblies keep their own solid sill and powers.

At street distance the six strips of the outer rim use a single bevel, plus two visible bar faces. The moulding, underside, fork, key and individual sill are dropped. The paired attic sill comes from the existing massing. These reductions also apply to the nearest page's less accessible high storeys. Dark openings at the next distance keep a triangular point. Luminous rectangles at distance retain their existing size and the outermost ring still omits dark windows. The change in head shape at that crossing remains a potential pop.

The column key uses the immutable atlas resource, signed authoring parcel, location at zero height and wall orientation. Openings in a stack share a workshop pattern and stone colour. Per-opening variation uses the actual sill height to choose washing, replacement and patina independently of the level or streaming order. Choices occur only while generating missing pages. No mutable entity, ticking component, new mesh pass, texture or allocation per opening is needed. These static choices do not implement future damage events.

## Renderer contract

Only the new backed glass carries a negative integer in Vertex.uv.z. On StreetDomain with p.w == 45 and uv.z <= -65536, convert -uv.z to uint. The upper bits above bit 15 are 1 + family + 4 × level. Bits 8–15 are exterior screen-right U, bits 0–7 sill-to-tip V. Divide each by 254, with centre 127. The greatest word is below 2²⁰. Decode the 32-bit attribute before any half conversion. The sign follows the actual camera's up × forward orientation. Planar world projection remains in xy. The signed fixture ordinal in w, material, roughness, power, pane tint, original source ordering and near/mid lit geometry are untouched. Covering parts of the panes with bars changes perceived brightness.

| Family | Exterior post U | Height of transom from sill | Street reduction |
| --- | --- | --- | --- |
| 0 | .5 | .43 h | Keep both main divisions |
| 1 | 1/3, 2/3 | .35 h | Drop transom |
| 2 | .235, .765 | .57 h | Drop transom |
| 3 | .5 low, .27 and .73 above | .78 h | Drop upper pair |

Here h is the spring height. Normalized transom V uses h / (h + 1.5 r) times the listed fraction. At distance a lit rectangle instead uses h / (h + r). The chart codes are 1–4 for detailed, 5–8 for street and 9–12 for distance. Lighting owns any use of piece.x and filmSite. Keep real reflected sky. Review transmitted sky independently. No glass under an unrelated tag, gas mantle, oriel, chapel lancet, east passage or shop pair should adopt this rule.

## Budget by emitted topology

| Opening | Old triangles | Proposed triangles |
| --- | ---: | ---: |
| Detailed | 150 | 94, 110, 100 or 116 |
| Street including upper rows | 6 | 22 |
| Distant dark, standard | 2 | 3 |
| Distant attic, dark | 6 | 3 |
| Distant lit | 2 | 2 |
| Outermost dark | 0 | 0 |

The detailed count comes from six glass triangles, five rings of twelve, six triangles per stile or transom, four at the fork, twelve at the sill and ten for a key where used. The four patterns average 105 triangles under uniform selection. A plain four-storey parcel with all sides, no oriel and six doors has 122 standard apertures. At closest range 76 receive detailed framing. Estimated standard aperture cost changes from 11,676 to 8,992 triangles. At the next distance it rises by 1,952 triangles. Six to twelve attic windows add 96–192 triangles there and on the near page. At range two there are up to 128 standard dark additions before the attic savings. In a dense administrative upper bound, a six-storey four-wing court at street distance can have 222 exterior, 23 interior and up to 16 attic openings. That increases the street parcel cost by at most 4,176 triangles. Twelve such street parcels would add 50,112 triangles or about 6.7 MiB of compact buffer payload from this change, using four 64-byte vertices and six four-byte indices per added quad. This is a conservative constructed scenario for that ring, excluding spare capacity, acceleration structures and other rings. It is not a performance measurement.

## Acceptance work

CasementTest reads submitted vertices and indices through City::stream. It checks the facing and chart layout of all tagged triangles, negative coordinates, all twelve patterns and levels, the same west opening at three distances, one upper court frame at two distances, the existing nine quay windows and their seven hot spans, plus unmarked chapel and lamp glass. Run it in the coordinator's sandbox. Also compare the near image after deleting the west opening's rim in an isolated negative control. The test's frame check should fail. No builds or test executions were performed by the author of this staged change.

For image review compare the same Arch and Terrace positions in movement and inspect the west return near (698, 6385, 460) and the inward court wall near (3085, 7304, 460) in world centimetres. Cross the stream threshold obliquely. Verify that bars do not alternate with the glass, the distant point stays stable, household light still reads through fog, and the unlit result stops presenting sky in the wall. Inspect both play and the 60 Hz recording. Measure native 4K frame intervals, GPU time, memory, acceleration structure rebuild, stalls and dropped frames. Compilation, those images and performance remain with the coordinator.
