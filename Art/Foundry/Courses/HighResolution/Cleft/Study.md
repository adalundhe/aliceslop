# Dry stone in the Courses press

The original small-scale colour and height bands ran across entire flags. At gameplay scale they resembled timber grain. A horizontal geological section can show many parallel layers. On a riven paving face the eye follows the exposed ends and occasional flaking of one layer. Cleft retains the registered colour, section, roughness and placement of the Maya parent while replacing the long grooves with cropped, oblique steps, short fissures and irregularly spaced lenses.

| Material | Evidence and design decision |
|---|---|
| Pennant | The [BGS unit description](https://webapps.bgs.ac.uk/lexicon/lexicon.cfm?pub=PES) and [South Wales memoir](https://webapps.bgs.ac.uk/Memoirs/docs/B01830.html) describe a blue-grey lithic, micaceous sandstone and carbonaceous interbeds. The cooler plate has broken dark pockets and occasional isolated bright flakes. |
| YorkFlag | [Historic England on Elland flags, page 48](https://historicengland.org.uk/images-books/publications/building-stones-england-cambridgeshire/bse-cambridgeshire/#page=48) discusses fine grains, pale buff stone and separation on mica-rich surfaces. Lighter specks and short lifts sit on a quieter field. See also [BGS, Edinburgh pavement stones](https://nora.nerc.ac.uk/id/eprint/540520/1/CR07148N.pdf#page=78). |
| SplitFlag | The project specifies a design analogue. Sharper broken shelves and more loose scales make this the roughest of the three. There is no identification of a real quarry. |

The frequencies, feature sizes and colour variation are authored. The sources above were consulted as text. No microscope dimensions or lighting response were inferred from photographs. Dry section height, matrix and pigment remain separate. Neither wetness nor a paved joint is embossed in this 320 mm stock.

## Registered comparison

The coordinator generated and reopened all three revised 2048² Maya plates. The base source SHA-256 is 9bec3e0ed055c2d8b1aa55237dd93b45b4cf949f3efb22f5a85a8b02a430d351. The Cleft source is f32b3f46e5600d5998a9333d8e6428345aa25c3783e6834a8a40008f1017b6ad. Each revised plate rejected four broken connections. At 1,848 centres per plate the RGB and roughness code differences were zero. Height differed by at most one 16-bit code. Across the other 20 stocks 20,360 positions were identical in both recipes tested at 2048 and 4096 pitch. The 4096 checks evaluated source positions only.

FieldStudy.py compares the RMS of a two-point difference across Y divided by the corresponding RMS along X. The luma proxy weights the stored RGB bytes by 1, 2 and 1 then divides by four. Height is the 16-bit chart value times physical span. Each pitch uses 509 locations in the inner 80% of the nominal window. The local figure is the median of three 63 mm windows. The 320 mm case uses one chart-centred window. A ratio near one indicates no strong preference between these two axes. It cannot prove equal response at all angles or good material recognition.

| Stock | Window and separation | Pigment Y/X, original → Cleft | Height Y/X, original → Cleft |
|---|---|---:|---:|
| Pennant | 63 mm, 0.625 mm | 1.637 → 1.036 | 1.829 → 1.031 |
| YorkFlag | 63 mm, 0.625 mm | 1.265 → 0.998 | 1.425 → 1.010 |
| SplitFlag | 63 mm, 0.625 mm | 1.115 → 1.131 | 1.253 → 1.087 |
| Pennant | 320 mm, 5 mm | 1.396 → 1.027 | 1.480 → 1.005 |
| YorkFlag | 320 mm, 5 mm | 1.235 → 0.951 | 1.411 → 0.978 |
| SplitFlag | 320 mm, 5 mm | 1.282 → 1.011 | 1.573 → 1.053 |

The small SplitFlag crop gained some fine directional pigment bias. Its broken shoulders stood out most clearly on the reviewed board. York remained quieter and looked a little uniform at reduced scale. Check the final dry and wet faces across oblique light, reflection and camera distance before accepting the result. No change to the city layout, pavement elevation, liquid boundary or weather was made in this edition.
