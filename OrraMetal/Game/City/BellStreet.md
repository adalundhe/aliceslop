# Bell Street · east from the compass

In the [original take](../Previews/Saint-Orra-Metal-Live-Take.mp4) at 0, 3 and 5.8 seconds, the view turns from a dark shopfront towards a blank stair wall. [City.cpp](City.cpp) now places a florist's display under a scalloped awning. A lamp and a low grille mark the stair down to the cistern. Behind them the chapel windows sit between the existing buttresses. A suspended bell and broken parapet frame the Night Beadle, with a second enclosed crossing farther east.

The shop and upper crossings are scenery. The lit fabric behind the mullions is opaque. The three new gas lights sit inside the lanterns at the florist, stair and west face of the arch. The panes carry their own glow. The existing camera and encounter marks are unchanged.

## Checks

- [CityTest](tests/CityTest.cpp) passed on City.cpp SHA-256 prefix `6c578f01cfe2`. The origin mesh grew from 265,444 to 279,050 triangles and from 526,792 to 554,384 vertices. The fixture list grew from 133 to 136. This counts the streamed neighborhood. Frame cost requires a separate measurement.
- A temporary CPU probe stepped 80 m east in 8 cm increments at Y = −350, 0 and +350 cm. A 28 cm radius cleared each line. The floor remained at zero. Minimum headroom was 226, 356.5 and 332.8 cm respectively. The boom from 93 cm high to 453 cm behind and 151 cm high remained clear.
- Rays from the opening camera hit lantern glass before each light centre. Beyond the 52 cm shadow near plane, rays from each light reached the paving at the Beadle's mark. These geometry checks leave actual light selection, shadow coverage and exposure to the renderer.
- I inspected the first revision in `Saved/OrraMetal/StrideE`, frames 0, 80, 140 and 229. The window returns and grille separate as the camera turns. The bridge was dark, the farther lamps were square and the compass points faced down. The next pass added a bridge sconce, blue spandrel glass, tapered lamps, the far crossing and upward-facing bronze inlay. Check those changes in a fresh capture. See [the street review](ReviewCity.md) for the earlier window flicker and contact checks.
