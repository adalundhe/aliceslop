# The night porter’s fire basket

Original Blender source in [brazier.py](brazier.py). The ironwork and fuel are built in centimetres with the ash pull facing +X and both grips hanging at ±Y. The artwork uses no imported geometry, textures, lights, animation, camera logic or per-frame state. One deterministic mesh per level carries its own face materials. The shared foundry exporter owns the Blender material nodes, contact shading and native packing.

## What the sources establish

* Henry Mayhew, [London Labour and the London Poor, vol. I, “Of Roasted Chestnuts and Apples”](https://classic-literature.net/henry-mayhew-1812-1887/london-labour-and-the-london-poor-vol-1/). I read the account of a punched round lower pan, charcoal, a second vessel and larger iron apparatus at street markets. His description of the fire lighting a vendor in evening fog suggests a low, local light beside the hands. This is evidence of a street trade. The open watchman's heater omits the food pan.
* Nicholas Gifford-Mead, [stock 3731, English brass and copper brazier, circa 1880](https://www.nicholasgiffordmead.co.uk/fireplace-accessories/a-19th-century-english-brass-and-copper-brazier). Listed width 51 cm, height 25.5 cm and depth 38 cm. The catalogue describes a pierced fret, masks and paw feet. I could read the listing and image descriptions. Its linked front and side JPEGs were inaccessible to direct inspection. The 51 cm width informs the requested circular diameter. The tall, round street version retains splayed shoes and replaces applied masks with peened lozenges.
* [Smithsonian National Museum of American History, nmah_318615](https://americanhistory.si.edu/ko/collections/object/nmah_318615). The indexed catalogue text describes four slim legs joined by crossed stretchers, separate grates and a lipped ash pan. These informed the bracing, lower pan and peened fittings. [Science Museum Group A634778](https://collection.sciencemuseumgroup.org.uk/objects/co156061/ostensibly-a-charcoal-brazier) describes a possible late nineteenth-century copper brazier only 190 mm wide. Its attribution is tentative.
* [Cleveland Museum of Art 1916.97](https://www.clevelandart.org/print/art/1916.97), circa 1400–1450, overall 116.8 cm. The collection description and image caption distinguish a detachable pan from its support and describe hanging rings, pierced leaves, small shields and a three-legged stand. The rings and pierced openings informed the silhouette. This much earlier object supplies no evidence of Victorian dimensions.
* [Coke microstructure, figure 1](https://www.jstage.jst.go.jp/article/jtst/7/2/7_351/_pdf#page=2) and [Illinois Mining Institute, “Gross Coke Microscopy”, figure 3 discussion](https://illinoismininginstitute.org/wp-content/uploads/proceedings/1976-imi.pdf#page=32). The indexed text and captions describe pores, fissures and local wall variation. Our broken tops, ash patches and narrow glowing cleavages are stylised macro details. They do not resolve pore networks or reproduce measured emission spectra.

## Authored dimensions and integration

| Feature | Local dimensions in centimetres |
|---|---|
| Maximum radius and rim | 25.5 at Z 68.68, upper edge Z 70 |
| Splayed feet and stretchers | Floor Z 0, two straps centred at 8.42 and 9.79 |
| Ash catch pan and tapered bucket | Pan Z 17.2–21.81, bucket Z 19.13–39.1 |
| Pierced basket | Eight conical lancet bays, Z 41–66, wall thickness 1.16 radially |
| Coked bed | Upper mass near Z 63.6, individual crown peaks below Z 69.4 |
| Outlet | (0, 0, 73) for the light, just clear of the lip |
| Conservative contact | Cylinder R 25.5 and Z 0–70, or box centre (0, 0, 35), full size (51, 51, 70) |

The contact envelope conservatively fills empty spaces between legs and within the open mouth. Keep it separate from traversal supports. This is scenic ironwork. The ash bucket, grips and fuel are fixed. There are no flames. The hotter split faces use the existing ID 45 lamp path at 2.61 and 4.64, above the leaded-pane split. Duller fired faces use opaque 40 and lower emission. The native shader can tint or obscure these, especially in wet weather. Painted finishes and intensities are artistic choices.

## Verification status

The source count estimate is 4,540 near and 834 street triangles. The near level has eight punched bays with cut bevels, two hanging rings, an ash pull, crossed braces, two courses of exposed clinker, 34 top coals with triangular splits and 18 loose fragments. The street mesh retains the eight openings, feet, bucket, pan and rings. It simplifies vent contours, omits the braces, replaces the ash pull with its stud and uses 13 pieces over a simpler bed. Reject a glowing solid cylinder at distance, a sudden rise in brightness on the switch, visibly unsupported hardware, flashing seams, dark unlit glass or a large flat orange disk under the coals. Inspect from a low approach, above and through a side opening, both dry and wet. The author did not run Blender, build the engine or inspect native output. The exporter log and the coordinator's gameplay captures must supply actual counts, visibility, performance and any outstanding defects.
